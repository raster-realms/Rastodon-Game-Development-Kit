#include "./viewer.h"

#include "../editor_core/material_editor.h"

#include <engine/data/m3d/m3d_loader.h>
#include <engine/math/basis.h>
#include <engine/math/constants.h>
#include <engine/math/functions.h>
#include <engine/physics.h>
#include <engine/platf.h>
#include <engine/scene/armature/armature_ctl.h>
#include <engine/scene/armature/armature_ctl_instance.h>
#include <engine/scene/camera/camballctl.h>
#include <engine/scene/camera/camera.h>
#include <engine/scene/lights/lightctl.h>
#include <engine/scene/scene.h>
#include <engine/scene/visual/meshes/mesh.h>
#include <engine/scene/visual/meshes/meshdata.h>
#include <engine/scene/visual/meshes/meshinstance.h>
#include <engine/settings.h>
#ifdef ENV_MODE_DEBUG
#include <engine/scene/visual/debug/functions.h>
#endif
#include <gdk/gdk.h>
#include <gdk/gdk_internal.h>

#include <ImGuizmo.h>
#include <imgui.h>
#include <stdio.h>
#include <string.h>

namespace {

static ::scene::cam_ball_ctl* sBallCam = NULL;
static bool sCamOrbitDrag = false;
static bool sCamPanDrag = false;
static ImVec2 sViewGizmoMin;
static ImVec2 sViewGizmoMax;
static bool sViewGizmoValid = false;

static void
disableSunLight()
{
  if (!gdk::light::sunExist()) {
    return;
  }
  gdk::light::setSunEnabled(0);
  gdk::light::setSunCastShadows(0);
  gdk::light::deleteSun();
}

static void
expandWorldAabb(const math::mat4& world,
                const math::vec3& localMin,
                const math::vec3& localMax,
                math::vec3& outMin,
                math::vec3& outMax)
{
  const math::vec3 corners[8] = {
    math::vec3(localMin.x, localMin.y, localMin.z),
    math::vec3(localMax.x, localMin.y, localMin.z),
    math::vec3(localMin.x, localMax.y, localMin.z),
    math::vec3(localMax.x, localMax.y, localMin.z),
    math::vec3(localMin.x, localMin.y, localMax.z),
    math::vec3(localMax.x, localMin.y, localMax.z),
    math::vec3(localMin.x, localMax.y, localMax.z),
    math::vec3(localMax.x, localMax.y, localMax.z),
  };

  outMin = world * corners[0];
  outMax = outMin;
  for (int ci = 1; ci < 8; ++ci) {
    const math::vec3 p = world * corners[ci];
    outMin.x = math::fmin(outMin.x, p.x);
    outMin.y = math::fmin(outMin.y, p.y);
    outMin.z = math::fmin(outMin.z, p.z);
    outMax.x = math::fmax(outMax.x, p.x);
    outMax.y = math::fmax(outMax.y, p.y);
    outMax.z = math::fmax(outMax.z, p.z);
  }
}

static ::scene::cam_ball_ctl*
ensureBallCam()
{
  if (sBallCam != NULL) {
    return sBallCam;
  }
  if (gdk_rt::state().scene == NULL ||
      gdk_rt::state().scene->active_camera == NULL) {
    return NULL;
  }
  sBallCam = new ::scene::cam_ball_ctl("m3d_viewer_ball",
                                       gdk_rt::state().scene->active_camera);
  sBallCam->sync_from_camera();
  return sBallCam;
}

static bool
pointInRect(const ImVec2& p, const ImVec2& min, const ImVec2& max)
{
  return p.x >= min.x && p.x <= max.x && p.y >= min.y && p.y <= max.y;
}

static bool
cameraInputAllowed()
{
  if (ImGui::GetIO().WantCaptureMouse) {
    return false;
  }
  if (sViewGizmoValid) {
    const ImVec2 mousePos = ImGui::GetIO().MousePos;
    if (pointInRect(mousePos, sViewGizmoMin, sViewGizmoMax)) {
      return false;
    }
    if (ImGui::GetIO().MouseDown[0]) {
      const ImVec2 clickPos = ImGui::GetIO().MouseClickedPos[0];
      if (pointInRect(clickPos, sViewGizmoMin, sViewGizmoMax)) {
        return false;
      }
    }
  }
  return true;
}

static float
fitDistanceForBounds(const math::vec3& bmin,
                     const math::vec3& bmax,
                     const ::scene::camera* cam)
{
  const math::vec3 extents = bmax - bmin;
  const float radius = extents.length() * 0.5f;
  if (radius < 1e-4f || cam == NULL) {
    return 0.15f;
  }

  const float halfVFov = cam->fov * 0.5f * cDEG2RAD;
  const float halfHFov = atanf(tanf(halfVFov) * cam->aspect);
  const float distV = radius / sinf(halfVFov);
  const float distH = radius / sinf(halfHFov);
  return math::fmax(0.15f, math::fmax(distV, distH) * 1.02f);
}

static void
panCameraTarget(::scene::camera* cam,
                ::scene::cam_ball_ctl* ball,
                const math::vec2& mouseDelta,
                float camDist)
{
  if (cam == NULL || ball == NULL) {
    return;
  }
  if (math::fabsf(mouseDelta.x) < 1e-5f && math::fabsf(mouseDelta.y) < 1e-5f) {
    return;
  }

  const float scale = math::fmax(0.0015f, camDist * 0.0025f);
  const math::vec3 offs = (cam->right().normal() * (-mouseDelta.x) -
                           cam->up().normal() * mouseDelta.y) *
                          scale;
  cam->set_look_at(cam->look_at() + offs);
  cam->set_pos(cam->pos() + offs);
  cam->recompute_basis_vectors();
  ball->sync_from_camera();
}

static void
handleCameraInput(M3dViewerState& state)
{
  ::scene::cam_ball_ctl* ball = ensureBallCam();
  ::scene::camera* cam =
    gdk_rt::state().scene != NULL ? gdk_rt::state().scene->active_camera : NULL;
  if (ball == NULL || cam == NULL) {
    return;
  }

  const ImGuiIO& io = ImGui::GetIO();
  const bool allowInput = cameraInputAllowed();
  const bool orbitDown = io.MouseDown[0];
  const bool panDown = io.MouseDown[2];

  // (a drag goes on over windows and the view cube)
  if (sCamOrbitDrag && orbitDown) {
    ball->orbit_by_pixel_delta(io.MouseDelta.x, io.MouseDelta.y);
    state.camDistance = ball->radius;
  } else if (sCamPanDrag && panDown) {
    panCameraTarget(
      cam, ball, math::vec2(io.MouseDelta.x, io.MouseDelta.y), ball->radius);
    state.camTarget = cam->look_at();
    state.camDistance = ball->radius;
  }

  if (allowInput && math::fabsf(io.MouseWheel) > 1e-4f) {
    const float dist =
      math::fmax(0.15f, ball->radius * math::powf(1.12f, -io.MouseWheel));
    ball->set_orbit_distance(dist);
    state.camDistance = ball->radius;
  }

  if (allowInput && orbitDown && !sCamOrbitDrag) {
    sCamOrbitDrag = true;
    ball->last_mouse_pos = math::vec2(io.MousePos.x, io.MousePos.y);
  } else if (!orbitDown) {
    sCamOrbitDrag = false;
  }

  if (allowInput && panDown && !sCamPanDrag) {
    sCamPanDrag = true;
  } else if (!panDown) {
    sCamPanDrag = false;
  }
}

static void
syncViewCamera(const M3dViewerState& state)
{
  ::scene::camera* cam =
    gdk_rt::state().scene != NULL ? gdk_rt::state().scene->active_camera : NULL;
  if (cam == NULL) {
    return;
  }

  gdk::pointCamera(state.camTarget);

  ::scene::cam_ball_ctl* ball = ensureBallCam();
  if (ball != NULL) {
    ball->set_orbit_distance(state.camDistance);
  }
}

static bool
resolveModelPath(const char* path, char* resolved, int resolvedSize)
{
  if (path == NULL || path[0] == '\0' || resolved == NULL ||
      resolvedSize <= 0) {
    return false;
  }

  if (platf::fileExists(path)) {
    strncpy(resolved, path, (size_t)resolvedSize - 1);
    resolved[resolvedSize - 1] = '\0';
    return true;
  }

  const char* name = path;
  for (const char* slash = path; *slash != '\0'; ++slash) {
    if (*slash == '\\' || *slash == '/') {
      name = slash + 1;
    }
  }

  static const char* kSearchDirs[] = {
    "assets/",
    "../../assets/",
    "../../../assets/",
    "../assets/",
  };

  for (int di = 0; di < (int)(sizeof(kSearchDirs) / sizeof(kSearchDirs[0]));
       ++di) {
    char candidate[512] = {};
    snprintf(candidate, sizeof(candidate), "%s%s", kSearchDirs[di], name);
    if (platf::fileExists(candidate)) {
      strncpy(resolved, candidate, (size_t)resolvedSize - 1);
      resolved[resolvedSize - 1] = '\0';
      return true;
    }
  }

  return false;
}

static void
deletePartMaterials(M3dViewerState& state)
{
  for (int i = 0; i < state.partMaterialCount; ++i) {
    gdk::material::deleteMaterial(state.partMaterials[i]);
  }
  state.partMaterialCount = 0;
}

static void
applyPlayback(const M3dViewerState& state)
{
  gdk::anim::Clip clip;
  if (!gdk::anim::getClip(state.mesh, state.selectedAction, clip) ||
      clip.frames <= 1) {
    gdk::anim::stopClip(state.object);
    return;
  }

  if (state.animPlaying) {
    gdk::anim::playClip(
      state.object, { state.selectedAction, 0.0f }, state.animLoop ? 1 : 0);
  } else {
    gdk::anim::stopClip(state.object);
  }
}

// goes on from the frame that it stands at
static void
resumeClip(const M3dViewerState& state)
{
  gdk::anim::Clip clip;
  if (!gdk::anim::getClip(state.mesh, state.selectedAction, clip) ||
      clip.frames < 2) {
    return;
  }
  const float at = gdk::anim::objectClipFrame(state.object).frame;
  const gdk::anim::ClipFrame from = { state.selectedAction,
                                      at >= (float)(clip.frames - 1) ? 0.0f
                                                                     : at };
  gdk::anim::playClip(state.object, from, state.animLoop ? 1 : 0);
}

static bool
computeMeshBounds(int mesh, math::vec3& outMin, math::vec3& outMax)
{
  ::scene::visual::mesh* m = gdk_rt::mesh_for(mesh);
  if (m == NULL || m->meshdata.positions.size() == 0) {
    return false;
  }

  // once for a mesh, this is asked for every frame
  static const ::scene::visual::mesh* sOf = NULL;
  static const math::vec3* sPoints = NULL;
  static int sCount = 0;
  static math::vec3 sMin;
  static math::vec3 sMax;
  const int count = (int)m->meshdata.positions.size();
  if (sOf == m && sPoints == &m->meshdata.positions[0] && sCount == count) {
    outMin = sMin;
    outMax = sMax;
    return true;
  }

  outMin = m->meshdata.positions[0];
  outMax = m->meshdata.positions[0];
  for (_size vi = 1; vi < m->meshdata.positions.size(); ++vi) {
    const math::vec3& p = m->meshdata.positions[vi];
    outMin.x = math::fmin(outMin.x, p.x);
    outMin.y = math::fmin(outMin.y, p.y);
    outMin.z = math::fmin(outMin.z, p.z);
    outMax.x = math::fmax(outMax.x, p.x);
    outMax.y = math::fmax(outMax.y, p.y);
    outMax.z = math::fmax(outMax.z, p.z);
  }
  sOf = m;
  sPoints = &m->meshdata.positions[0];
  sCount = count;
  sMin = outMin;
  sMax = outMax;
  return true;
}

static bool
computeWorldMeshBounds(const M3dViewerState& state,
                       math::vec3& outMin,
                       math::vec3& outMax,
                       float* outRadius)
{
  math::vec3 bmin;
  math::vec3 bmax;
  if (!computeMeshBounds(state.mesh, bmin, bmax)) {
    return false;
  }

  if (gdk::object::objectExist(state.object)) {
    const math::mat4 world = gdk_rt::object_world_transform(state.object);
    expandWorldAabb(world, bmin, bmax, outMin, outMax);
  } else {
    outMin = bmin;
    outMax = bmax;
  }

  if (outRadius != NULL) {
    *outRadius = (outMax - outMin).length() * 0.5f;
  }
  return true;
}

static float
modelBoundsExtent(const math::vec3& wmin, const math::vec3& wmax)
{
  const math::vec3 size = wmax - wmin;
  return math::fmax(size.x, math::fmax(size.y, size.z));
}

static float
lightOrbitDistanceForModel(const M3dViewerState& state)
{
  math::vec3 wmin;
  math::vec3 wmax;
  if (computeWorldMeshBounds(state, wmin, wmax, NULL)) {
    return math::fmax(1.0f, modelBoundsExtent(wmin, wmax) * 10.0f);
  }
  return math::fmax(1.0f, state.lightDistance);
}

static float
defaultLightOrbitDistance(const M3dViewerState& state, float camDistance)
{
  (void)camDistance;
  return lightOrbitDistanceForModel(state);
}

} // namespace

void
m3dViewerSetPlaying(M3dViewerState& state, bool playing)
{
  state.animPlaying = playing;
  if (playing) {
    resumeClip(state);
  } else {
    gdk::anim::stopClip(state.object);
  }
}

float
m3dViewerMaxCameraDistance(const M3dViewerState& state)
{
  math::vec3 bmin;
  math::vec3 bmax;
  return computeMeshBounds(state.mesh, bmin, bmax)
           ? math::fmax(40.0f, (bmax - bmin).length() * 5.0f)
           : 40.0f;
}

float
m3dViewerLightOrbitDistance(const M3dViewerState& state)
{
  return lightOrbitDistanceForModel(state);
}

static math::vec3
modelOrbitTarget(const M3dViewerState& state)
{
  math::vec3 wmin;
  math::vec3 wmax;
  if (computeWorldMeshBounds(state, wmin, wmax, NULL)) {
    return (wmin + wmax) * 0.5f;
  }
  return state.camTarget;
}

static math::vec3
lightOrbitOffsetUnit(float yawDeg, float pitchDeg)
{
  const math::vec3 up = cGLOBAL_VEC_UP;
  const math::vec3 rest = ::scene::cam_ball_ctl::orbit_rest_direction();

  const float yaw = yawDeg * cDEG2RAD;
  math::vec3 dir = (math::quat(up, yaw) * rest).normal();

  if (math::fabsf(pitchDeg) > 1e-4f) {
    const float pitch = pitchDeg * cDEG2RAD;
    math::vec3 axis = dir.cross(up);
    if (axis.length2() < 1e-8f) {
      axis = cGLOBAL_VEC_SIDE;
    }
    dir = (math::quat(axis.normal(), pitch) * dir).normal();
  }

  return dir;
}

#ifdef ENV_MODE_DEBUG
static void
drawViewerLightDebug(const M3dViewerState& state)
{
  if (!state.showLightDebug || state.keyLight <= 0 ||
      !gdk::light::lightExist(state.keyLight)) {
    return;
  }

  const math::vec3 target = modelOrbitTarget(state);
  float worldRadius = 1.0f;
  math::vec3 wmin;
  math::vec3 wmax;
  computeWorldMeshBounds(state, wmin, wmax, &worldRadius);

  const float orbitDistance = lightOrbitDistanceForModel(state);
  const math::vec3 lightPos =
    target +
    lightOrbitOffsetUnit(state.lightYaw, state.lightPitch) * orbitDistance;

  const float coverRadius = math::fmax(worldRadius * 1.25f, 0.05f);
  const float coverHalfAngleDeg = atanf(coverRadius / orbitDistance) * cRAD2DEG;
  const float spotAngleDeg =
    math::clamp(coverHalfAngleDeg * 2.0f, 20.0f, 90.0f);
  const float fovDeg = spotAngleDeg * 2.0f;

  const math::vec3 toTarget = target - lightPos;
  const float aimDist = toTarget.length();
  if (aimDist < 1e-4f) {
    return;
  }
  const math::vec3 dir = toTarget / aimDist;

  math::vec3 right = dir.cross(cGLOBAL_VEC_UP);
  if (right.length2() < 1e-8f) {
    right = dir.cross(cGLOBAL_VEC_SIDE);
  }
  right = right.normal();
  const math::vec3 up = right.cross(dir).normal();

  const float znear = 0.1f;
  const float zfar = math::fmax(znear + 0.05f, aimDist * 2.0f);
  const math::vec4 frustumColor(0.35f, 1.0f, 0.2f, 1.0f);
  const math::vec4 aimColor(1.0f, 0.9f, 0.2f, 1.0f);

  gdk::debug::drawVec(lightPos, target, 2.0f, 0, aimColor);
  ::scene::visual::debug::draw_oriented_frustum(
    lightPos, dir, right, up, fovDeg, znear, zfar, 2.0f, false, frustumColor);
}
#endif

bool
m3dViewerGetMeshInfo(int mesh, M3dViewerMeshInfo& out)
{
  out = M3dViewerMeshInfo();
  if (mesh <= 0) {
    return false;
  }

  ::scene::visual::mesh* m = gdk_rt::mesh_for(mesh);
  if (m == NULL) {
    return false;
  }

  out.valid = true;
  out.vertices = (int)m->meshdata.positions.size();
  out.indexCount = 0;
  for (int i = 0; i < (int)m->meshdata.mat_indices.size(); ++i) {
    out.indexCount += (int)m->meshdata.mat_indices[i].size();
  }
  out.triangles = out.indexCount / 3;
  if (out.triangles <= 0 && out.vertices >= 3) {
    out.triangles = out.vertices / 3;
  }

  ::scene::armature_ctl* armature = gdk_rt::state().mesh_armatures[mesh];
  if (armature != NULL) {
    out.bones = (int)armature->joints.size();
    out.skinWeights = (int)armature->skin_vertex_assoc.size();
  }

  if (computeMeshBounds(mesh, out.boundsMin, out.boundsMax)) {
    out.boundsSize = out.boundsMax - out.boundsMin;
    out.boundsRadius = out.boundsSize.length() * 0.5f;
  }

  out.hasGeometry =
    out.vertices > 0 && out.triangles > 0 && out.boundsRadius > 1e-5f;
  out.gpuReady = out.vertices > 0;
  return true;
}

bool
m3dViewerGetTextureReport(const M3dViewerState& state,
                          M3dViewerTextureReport& out)
{
  out = M3dViewerTextureReport();
  out.viewerTextureHandle = state.texture;

  if (state.mesh <= 0) {
    return false;
  }

  const data::m3d_loader::mesh_metadata* meta =
    gdk_rt::m3d_metadata_for(state.mesh);
  if (meta != NULL) {
    out.fileEmbeddedChunks = meta->embedded_asset_count;
    out.catalogEntries = meta->textures.size();
    out.decodedEmbedded = meta->decoded_texture_count;
  }

  return true;
}

void
m3dViewerFormatTextureReport(const M3dViewerState& state,
                             char* out,
                             int outSize)
{
  if (out == NULL || outSize <= 0) {
    return;
  }

  M3dViewerTextureReport report = {};
  if (!m3dViewerGetTextureReport(state, report)) {
    snprintf(out, (size_t)outSize, "Textures: no model loaded.");
    return;
  }

  if (report.fileEmbeddedChunks == 0) {
    snprintf(out,
             (size_t)outSize,
             "Export: no embedded textures in .m3d (0 ASET assets).");
    return;
  }

  if (report.decodedEmbedded == 0) {
    snprintf(out,
             (size_t)outSize,
             "Loader: %d embedded asset(s) in file, 0 decoded to pixels.",
             report.fileEmbeddedChunks);
    return;
  }

  if (report.viewerTextureHandle <= 0) {
    snprintf(out,
             (size_t)outSize,
             "Viewer: %d embedded, %d decoded, material has no bound texture.",
             report.fileEmbeddedChunks,
             report.decodedEmbedded);
    return;
  }

  snprintf(out,
           (size_t)outSize,
           "OK: %d embedded in file, %d decoded, texture %d bound.",
           report.fileEmbeddedChunks,
           report.decodedEmbedded,
           report.viewerTextureHandle);
}

void
m3dViewerFormatLoadStatus(int mesh, char* out, int outSize)
{
  if (out == NULL || outSize <= 0) {
    return;
  }

  M3dViewerMeshInfo info = {};
  if (!m3dViewerGetMeshInfo(mesh, info)) {
    snprintf(out, (size_t)outSize, "Load failed or mesh handle invalid.");
    return;
  }

  if (!info.hasGeometry) {
    snprintf(out,
             (size_t)outSize,
             "EMPTY mesh: %d verts, %d tris, %d bones.",
             info.vertices,
             info.triangles,
             info.bones);
    return;
  }

  snprintf(out,
           (size_t)outSize,
           "OK: %d verts, %d tris, %d bones, size (%.2f, %.2f, %.2f).",
           info.vertices,
           info.triangles,
           info.bones,
           info.boundsSize.x,
           info.boundsSize.y,
           info.boundsSize.z);
}

void
m3dViewerInit(M3dViewerState& state)
{
  state.mesh = 0;
  state.partMaterialCount = 0;
  state.texture = 0;
  state.object = M3dViewerState::OBJECT_ID;
  state.selectedAction = 0;
  state.filepath[0] = '\0';
  state.animLoop = true;
  state.animPlaying = true;
  state.showDebugBounds = false;
  state.showDebugNormals = false;
  state.showDebugSkeleton = false;
  state.showLightDebug = false;
  state.showXyGrid = true;
  state.importFixUpAxis = true;
  state.showBrowseWindow = false;
  state.pathInput[0] = '\0';
  state.folder[0] = '\0';
  state.folderFilter[0] = '\0';
  state.folderModels.clear();
  state.status[0] = '\0';
  state.camTarget = math::vec3(0.0f, 0.0f, 0.0f);
  state.camDistance = 2.0f;
  state.keyLight = 0;
  state.lightYaw = 45.0f;
  state.lightPitch = 35.0f;
  state.lightDistance = 25.0f;
  state.lightIntensity = 3.0f;
  state.lightCastShadows = false;
  platf::current_folder(state.browseDir, (uint32)sizeof(state.browseDir));
  editorCore::materialEditorInit(state.matEd, state.browseDir);
}

void
m3dViewerSetStatus(M3dViewerState& state, const char* message)
{
  if (message == NULL) {
    state.status[0] = '\0';
    return;
  }
  strncpy(state.status, message, sizeof(state.status) - 1);
  state.status[sizeof(state.status) - 1] = '\0';
}

void
m3dViewerShutdown(M3dViewerState& state)
{
  m3dViewerUnload(state);
  editorCore::materialEditorShutdown(state.matEd);
  if (state.keyLight > 0 && gdk::light::lightExist(state.keyLight)) {
    gdk::light::deleteLight(state.keyLight);
    state.keyLight = 0;
  }
  disableSunLight();
  if (global_settings != NULL) {
    global_settings->rendering.shadow_back_face_cull = false;
  }
  mSAFE_DELETE(sBallCam);
  sCamOrbitDrag = false;
  sCamPanDrag = false;
}

void
m3dViewerSetupScene(M3dViewerState& state)
{
  if (global_settings != NULL) {
    global_settings->rendering.do_SSAO = false;
    global_settings->rendering.do_bloom = false;
    global_settings->rendering.do_gi_probes = false;
    global_settings->rendering.do_shadow_blur = true;
    global_settings->rendering.shadow_back_face_cull = true;
    if (global_settings->rendering.ambient_light_override < 0.0f) {
      global_settings->rendering.ambient_light_override = 0.08f;
    }
    if (global_settings->rendering.lambert_scale_override < 0.0f) {
      global_settings->rendering.lambert_scale_override = 1.0f;
    }
  }

  gdk_rt::ensure_runtime();
  if (gdk_rt::state().scene != NULL &&
      gdk_rt::state().scene->active_camera != NULL) {
    gdk_rt::state().scene->active_camera->cull_type =
      ::scene::camera::CAM_CULL_NONE;
  }

  gdk::positionCamera(math::vec3(0.0f, -8.0f, 5.0f));
  gdk::pointCamera(math::vec3(0.0f, 0.0f, 0.0f));
  ensureBallCam();

  disableSunLight();

  if (state.keyLight <= 0 || !gdk::light::lightExist(state.keyLight)) {
    state.keyLight = gdk::light::createLight(gdk::light::LIGHT_PROJ_CONE);
  } else {
    ::scene::light_ctl* lctl = gdk_rt::light_ctl_for(state.keyLight);
    if (lctl != NULL &&
        lctl->light_type != ::scene::light::LIGHT_TYPE_PROJ_CONE) {
      lctl->rebuild_light_type(::scene::light::LIGHT_TYPE_PROJ_CONE);
    }
  }

  gdk::debug::debugDrawOff();
  if (global_settings != NULL) {
    global_settings->rendering.draw_light_debug = false;
  }

  m3dViewerApplyLight(state);
}

void
m3dViewerApplyLight(const M3dViewerState& state)
{
  disableSunLight();

  if (state.keyLight <= 0 || !gdk::light::lightExist(state.keyLight)) {
    return;
  }

  ::scene::light_ctl* lctl = gdk_rt::light_ctl_for(state.keyLight);
  if (lctl == NULL) {
    return;
  }

  if (lctl->light_type != ::scene::light::LIGHT_TYPE_PROJ_CONE) {
    lctl->rebuild_light_type(::scene::light::LIGHT_TYPE_PROJ_CONE);
  }

  const math::vec3 target = modelOrbitTarget(state);
  float worldRadius = 1.0f;
  math::vec3 wmin;
  math::vec3 wmax;
  computeWorldMeshBounds(state, wmin, wmax, &worldRadius);

  const float orbitDistance = lightOrbitDistanceForModel(state);
  const math::vec3 lightPos =
    target +
    lightOrbitOffsetUnit(state.lightYaw, state.lightPitch) * orbitDistance;

  const float coverRadius = math::fmax(worldRadius * 1.25f, 0.05f);
  const float coverHalfAngleDeg = atanf(coverRadius / orbitDistance) * cRAD2DEG;
  const float spotAngleDeg =
    math::clamp(coverHalfAngleDeg * 2.0f, 20.0f, 90.0f);
  const float lightRange = orbitDistance * 2.0f;

  lctl->enabled = true;
  lctl->cast_shadows = state.lightCastShadows;
  lctl->use_dynamic_shadow = false;
  lctl->color = math::vec3(1.0f, 0.96f, 0.9f);
  lctl->intensity = state.lightIntensity;
  lctl->range = lightRange;
  lctl->spot_angle_deg = spotAngleDeg;

  gdk::light::setLightWorldLookAt(state.keyLight, lightPos, target);

  if (state.lightCastShadows && lctl->light() != NULL) {
    lctl->light()->mark_static_shadow_dirty();
  }
}

void
m3dViewerUnload(M3dViewerState& state)
{
  if (gdk::object::objectExist(state.object)) {
    gdk::object::deleteObject(state.object);
  }
  editorCore::materialEditorUnload(state.matEd);
  state.texture = 0;
  if (state.mesh > 0) {
    gdk::mesh::deleteMesh(state.mesh);
    state.mesh = 0;
  }
  deletePartMaterials(state);
}

void
m3dViewerFrameModel(M3dViewerState& state)
{
  ::scene::camera* cam =
    gdk_rt::state().scene != NULL ? gdk_rt::state().scene->active_camera : NULL;
  if (cam == NULL) {
    return;
  }

  math::vec3 bmin;
  math::vec3 bmax;
  if (!computeWorldMeshBounds(state, bmin, bmax, NULL)) {
    if (!computeMeshBounds(state.mesh, bmin, bmax)) {
      state.camTarget = math::vec3(0.0f, 0.0f, 0.0f);
      state.camDistance = 2.0f;
      syncViewCamera(state);
      return;
    }
  }

  state.camTarget = (bmin + bmax) * 0.5f;
  state.camDistance = fitDistanceForBounds(bmin, bmax, cam);
  state.lightDistance = defaultLightOrbitDistance(state, state.camDistance);
  syncViewCamera(state);
  m3dViewerApplyLight(state);
}

void
m3dViewerResetCamera(M3dViewerState& state)
{
  ::scene::cam_ball_ctl* ball = ensureBallCam();
  if (ball != NULL) {
    ball->set_orbit_offset_direction(math::vec3(0.0f, -8.0f, 5.0f).normal(),
                                     state.camDistance);
  }
  if (state.mesh > 0) {
    m3dViewerFrameModel(state);
    return;
  }

  state.camTarget = math::vec3(0.0f, 0.0f, 0.0f);
  state.camDistance = 2.0f;
  syncViewCamera(state);
}

void
m3dViewerSetCameraDistance(M3dViewerState& state, float distance)
{
  ::scene::cam_ball_ctl* ball = ensureBallCam();
  if (ball == NULL) {
    return;
  }
  state.camDistance = math::fmax(0.15f, distance);
  ball->set_orbit_distance(state.camDistance);
}

static void
syncM3dImportOptions(const M3dViewerState& state)
{
  gdk::m3d::ImportOptions opt = {};
  opt.yUp = state.importFixUpAxis ? 1 : 0;
  gdk::mesh::setM3dImportOptions(&opt);
}

void
m3dViewerApplyMaterials(M3dViewerState& state)
{
  // a gdk material for each part of the mesh, with the editor's material for it
  const int count = gdk::material::meshMaterialCount(state.mesh);
  for (int i = 0; i < count && i < editorCore::MATERIAL_EDITOR_MAX_MATERIALS;
       ++i) {
    if (i >= state.partMaterialCount) {
      state.partMaterials[i] = gdk::material::createMaterial("m3d_viewer");
      state.partMaterialCount = i + 1;
    }
    // (faces without a material keep the engine's default one)
    if (editorCore::materialEditorApplyTo(
          state.matEd, i, state.partMaterials[i])) {
      gdk::material::setMeshMaterialAt(state.mesh, i, state.partMaterials[i]);
    }
  }
}

bool
m3dViewerLoad(M3dViewerState& state, const char* path, int actionIndex)
{
  if (path == NULL || path[0] == '\0') {
    m3dViewerSetStatus(state, "No file path provided.");
    return false;
  }

  char status[700] = {};
  char resolved[512] = {};
  if (!resolveModelPath(path, resolved, (int)sizeof(resolved))) {
    // (the model that is open stays)
    snprintf(status, sizeof(status), "There is no file \"%s\".", path);
    m3dViewerSetStatus(state, status);
    return false;
  }

  m3dViewerUnload(state);
  state.filepath[0] = '\0';

  syncM3dImportOptions(state);
  state.mesh = gdk::mesh::loadMeshM3d(resolved);
  if (state.mesh <= 0) {
    snprintf(
      status, sizeof(status), "\"%s\" could not be read as M3D.", resolved);
    m3dViewerSetStatus(state, status);
    return false;
  }

  strncpy(state.filepath, resolved, sizeof(state.filepath) - 1);
  state.filepath[sizeof(state.filepath) - 1] = '\0';
  strncpy(state.pathInput, resolved, sizeof(state.pathInput) - 1);
  state.pathInput[sizeof(state.pathInput) - 1] = '\0';
  state.selectedAction = actionIndex;

  editorCore::materialEditorImportM3d(state.matEd, state.mesh);
  state.texture = 0;
  {
    const editorCore::MaterialDesc* desc =
      editorCore::materialEditorCurrent(state.matEd);
    if (desc != NULL) {
      for (int mi = 0; mi < desc->mapCount; ++mi) {
        if (desc->maps[mi].texture > 0) {
          state.texture = desc->maps[mi].texture;
          break;
        }
      }
    }
  }
  m3dViewerApplyMaterials(state);

  gdk::object::createObject(state.object, state.mesh);
  gdk::anim::setClipFrame(state.object, { actionIndex, 0.0f });
  {
    math::vec3 bmin;
    math::vec3 bmax;
    if (computeMeshBounds(state.mesh, bmin, bmax)) {
      gdk::collision::setObjectColliderBox(state.object, (bmax - bmin) * 0.5f);
    }
  }
  applyPlayback(state);
  m3dViewerFrameModel(state);
  m3dViewerApplyLight(state);

  char loadStatus[512] = {};
  m3dViewerFormatLoadStatus(state.mesh, loadStatus, (int)sizeof(loadStatus));
  char texStatus[256] = {};
  m3dViewerFormatTextureReport(state, texStatus, (int)sizeof(texStatus));
  char combined[768] = {};
  snprintf(combined, sizeof(combined), "%s | %s", loadStatus, texStatus);
  m3dViewerSetStatus(state, combined);
  return true;
}

void
m3dViewerOpenFolder(M3dViewerState& state, const char* path)
{
  strncpy(state.folder, path, sizeof(state.folder) - 1);
  state.folder[sizeof(state.folder) - 1] = '\0';
  editorCore::listFiles(state.folderModels, state.folder, ".m3d");

  char status[700] = {};
  snprintf(status,
           sizeof(status),
           "%d models in \"%s\".",
           state.folderModels.size(),
           state.folder);
  m3dViewerSetStatus(state, status);
}

bool
m3dViewerSetAction(M3dViewerState& state, int actionIndex)
{
  if (state.mesh <= 0) {
    return false;
  }

  if (actionIndex == state.selectedAction) {
    return true;
  }
  if (!gdk::anim::setClipFrame(state.object, { actionIndex, 0.0f })) {
    return false;
  }

  state.selectedAction = actionIndex;
  applyPlayback(state);
  return true;
}

void
m3dViewerHandleCamera(M3dViewerState& state)
{
  handleCameraInput(state);
}

static bool
viewMatNearEqual(const math::mat4& a, const math::mat4& b)
{
  const float* av = &a.e00;
  const float* bv = &b.e00;
  for (int i = 0; i < 16; i++) {
    if (math::fabsf(av[i] - bv[i]) > 1e-4f) {
      return false;
    }
  }
  return true;
}

static void
drawAxisArrow(ImDrawList* dl,
              const ImVec2& from,
              const ImVec2& to,
              const ImU32 col)
{
  dl->AddLine(from, to, col, 2.5f);
  const ImVec2 dir(to.x - from.x, to.y - from.y);
  const float len = math::sqrtf(dir.x * dir.x + dir.y * dir.y);
  if (len < 4.0f) {
    return;
  }
  const ImVec2 n(dir.x / len, dir.y / len);
  const ImVec2 perp(-n.y, n.x);
  const float ah = 6.0f;
  const ImVec2 base(to.x - n.x * ah, to.y - n.y * ah);
  dl->AddTriangleFilled(
    to,
    ImVec2(base.x + perp.x * ah * 0.45f, base.y + perp.y * ah * 0.45f),
    ImVec2(base.x - perp.x * ah * 0.45f, base.y - perp.y * ah * 0.45f),
    col);
}

static void
drawViewportAxisTriad(::scene::camera* cam)
{
  if (cam == NULL) {
    return;
  }

  cam->recompute_basis_vectors();
  const math::vec3 camRight = cam->right().normal();
  const math::vec3 camUp = cam->up().normal();

  const math::vec3 worldAxes[3] = { cGLOBAL_VEC_SIDE,
                                    cGLOBAL_VEC_FORWARD,
                                    cGLOBAL_VEC_UP };
  const ImU32 axisColors[3] = { IM_COL32(230, 70, 70, 230),
                                IM_COL32(70, 220, 90, 230),
                                IM_COL32(80, 140, 255, 230) };
  const char* axisLabels[3] = { "X", "Y", "Z" };

  const ImGuiIO& io = ImGui::GetIO();
  // below the view cube, behind the windows
  const ImVec2 origin(io.DisplaySize.x - 60.0f, io.DisplaySize.y - 52.0f);
  const float axisLen = 36.0f;
  ImDrawList* dl = ImGui::GetBackgroundDrawList();

  for (int i = 0; i < 3; i++) {
    float sx = worldAxes[i].dot(camRight);
    float sy = -worldAxes[i].dot(camUp);
    const float len2d = math::sqrtf(sx * sx + sy * sy);
    if (len2d < 0.08f) {
      continue;
    }
    sx /= len2d;
    sy /= len2d;

    const ImVec2 tip(origin.x + sx * axisLen, origin.y + sy * axisLen);
    drawAxisArrow(dl, origin, tip, axisColors[i]);
    dl->AddText(
      ImVec2(tip.x + 4.0f, tip.y - 6.0f), axisColors[i], axisLabels[i]);
  }
}

static void
applyCameraFromViewMat(M3dViewerState& state,
                       ::scene::camera* cam,
                       const math::mat4& view,
                       float camDist)
{
  if (cam == NULL) {
    return;
  }

  const math::mat4 viewInv = view.inverse();
  const math::vec3 eye = viewInv.getPos();
  const math::vec3 pivot = cam->look_at();
  math::vec3 offset = eye - pivot;
  if (offset.length2() < 1e-8f) {
    return;
  }

  cam->set_pos(pivot + offset.normal() * camDist);
  cam->recompute_basis_vectors();
  state.camTarget = pivot;
  state.camDistance = camDist;

  ::scene::cam_ball_ctl* ball = ensureBallCam();
  if (ball != NULL) {
    ball->set_camera(cam);
    ball->sync_from_camera();
    ball->stop_ball_camera();
  }
}

void
m3dViewerDrawViewGizmos(M3dViewerState& state, float top)
{
  sViewGizmoValid = false;

  ::scene::camera* cam =
    gdk_rt::state().scene != NULL ? gdk_rt::state().scene->active_camera : NULL;
  if (cam == NULL) {
    return;
  }

  drawViewportAxisTriad(cam);

  const ImGuiIO& io = ImGui::GetIO();
  const ImVec2 gizmoSize(100.0f, 100.0f);
  const ImVec2 gizmoPos(io.DisplaySize.x - gizmoSize.x - 10.0f, top + 10.0f);
  if (gizmoPos.x < 0.0f || gizmoPos.y < 0.0f) {
    return;
  }

  sViewGizmoMin = gizmoPos;
  sViewGizmoMax = ImVec2(gizmoPos.x + gizmoSize.x, gizmoPos.y + gizmoSize.y);
  sViewGizmoValid = true;

  ImGuizmo::SetDrawlist(ImGui::GetBackgroundDrawList());
  ImGuizmo::SetRect(0.0f, 0.0f, io.DisplaySize.x, io.DisplaySize.y);

  const float camDist = math::fmax(0.15f, state.camDistance);
  math::mat4 viewBefore = cam->get_view_mat4();
  math::mat4 view = viewBefore;
  ImGuizmo::ViewManipulate(
    &view.e00, camDist, gizmoPos, gizmoSize, IM_COL32(0, 0, 0, 48));

  if (!viewMatNearEqual(viewBefore, view)) {
    applyCameraFromViewMat(state, cam, view, camDist);
  }
}

static void
drawSkeletonDebug(int objectId, float jointSize, const math::vec4& color)
{
  ::scene::armature_ctl_instance* ctl = gdk_rt::armature_for(objectId);
  if (ctl == NULL || ctl->armature_ctl == NULL) {
    return;
  }

  ::scene::armature_ctl* armature = ctl->armature_ctl;
  if (armature->joints.size() == 0) {
    return;
  }

  const math::mat4 objWorld = gdk_rt::object_world_transform(objectId);
  const math::mat4 rootParent = objWorld * armature->local_transform;

  structs::list<math::vec3> jointPos;
  jointPos.resize(armature->joints.size());

  auto compute_joint_pos =
    [&](auto&& self, uint32 ji, const math::mat4& parentMat) -> void {
    if (ji >= (uint32)armature->joints.size()) {
      return;
    }
    const math::mat4 local = ji < (uint32)ctl->local_joint_transforms.size()
                               ? ctl->local_joint_transforms[ji]
                               : armature->joints[ji].local_transform;
    const math::mat4 global = parentMat * local;
    jointPos[ji] = global.getPos();

    const ::scene::armature_ctl::armature_joint& joint = armature->joints[ji];
    for (int ci = 0; ci < joint.child_joint_indices.size(); ++ci) {
      self(self, joint.child_joint_indices[ci], global);
    }
  };

  uint32 root = armature->root_joint_index;
  if (root >= (uint32)armature->joints.size()) {
    for (uint32 ji = 0; ji < (uint32)armature->joints.size(); ++ji) {
      if (armature->joints[ji].parent_joint_index == cNPOS32) {
        root = ji;
        break;
      }
    }
  }
  if (root >= (uint32)armature->joints.size()) {
    return;
  }

  compute_joint_pos(compute_joint_pos, root, rootParent);

  for (uint32 ji = 0; ji < (uint32)armature->joints.size(); ++ji) {
    const ::scene::armature_ctl::armature_joint& joint = armature->joints[ji];
    if (joint.parent_joint_index == cNPOS32 ||
        joint.parent_joint_index >= (uint32)armature->joints.size()) {
      continue;
    }
    gdk::debug::drawLine(
      jointPos[joint.parent_joint_index], jointPos[ji], 1.5f, 0, color);
    gdk::debug::drawSphereAt(jointPos[ji], jointSize, 6, 1.5f, 0, color);
  }
}

static structs::list<math::vec3> sNormalSegments;

static void
drawMeshNormalsDebug(int mesh,
                     int objectId,
                     float normalScale,
                     const math::vec4& color)
{
  ::scene::visual::mesh* engineMesh = gdk_rt::mesh_for(mesh);
  if (engineMesh == NULL) {
    return;
  }

  const ::scene::visual::mesh_data& meshData = engineMesh->meshdata;
  const int vertCount = meshData.positions.size();
  if (vertCount <= 0 || meshData.normals.size() < vertCount) {
    return;
  }

  const math::mat4 objWorld = gdk::object::objectExist(objectId)
                                ? gdk_rt::object_world_transform(objectId)
                                : math::cMAT4_IDENTITY;
  math::mat3 objRot(cVEC_ONE);
  objRot.set_rot(objWorld.getRot());

  sNormalSegments.clear_size();
  const int step = math::fmax(1, vertCount / 10000);
  sNormalSegments.reserve(((_size)vertCount / (_size)step + 1u) * 2u);
  for (int vi = 0; vi < vertCount; vi += step) {
    const math::vec3 pos = objWorld * meshData.positions[vi];
    const math::vec3 normal = (objRot * meshData.normals[vi]).normal();
    sNormalSegments.push_back(pos);
    sNormalSegments.push_back(pos + normal * normalScale);
  }

  if (sNormalSegments.size() >= 2) {
    gdk::debug::drawLines(gdk::Vec3::from(sNormalSegments.data()),
                          (int)(sNormalSegments.size() / 2),
                          1.0f,
                          0,
                          color);
  }
}

void
m3dViewerTick(M3dViewerState& state, float)
{
  const physics::clock& clk = physics::clock::global;
  const bool visualStep = clk.n_itt == 0 || clk.is_last_itt();

  if (visualStep) {
    gdk::anim::Clip clip;
    const int total = gdk::anim::getClip(state.mesh, state.selectedAction, clip)
                        ? clip.frames
                        : 0;
    const bool moves = gdk::anim::objectClipPlaying(state.object) != 0;
    if (state.animPlaying && total > 1 && !moves) {
      state.animPlaying = false; // a clip without a loop has ended
    }
    // the light is set when something changes (m3dViewerApplyLight), only its
    // shadow has to follow the model
    static float sLastFrame = -1.0f;
    const float frame = gdk::anim::objectClipFrame(state.object).frame;
    ::scene::light_ctl* lctl = gdk_rt::light_ctl_for(state.keyLight);
    if (state.lightCastShadows && (moves || frame != sLastFrame) &&
        lctl != NULL && lctl->light() != NULL) {
      lctl->light()->mark_static_shadow_dirty();
    }
    sLastFrame = frame;
  }

  const bool wantsMeshDebug =
    state.showDebugBounds || state.showDebugNormals || state.showDebugSkeleton;
  const bool wantsLightDebug = state.showLightDebug;
  const bool wantsGrid = state.showXyGrid;

  if (global_settings != NULL) {
    global_settings->rendering.draw_light_debug = wantsLightDebug;
    if (wantsMeshDebug || wantsLightDebug || wantsGrid) {
      gdk::debug::debugDrawOn();
    } else {
      gdk::debug::debugDrawOff();
    }
  }

#ifdef ENV_MODE_DEBUG
  if (wantsLightDebug && visualStep) {
    drawViewerLightDebug(state);
  }
#endif

  if (wantsGrid && visualStep) {
    // squares of 1 cm, 10 cm, 1 m, 10 m..., as it suits the model
    float spacing = 1.0f;
    math::vec3 wmin;
    math::vec3 wmax;
    if (computeWorldMeshBounds(state, wmin, wmax, NULL)) {
      const float size = math::fmax((wmax - wmin).length(), 1e-3f);
      spacing = powf(10.0f, ceilf(log10f(size / 12.0f)));
    }
    const float halfExtent = 25.0f * spacing;
    const math::vec4 gridColor(0.62f, 0.66f, 0.62f, 1.0f);
    const math::vec4 axisColor(0.80f, 0.84f, 0.80f, 1.0f);
    const float z = 0.0f;
    const float min = -halfExtent;
    const float max = halfExtent;
    const int lineCount = (int)((max - min) / spacing) + 1;

    for (int i = 0; i < lineCount; i++) {
      const float coord = min + (float)i * spacing;
      const bool isAxis = math::fabsf(coord) < spacing * 0.01f;
      const math::vec4& col = isAxis ? axisColor : gridColor;
      const float width = isAxis ? 2.5f : 0.6f;

      gdk::debug::drawLine(math::vec3(coord, min, z),
                           math::vec3(coord, max, z),
                           width,
                           0,
                           col,
                           gdk::debug::DEBUG_DRAW_GRID);
      gdk::debug::drawLine(math::vec3(min, coord, z),
                           math::vec3(max, coord, z),
                           width,
                           0,
                           col,
                           gdk::debug::DEBUG_DRAW_GRID);
    }
  }

  if (!wantsMeshDebug || !visualStep) {
    return;
  }

  if (state.mesh <= 0) {
    return;
  }

  M3dViewerMeshInfo info = {};
  if (!m3dViewerGetMeshInfo(state.mesh, info) || !info.valid) {
    return;
  }

  const math::vec4 boundsColor(0.65f, 0.35f, 1.0f, 1.0f);
  const math::vec4 normalColor(0.3f, 0.85f, 1.0f, 1.0f);
  const math::vec4 skeletonColor(1.0f, 0.55f, 0.15f, 1.0f);

  if (state.showDebugBounds) {
    math::vec3 bmin = info.boundsMin;
    math::vec3 bmax = info.boundsMax;
    if (gdk::object::objectExist(state.object)) {
      const math::mat4 world = gdk_rt::object_world_transform(state.object);
      expandWorldAabb(world, info.boundsMin, info.boundsMax, bmin, bmax);
    }

    gdk::debug::drawBoxExtents(bmin, bmax, 1.5f, 0, boundsColor);

    if (gdk::object::objectExist(state.object)) {
      const math::vec3 objPos =
        gdk_rt::object_world_transform(state.object).getPos();
      gdk::debug::drawSphereAt(
        objPos, info.boundsRadius * 0.03f, 8, 2.0f, 0, boundsColor);
    }
  }

  if (state.showDebugNormals && info.hasGeometry) {
    const float normalScale = math::fmax(info.boundsRadius * 0.08f, 0.02f);
    drawMeshNormalsDebug(state.mesh, state.object, normalScale, normalColor);
  }

  if (state.showDebugSkeleton && info.bones > 0 &&
      gdk::object::objectExist(state.object)) {
    drawSkeletonDebug(state.object, info.boundsRadius * 0.012f, skeletonColor);
  }
}
