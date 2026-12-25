#include "./editor_orbit.h"

#include <engine/math/constants.h>
#include <engine/math/functions.h>
#include <math.h>
#include <engine/scene/camera/camballctl.h>
#include <engine/scene/camera/camera.h>
#include <engine/scene/scene.h>
#include <gdk/gdk.h>
#include <gdk/gdk_internal.h>

#include <imgui.h>
#include <ImGuizmo.h>

namespace editorCore {
namespace {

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

static ::scene::camera*
activeCamera()
{
  return gdk_rt::state().scene != NULL ? gdk_rt::state().scene->active_camera
                                       : NULL;
}

} // namespace

void
editorOrbitEnsure(EditorOrbit& orbit, const char* name)
{
  if (orbit.ball != NULL) {
    return;
  }
  ::scene::camera* cam = activeCamera();
  if (cam == NULL) {
    return;
  }
  orbit.ball = new ::scene::cam_ball_ctl(
    name != NULL ? name : "editor_orbit", cam);
}

void
editorOrbitShutdown(EditorOrbit& orbit)
{
  if (orbit.ball != NULL) {
    delete orbit.ball;
    orbit.ball = NULL;
  }
  orbit.orbitDrag = false;
  orbit.panDrag = false;
  orbit.rmbPending = false;
  orbit.mmbPending = false;
}

void
editorOrbitSync(EditorOrbit& orbit,
                  const math::vec3& camTarget,
                  float camDistance)
{
  gdk::pointCamera(camTarget);
  editorOrbitEnsure(orbit, "editor_orbit");
  if (orbit.ball != NULL) {
    orbit.ball->set_orbit_distance(math::fmax(0.15f, camDistance));
  }
}

bool
editorOrbitNavBlocked(const EditorViewport& vp)
{
  if (ImGuizmo::IsUsing()) {
    return true;
  }
  const ImVec2 mousePos = ImGui::GetIO().MousePos;
  if (vp.viewGizmoValid) {
    if (mousePos.x >= vp.viewGizmoMin.x && mousePos.x <= vp.viewGizmoMax.x &&
        mousePos.y >= vp.viewGizmoMin.y && mousePos.y <= vp.viewGizmoMax.y) {
      return true;
    }
    if (ImGui::GetIO().MouseDown[0]) {
      const ImVec2 clickPos = ImGui::GetIO().MouseClickedPos[0];
      if (clickPos.x >= vp.viewGizmoMin.x &&
          clickPos.x <= vp.viewGizmoMax.x &&
          clickPos.y >= vp.viewGizmoMin.y &&
          clickPos.y <= vp.viewGizmoMax.y) {
        return true;
      }
    }
  }
  if (ImGuizmo::IsOver()) {
    return true;
  }
  return false;
}

void
editorOrbitHandleNav(EditorOrbit& orbit,
                        const EditorViewport& vp,
                        math::vec3& camTarget,
                        float& camDistance,
                        bool inputAllowed)
{
  editorOrbitEnsure(orbit, "editor_orbit");
  ::scene::camera* cam = activeCamera();
  if (orbit.ball == NULL || cam == NULL) {
    return;
  }

  const ImGuiIO& io = ImGui::GetIO();
  const bool inVp = editorViewportContains(vp, io.MousePos);
  const bool startAllowed = inputAllowed && inVp && !editorOrbitNavBlocked(vp);
  const bool gestureActive =
    orbit.rmbPending || orbit.orbitDrag || orbit.mmbPending || orbit.panDrag;
  const bool allow = startAllowed || gestureActive;
  const bool rmbDown = io.MouseDown[1];
  const bool panDown = io.MouseDown[2];

  if (!allow) {
    orbit.rmbPending = false;
    orbit.orbitDrag = false;
    orbit.mmbPending = false;
    orbit.panDrag = false;
    return;
  }

  if (startAllowed && rmbDown && !orbit.rmbPending && !orbit.orbitDrag) {
    orbit.rmbPending = true;
    orbit.rmbStart = io.MousePos;
    orbit.ball->last_mouse_pos = math::vec2(io.MousePos.x, io.MousePos.y);
  }
  if (orbit.rmbPending && rmbDown) {
    const float dx = io.MousePos.x - orbit.rmbStart.x;
    const float dy = io.MousePos.y - orbit.rmbStart.y;
    if (dx * dx + dy * dy > 16.0f) {
      orbit.rmbPending = false;
      orbit.orbitDrag = true;
    }
  }
  if (orbit.orbitDrag && rmbDown) {
    orbit.ball->orbit_by_pixel_delta(io.MouseDelta.x, io.MouseDelta.y);
    camDistance = orbit.ball->radius;
  }
  if (!rmbDown) {
    orbit.rmbPending = false;
    orbit.orbitDrag = false;
  }

  if (startAllowed && panDown && !orbit.mmbPending && !orbit.panDrag) {
    orbit.mmbPending = true;
    orbit.mmbStart = io.MousePos;
  }
  if (orbit.mmbPending && panDown) {
    const float dx = io.MousePos.x - orbit.mmbStart.x;
    const float dy = io.MousePos.y - orbit.mmbStart.y;
    if (dx * dx + dy * dy > 25.0f) {
      orbit.mmbPending = false;
      orbit.panDrag = true;
    }
  }
  if (orbit.panDrag && panDown) {
    if (math::fabsf(io.MouseDelta.x) > 1e-5f ||
        math::fabsf(io.MouseDelta.y) > 1e-5f) {
      const float scale = math::fmax(0.0015f, orbit.ball->radius * 0.0025f);
      const math::vec3 offs =
        (cam->right().normal() * (-io.MouseDelta.x) -
         cam->up().normal() * io.MouseDelta.y) *
        scale;
      cam->set_look_at(cam->look_at() + offs);
      cam->set_pos(cam->pos() + offs);
      cam->recompute_basis_vectors();
      orbit.ball->sync_from_camera();
      camTarget = cam->look_at();
      camDistance = orbit.ball->radius;
    }
  }
  if (!panDown) {
    orbit.mmbPending = false;
    orbit.panDrag = false;
  }

  if (startAllowed && math::fabsf(io.MouseWheel) > 1e-4f) {
    const float dist = math::fmax(
      0.15f, orbit.ball->radius * math::powf(1.12f, -io.MouseWheel));
    orbit.ball->set_orbit_distance(dist);
    camDistance = orbit.ball->radius;
  }
}

void
editorOrbitDrawViewGizmos(EditorOrbit& orbit,
                              EditorViewport& vp,
                              float camDistance)
{
  vp.viewGizmoValid = false;
  ::scene::camera* cam = activeCamera();
  if (cam == NULL) {
    return;
  }

  cam->recompute_basis_vectors();
  const math::vec3 camRight = cam->right().normal();
  const math::vec3 camUp = cam->up().normal();
  const math::vec3 worldAxes[3] = {
    cGLOBAL_VEC_SIDE, cGLOBAL_VEC_FORWARD, cGLOBAL_VEC_UP};
  const ImU32 axisColors[3] = {
    IM_COL32(230, 70, 70, 230),
    IM_COL32(70, 220, 90, 230),
    IM_COL32(80, 140, 255, 230)};
  const char* axisLabels[3] = {"X", "Y", "Z"};

  ImVec2 origin(52.0f, ImGui::GetIO().DisplaySize.y - 52.0f);
  if (vp.valid) {
    origin = ImVec2(vp.min.x + 52.0f, vp.max.y - 52.0f);
  }
  ImDrawList* dl = ImGui::GetForegroundDrawList();
  for (int i = 0; i < 3; i++) {
    float sx = worldAxes[i].dot(camRight);
    float sy = -worldAxes[i].dot(camUp);
    const float len2d = math::sqrtf(sx * sx + sy * sy);
    if (len2d < 0.08f) {
      continue;
    }
    sx /= len2d;
    sy /= len2d;
    const ImVec2 tip(origin.x + sx * 36.0f, origin.y + sy * 36.0f);
    drawAxisArrow(dl, origin, tip, axisColors[i]);
    dl->AddText(ImVec2(tip.x + 4.0f, tip.y - 6.0f), axisColors[i], axisLabels[i]);
  }

  const ImVec2 gizmoSize(100.0f, 100.0f);
  ImVec2 gizmoPos(ImGui::GetIO().DisplaySize.x - gizmoSize.x - 10.0f, 10.0f);
  if (vp.valid) {
    gizmoPos = ImVec2(vp.max.x - gizmoSize.x - 10.0f, vp.min.y + 10.0f);
  }
  vp.viewGizmoMin = gizmoPos;
  vp.viewGizmoMax = ImVec2(gizmoPos.x + gizmoSize.x, gizmoPos.y + gizmoSize.y);
  vp.viewGizmoValid = true;

  ImGuizmo::SetDrawlist(ImGui::GetForegroundDrawList(ImGui::GetMainViewport()));
  editorViewportSetGizmoRect(vp);

  math::mat4 viewBefore = cam->get_view_mat4();
  math::mat4 view = viewBefore;
  ImGuizmo::ViewManipulate(
    &view.e00, math::fmax(0.15f, camDistance), gizmoPos, gizmoSize,
    IM_COL32(0, 0, 0, 48));
  if (!viewMatNearEqual(viewBefore, view)) {
    const math::mat4 viewInv = view.inverse();
    const math::vec3 eye = viewInv.getPos();
    const math::vec3 pivot = cam->look_at();
    math::vec3 offset = eye - pivot;
    if (offset.length2() > 1e-8f) {
      cam->set_pos(pivot +
                   offset.normal() * math::fmax(0.15f, camDistance));
      cam->recompute_basis_vectors();
      editorOrbitEnsure(orbit, "editor_orbit");
      if (orbit.ball != NULL) {
        orbit.ball->sync_from_camera();
      }
    }
  }
}

void
editorOrbitFrameAabb(EditorOrbit& orbit,
                        math::vec3& camTarget,
                        float& camDistance,
                        const math::vec3& bmin,
                        const math::vec3& bmax)
{
  ::scene::camera* cam = activeCamera();
  camTarget = (bmin + bmax) * 0.5f;
  const math::vec3 extents = bmax - bmin;
  const float radius = extents.length() * 0.5f;
  if (cam == NULL || radius < 1e-4f) {
    camDistance = math::fmax(0.15f, camDistance);
  } else {
    const float halfVFov = cam->fov * 0.5f * cDEG2RAD;
    const float halfHFov = atanf(tanf(halfVFov) * cam->aspect);
    const float distV = radius / sinf(halfVFov);
    const float distH = radius / sinf(halfHFov);
    camDistance = math::fmax(0.15f, math::fmax(distV, distH) * 1.02f);
  }
  editorOrbitSync(orbit, camTarget, camDistance);
}

} // namespace editorCore
