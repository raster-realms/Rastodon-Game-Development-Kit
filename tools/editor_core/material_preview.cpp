#include "./material_preview.h"
#include "./material_editor.h"

#include <engine/game/game.h>
#include <platforms/gles/common/framebuffer.h>
#include <platforms/gles/common/glstate.h>
#include <platforms/gles/common/texture.h>
#include <engine/math/constants.h>
#include <engine/math/functions.h>
#include <engine/math/mat4.h>
#include <engine/math/quat.h>
#include <engine/macros.h>
#include <engine/math/vec2.h>
#include <engine/math/vec3.h>
#include <engine/platf.h>
#include <engine/scene/visual/core/material.h>
#include <engine/scene/visual/meshes/mesh.h>
#include <engine/data/memstore/assets.h>
#include <platforms/gles/common/shaders/shader.h>
#include <platforms/gles/common/shaders/shadercode.h>
#include <platforms/gles/common/shaders/uniformdata.h>
#include <gdk/gdk.h>
#include <gdk/gdk_engine.h>

#include <GL/glew.h>
#include <imgui.h>
#include <stdio.h>
#include <string.h>

namespace editorCore {
namespace {

enum
{
  MATERIAL_PREVIEW_SIZE = 160,
  MATERIAL_PREVIEW_FBO_SIZE = 256
};

struct PreviewProgram
{
  char fragKey[512];
  gl::shader_program* program;
  gl::shader_code* vertCode;
  gl::shader_code* fragCode;
};

struct PreviewState
{
  int shapeMeshes[MATERIAL_PREVIEW_SHAPE_COUNT];
  int lastMaterial;
  int lastShape;
  char lastFragKey[512];
  float orbitYaw;
  gl::framebuffer* fb;
  gl::texture* colorTex;
  gl::texture* depthTex;
  PreviewProgram program;
  bool ready;
};

static PreviewState sPreview;
static int sPreviewWhiteTex = 0;

static bool
shaderCodeReady(const gl::shader_code* code)
{
  return code != NULL && code->id != 0 && code->id != cNPOS32;
}

static const MaterialProperty*
findMaterialProp(const MaterialDesc& mat, const char* key)
{
  if (key == NULL) {
    return NULL;
  }
  for (int i = 0; i < mat.propCount; ++i) {
    if (strcmp(mat.props[i].key, key) == 0) {
      return &mat.props[i];
    }
  }
  return NULL;
}

static void
copyBounded(char* dst, int dstSize, const char* src);

static int
ensurePreviewWhiteTex()
{
  if (sPreviewWhiteTex > 0 && gdk::texture::textureExist(sPreviewWhiteTex)) {
    return sPreviewWhiteTex;
  }
  static const uint8_t px[4] = {255, 255, 255, 255};
  sPreviewWhiteTex =
    gdk::texture::createTextureFromPixels("__mat_preview_white", 1, 1, 4, px);
  return sPreviewWhiteTex;
}

static void
parentDir(const char* path, char* out, int outSize)
{
  copyBounded(out, outSize, path);
  char* last = NULL;
  for (char* p = out; *p != '\0'; ++p) {
    if (*p == '\\' || *p == '/') {
      last = p;
    }
  }
  if (last != NULL) {
    *last = '\0';
  }
}

static void
joinPath(char* out, int outSize, const char* dir, const char* file)
{
  if (file != NULL) {
    while (file[0] == '.' && (file[1] == '/' || file[1] == '\\')) {
      file += 2;
    }
  }
  if (file != NULL && (file[0] == '/' || file[0] == '\\' ||
                       (file[0] != '\0' && file[1] == ':'))) {
    copyBounded(out, outSize, file);
    return;
  }
  if (dir == NULL || dir[0] == '\0') {
    copyBounded(out, outSize, file);
    return;
  }
  copyBounded(out, outSize, dir);
  const int n = (int)strlen(out);
  if (n <= 0) {
    copyBounded(out, outSize, file);
    return;
  }
  if (out[n - 1] != '/' && out[n - 1] != '\\' && n + 1 < outSize) {
    out[n] = platf::path_separator();
    out[n + 1] = '\0';
  }
  const int m = (int)strlen(out);
  if (m + 1 < outSize && file != NULL) {
    strncat(out, file, (size_t)outSize - (size_t)m - 1);
  }
}

static void
resolveMapFilePath(const char* origin,
                   const char* browseDir,
                   const char* file,
                   char* out,
                   int outSize)
{
  if (file == NULL || file[0] == '\0') {
    out[0] = '\0';
    return;
  }
  if (file[0] == '/' || file[0] == '\\' || (file[0] != '\0' && file[1] == ':')) {
    copyBounded(out, outSize, file);
    return;
  }
  if (origin != NULL && origin[0] != '\0') {
    char dir[512];
    parentDir(origin, dir, (int)sizeof(dir));
    joinPath(out, outSize, dir, file);
    if (platf::fileExists(out)) {
      return;
    }
  }
  if (browseDir != NULL && browseDir[0] != '\0') {
    joinPath(out, outSize, browseDir, file);
    if (platf::fileExists(out)) {
      return;
    }
  }
  copyBounded(out, outSize, file);
}

static bool
isAlbedoMapKey(const char* key)
{
  return key != NULL &&
         (strcmp(key, "texture0") == 0 || strcmp(key, "texture_sampler") == 0 ||
          strcmp(key, "map_Kd") == 0 || strcmp(key, "map_kd") == 0);
}

static bool
previewTextureUsable(::gl::texture* tex, bool forSampler2D)
{
  if (tex == NULL || tex->id() == 0) {
    return false;
  }
  if (forSampler2D) {
    return tex->texture_type() == GL_TEXTURE_2D;
  }
  return tex->texture_type() == GL_TEXTURE_2D ||
         tex->texture_type() == GL_TEXTURE_2D_ARRAY;
}

static ::gl::texture*
previewAlbedoTexture(MaterialEditor& ed, MaterialDesc& mat)
{
  for (int i = 0; i < mat.mapCount; ++i) {
    MaterialTexMap& map = mat.maps[i];
    if (!isAlbedoMapKey(map.key)) {
      continue;
    }
    if (map.texture > 0 && gdk::texture::textureExist(map.texture)) {
      ::gl::texture* tex = gdk_rt::texture_for(map.texture);
      if (previewTextureUsable(tex, true)) {
        return tex;
      }
    }
    if (map.path[0] != '\0') {
      const int named = gdk::texture::findTexture(map.path);
      if (named > 0) {
        ::gl::texture* tex = gdk_rt::texture_for(named);
        if (previewTextureUsable(tex, true)) {
          map.texture = named;
          return tex;
        }
      }

      char resolved[512];
      resolved[0] = '\0';
      char lookupOrigin[512];
      lookupOrigin[0] = '\0';
      if (ed.textureLookup != NULL) {
        char file[512];
        if (ed.textureLookup(map.path,
                             file,
                             (int)sizeof(file),
                             lookupOrigin,
                             (int)sizeof(lookupOrigin),
                             ed.textureLookupUser)) {
          resolveMapFilePath(lookupOrigin[0] != '\0' ? lookupOrigin : mat.origin,
                             ed.browseDir,
                             file,
                             resolved,
                             (int)sizeof(resolved));
        }
      }
      if (resolved[0] == '\0') {
        resolveMapFilePath(mat.origin,
                           ed.browseDir,
                           map.path,
                           resolved,
                           (int)sizeof(resolved));
      }
      if (resolved[0] != '\0' && platf::fileExists(resolved)) {
        const int handle = gdk::texture::loadTexture(resolved);
        if (handle > 0) {
          map.texture = handle;
          map.owned = true;
          ::gl::texture* tex = gdk_rt::texture_for(handle);
          if (previewTextureUsable(tex, true)) {
            return tex;
          }
        }
      }
    }
  }

  const int white = ensurePreviewWhiteTex();
  if (white > 0) {
    return gdk_rt::texture_for(white);
  }
  return NULL;
}

static void
bindPreviewSampler(gl::shader_program* prog,
                   const char* uniformName,
                   int unit,
                   ::gl::texture* tex)
{
  if (prog == NULL || uniformName == NULL || tex == NULL || tex->id() == 0) {
    return;
  }
  tex->bind(unit);
  const _size loc = prog->get_uniform_locat(uniformName);
  if (loc != cNPOS && loc != (_size)GL_INVALID_INDEX) {
    gl::shader::uniform1i(loc, unit);
  }
}

static const char*
previewShapeLabel(int shape)
{
  switch (shape) {
  case MATERIAL_PREVIEW_SHAPE_CUBE:
    return "Cube";
  case MATERIAL_PREVIEW_SHAPE_PLANE:
    return "Plane";
  default:
    return "Sphere";
  }
}

static void
releasePreviewProgram()
{
  if (sPreview.program.program != NULL) {
    delete sPreview.program.program;
    sPreview.program.program = NULL;
  }
  if (sPreview.program.vertCode != NULL) {
    delete sPreview.program.vertCode;
    sPreview.program.vertCode = NULL;
  }
  if (sPreview.program.fragCode != NULL) {
    delete sPreview.program.fragCode;
    sPreview.program.fragCode = NULL;
  }
  sPreview.program.fragKey[0] = '\0';
  sPreview.lastFragKey[0] = '\0';
}

static void
releasePreviewFbo()
{
  mSAFE_DELETE(sPreview.fb);
  mSAFE_DELETE(sPreview.colorTex);
  mSAFE_DELETE(sPreview.depthTex);
}

static void
copyBounded(char* dst, int dstSize, const char* src)
{
  if (dst == NULL || dstSize <= 0) {
    return;
  }
  if (src == NULL) {
    dst[0] = '\0';
    return;
  }
  strncpy(dst, src, (size_t)dstSize - 1);
  dst[dstSize - 1] = '\0';
}

static bool
resolveDataShaderPath(const char* relPath, char* out, int outSize)
{
  if (out == NULL || outSize <= 0 || relPath == NULL || relPath[0] == '\0') {
    return false;
  }
  data::asset_load_args largs;
  const structs::string resolved = data::try_resolve_asset_full_filename(
    structs::string(relPath), largs.data_dirs);
  if (resolved.is_empty()) {
    return false;
  }
  copyBounded(out, outSize, resolved.cstr());
  return true;
}

// the file of the shader that the material is drawn with
static bool
materialFragPath(const ::scene::visual::material* mat, char* out, int outSize)
{
  const gl::shader_program* prog =
    mat->get_shader()->programs_list()[gl::shader_program::PROGRAM_RENDERPASS];
  if (prog == NULL || prog->fragment_code() == NULL) {
    return false;
  }
  copyBounded(out, outSize, prog->fragment_code()->m_shader_filename.cstr());
  return out[0] != '\0';
}

static void
ensurePreviewFbo()
{
  const int w = MATERIAL_PREVIEW_FBO_SIZE;
  const int h = MATERIAL_PREVIEW_FBO_SIZE;
  if (sPreview.fb != NULL && sPreview.colorTex != NULL &&
      sPreview.colorTex->getWidth() == (uint32)w &&
      sPreview.colorTex->getHeight() == (uint32)h) {
    return;
  }
  releasePreviewFbo();
  const gl::texture::tex_params texParams(
    GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE, GL_LINEAR, GL_LINEAR);
  sPreview.colorTex = new gl::texture("__mat_preview_color",
                                      (uint32)w,
                                      (uint32)h,
                                      GL_RGBA,
                                      GL_RGBA,
                                      GL_UNSIGNED_BYTE,
                                      texParams);
  sPreview.depthTex = new gl::texture("__mat_preview_depth",
                                       (uint32)w,
                                       (uint32)h,
                                       GL_DEPTH_COMPONENT,
                                       GL_DEPTH_COMPONENT,
                                       GL_UNSIGNED_INT,
                                       texParams);
  structs::list<gl::texture*> colors;
  colors.push_back(sPreview.colorTex);
  sPreview.fb =
    new gl::framebuffer((uint32)w, (uint32)h, colors, sPreview.depthTex);
}

static gl::shader_program*
ensurePreviewProgram(const char* fragPath)
{
  if (fragPath == NULL || fragPath[0] == '\0') {
    return NULL;
  }
  if (sPreview.program.program != NULL &&
      strcmp(sPreview.program.fragKey, fragPath) == 0) {
    return sPreview.program.program;
  }

  releasePreviewProgram();

  char vertPath[512];
  char fbFragPath[512];
  if (!resolveDataShaderPath("./shaders/common/mesh/mesh.vert",
                             vertPath,
                             (int)sizeof(vertPath))) {
    return NULL;
  }

  structs::hashmap<structs::string, structs::string> defs(4);
  defs.set(structs::string("MATERIAL_PREVIEW_PASS"), structs::string("1"));

  sPreview.program.vertCode = new gl::shader_code(
    structs::string("__mat_preview_vert"),
    structs::string(vertPath),
    GL_VERTEX_SHADER,
    defs);
  sPreview.program.fragCode = new gl::shader_code(
    structs::string("__mat_preview_frag"),
    structs::string(fragPath),
    GL_FRAGMENT_SHADER,
    defs);
  if (!shaderCodeReady(sPreview.program.vertCode) ||
      !shaderCodeReady(sPreview.program.fragCode)) {
    if (!resolveDataShaderPath("./shaders/pipelines/deferred/mesh/textured.frag",
                               fbFragPath,
                               (int)sizeof(fbFragPath))) {
      releasePreviewProgram();
      return NULL;
    }
    delete sPreview.program.fragCode;
    sPreview.program.fragCode = new gl::shader_code(
      structs::string("__mat_preview_frag_fb"),
      structs::string(fbFragPath),
      GL_FRAGMENT_SHADER,
      defs);
  }
  if (sPreview.program.vertCode == NULL ||
      sPreview.program.fragCode == NULL ||
      !shaderCodeReady(sPreview.program.vertCode) ||
      !shaderCodeReady(sPreview.program.fragCode)) {
    releasePreviewProgram();
    return NULL;
  }

  sPreview.program.program = new gl::shader_program(
    structs::string("__mat_preview_prog"),
    sPreview.program.vertCode,
    sPreview.program.fragCode);
  if (sPreview.program.program == NULL) {
    releasePreviewProgram();
    return NULL;
  }

  copyBounded(sPreview.program.fragKey,
              (int)sizeof(sPreview.program.fragKey),
              fragPath);
  return sPreview.program.program;
}

static int
ensureShapeMesh(int shape)
{
  if (shape < 0 || shape >= MATERIAL_PREVIEW_SHAPE_COUNT) {
    shape = MATERIAL_PREVIEW_SHAPE_SPHERE;
  }
  if (sPreview.shapeMeshes[shape] > 0 &&
      gdk::mesh::meshExist(sPreview.shapeMeshes[shape])) {
    return sPreview.shapeMeshes[shape];
  }

  gdk_rt::ensure_runtime();
  int mesh = 0;
  switch (shape) {
  case MATERIAL_PREVIEW_SHAPE_CUBE:
    mesh = gdk::mesh::createMeshCube(2.0f);
    break;
  case MATERIAL_PREVIEW_SHAPE_PLANE:
    mesh = gdk::mesh::createMeshBox(2.0f, 0.05f, 2.0f);
    break;
  default:
    mesh = gdk::mesh::createMeshSphere(2.0f);
    break;
  }
  sPreview.shapeMeshes[shape] = mesh;
  return mesh;
}

static void
previewOrbitViewMatrix(const math::vec3& camPos,
                       const math::vec3& target,
                       math::mat4& viewOut)
{
  math::vec3 d_ = (target - camPos).normal();
  math::vec3 r_ = d_.cross(cGLOBAL_VEC_UP);
  if (r_.length2() < 1e-8f) {
    r_ = d_.cross(cGLOBAL_VEC_SIDE);
    if (r_.length2() < 1e-8f) {
      r_ = cGLOBAL_VEC_SIDE;
    }
  }
  r_ = r_.normal();
  const math::vec3 u_ = r_.cross(d_).normal();

  viewOut.identity();
  viewOut.right() = r_;
  viewOut.dir() = -d_;
  viewOut.up() = u_;
  viewOut = viewOut.transpose();
  math::mat4 transl_ = math::mat4(1.0f);
  transl_.setPos(-camPos);
  viewOut = viewOut * transl_;
}

static bool
buildOrbitMatrices(const math::vec3& target,
                   float distance,
                   float pitchRad,
                   float yawRad,
                   math::mat4& projOut,
                   math::mat4& viewOut,
                   math::vec3& camPosOut)
{
  camPosOut = target + math::vec3(distance * cosf(pitchRad) * sinf(yawRad),
                                  -distance * cosf(pitchRad) * cosf(yawRad),
                                  distance * sinf(pitchRad));
  previewOrbitViewMatrix(camPosOut, target, viewOut);
  projOut = math::mat4(45.0f, 1.0f, 0.1f, 100.0f);
  return true;
}

static void
bindPreviewMaterialUniforms(gl::shader_program* prog,
                              MaterialEditor& ed,
                              ::scene::visual::material* live)
{
  if (prog == NULL || live == NULL) {
    return;
  }

  MaterialDesc* mat = materialEditorCurrent(ed);
  ::gl::texture* albedo = NULL;
  if (mat != NULL) {
    albedo = previewAlbedoTexture(ed, *mat);

    math::vec3 scale(1.0f, 1.0f, 1.0f);
    math::vec3 offset(0.0f, 0.0f, 0.0f);
    const MaterialProperty* scaleProp = findMaterialProp(*mat, "scale0");
    const MaterialProperty* offsetProp = findMaterialProp(*mat, "offset0");
    if (scaleProp != NULL &&
        (scaleProp->kind == MATERIAL_PROP_VEC3 ||
         scaleProp->kind == MATERIAL_PROP_COLOR)) {
      scale = math::vec3(scaleProp->v[0], scaleProp->v[1], scaleProp->v[2]);
    }
    if (offsetProp != NULL &&
        (offsetProp->kind == MATERIAL_PROP_VEC3 ||
         offsetProp->kind == MATERIAL_PROP_COLOR)) {
      offset = math::vec3(offsetProp->v[0], offsetProp->v[1], offsetProp->v[2]);
    }
    const _size locScale = prog->get_uniform_locat("scale0");
    const _size locOffset = prog->get_uniform_locat("offset0");
    if (locScale != cNPOS && locScale != (_size)GL_INVALID_INDEX) {
      gl::shader::uniform3f(locScale, scale);
    }
    if (locOffset != cNPOS && locOffset != (_size)GL_INVALID_INDEX) {
      gl::shader::uniform3f(locOffset, offset);
    }
  }

  gl::uniform_data& vars = live->vars;
  for (int di = 0; di < vars.uniforms_texmap.size(); ++di) {
    structs::pair<structs::string&, structs::pair<gl::texture_binding, _size>&>
      keyval = vars.uniforms_texmap.keyval(di);
    if (isAlbedoMapKey(keyval.first.cstr())) {
      continue;
    }
    gl::texture_binding& texbind = keyval.second.first;
    gl::texture* tex = texbind.first.get_texture();
    if (tex == NULL) {
      continue;
    }
    tex->bind(texbind.second);
    const _size loc = prog->get_uniform_locat(keyval.first.cstr());
    if (loc != cNPOS && loc != (_size)GL_INVALID_INDEX) {
      gl::shader::uniform1i(loc, texbind.second);
    }
  }

  for (int si = 0; si < vars.uniforms_float.size(); ++si) {
    structs::pair<structs::string&, structs::pair<float, _size>&> keyval =
      vars.uniforms_float.keyval(si);
    const _size loc = prog->get_uniform_locat(keyval.first.cstr());
    if (loc != cNPOS && loc != (_size)GL_INVALID_INDEX) {
      gl::shader::uniform1f(loc, keyval.second.first);
    }
  }

  for (int si = 0; si < vars.uniforms_vec3.size(); ++si) {
    structs::pair<structs::string&, structs::pair<math::vec3, _size>&> keyval =
      vars.uniforms_vec3.keyval(si);
    if (strcmp(keyval.first.cstr(), "scale0") == 0 ||
        strcmp(keyval.first.cstr(), "offset0") == 0) {
      continue;
    }
    const _size loc = prog->get_uniform_locat(keyval.first.cstr());
    if (loc != cNPOS && loc != (_size)GL_INVALID_INDEX) {
      gl::shader::uniform3f(loc, keyval.second.first);
    }
  }

  for (int si = 0; si < vars.uniforms_vec4.size(); ++si) {
    structs::pair<structs::string&, structs::pair<math::vec4, _size>&> keyval =
      vars.uniforms_vec4.keyval(si);
    const _size loc = prog->get_uniform_locat(keyval.first.cstr());
    if (loc != cNPOS && loc != (_size)GL_INVALID_INDEX) {
      gl::shader::uniform4f(loc, keyval.second.first);
    }
  }

  for (int si = 0; si < vars.uniforms_mat4.size(); ++si) {
    structs::pair<structs::string&, structs::pair<math::mat4, _size>&> keyval =
      vars.uniforms_mat4.keyval(si);
    const _size loc = prog->get_uniform_locat(keyval.first.cstr());
    if (loc != cNPOS && loc != (_size)GL_INVALID_INDEX) {
      gl::shader::uniform16f(loc, keyval.second.first, false);
    }
  }

  if (albedo != NULL) {
    bindPreviewSampler(prog, "texture0", 0, albedo);
    if (mat != NULL) {
      for (int i = 0; i < mat->mapCount; ++i) {
        const MaterialTexMap& map = mat->maps[i];
        if (!isAlbedoMapKey(map.key) || strcmp(map.key, "texture0") == 0) {
          continue;
        }
        bindPreviewSampler(prog, map.key, 0, albedo);
      }
    }
  }
}

static void
bindPreviewDrawUniforms(gl::shader_program* prog,
                        const math::mat4& proj,
                        const math::mat4& view,
                        const math::vec3& camPos)
{
  if (prog == NULL) {
    return;
  }
  prog->use();
  const math::vec2 viewport((float)MATERIAL_PREVIEW_FBO_SIZE,
                            (float)MATERIAL_PREVIEW_FBO_SIZE);
  prog->bind_render_uniforms(&proj, &view, &viewport, &camPos);
  const math::vec3 trPos(0.0f, 0.0f, 0.0f);
  const math::quat trRot;
  math::mat3 trScl;
  trScl.identity();
  const _size locPos = prog->get_uniform_locat("tr_pos");
  const _size locRot = prog->get_uniform_locat("tr_rot");
  const _size locScl = prog->get_uniform_locat("tr_scl");
  if (locPos != cNPOS && locPos != (_size)GL_INVALID_INDEX) {
    gl::shader::uniform3f(locPos, trPos);
  }
  if (locRot != cNPOS && locRot != (_size)GL_INVALID_INDEX) {
    gl::shader::uniform4f(locRot, trRot);
  }
  if (locScl != cNPOS && locScl != (_size)GL_INVALID_INDEX) {
    gl::shader::uniform9f(locScl, trScl, false);
  }
  const _size locClip = prog->get_uniform_locat("clip_vec");
  const _size locParams = prog->get_uniform_locat("params");
  if (locClip != cNPOS && locClip != (_size)GL_INVALID_INDEX) {
    gl::shader::uniform4f(locClip, math::vec4(0.0f, 0.0f, 0.0f, 0.0f));
  }
  if (locParams != cNPOS && locParams != (_size)GL_INVALID_INDEX) {
    gl::shader::uniform4f(locParams, math::vec4(0.0f, 0.0f, 0.0f, 0.0f));
  }
}

static void
syncMaterial(MaterialEditor& ed)
{
  if (materialEditorCurrent(ed) == NULL) {
    return;
  }
  if (ed.gdkMaterial != sPreview.lastMaterial || ed.dirty) {
    materialEditorApply(ed);
    sPreview.lastMaterial = ed.gdkMaterial;
  }
}

static bool
renderPreview(MaterialEditor& ed, float dt)
{
  syncMaterial(ed);
  const MaterialDesc* desc = materialEditorCurrent(ed);
  if (desc == NULL || ed.gdkMaterial <= 0 ||
      !gdk::material::materialExist(ed.gdkMaterial)) {
    return false;
  }

  ::scene::visual::material* live = gdk_rt::material_for(ed.gdkMaterial);
  if (live == NULL || live->get_shader() == NULL) {
    return false;
  }

  char fragPath[512];
  if (!materialFragPath(live, fragPath, (int)sizeof(fragPath))) {
    return false;
  }
  gl::shader_program* prog = ensurePreviewProgram(fragPath);
  if (prog == NULL) {
    return false;
  }

  const int shape = ed.previewShape;
  const int meshHandle = ensureShapeMesh(shape);
  ::scene::visual::mesh* mesh = gdk_rt::mesh_for(meshHandle);
  if (mesh == NULL) {
    return false;
  }

  ensurePreviewFbo();
  if (sPreview.fb == NULL) {
    return false;
  }

  sPreview.orbitYaw += dt * 0.45f;
  const float distance = 3.2f;
  const float pitch = 22.0f * cDEG2RAD;
  const math::vec3 target(0.0f, 0.0f, 0.0f);
  math::mat4 proj;
  math::mat4 view;
  math::vec3 camPos;
  if (!buildOrbitMatrices(
        target, distance, pitch, sPreview.orbitYaw, proj, view, camPos)) {
    return false;
  }

  gl::state_snapshot glState;
  glState.save();

  sPreview.fb->bind();
  glViewport(0, 0, MATERIAL_PREVIEW_FBO_SIZE, MATERIAL_PREVIEW_FBO_SIZE);
  glClearColor(0.08f, 0.08f, 0.10f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LEQUAL);

  bindPreviewDrawUniforms(prog, proj, view, camPos);
  bindPreviewMaterialUniforms(prog, ed, live);

  prog->use();
  mesh->bind();
  mesh->render(0);
  mesh->unbind();

  sPreview.fb->unbind();
  glState.restore();
  sPreview.lastShape = shape;
  copyBounded(sPreview.lastFragKey, (int)sizeof(sPreview.lastFragKey), fragPath);
  return true;
}

} // namespace

void
materialPreviewInit()
{
  memset(&sPreview, 0, sizeof(sPreview));
  sPreview.lastMaterial = -1;
  sPreview.lastShape = -1;
  sPreview.orbitYaw = 0.0f;
}

void
materialPreviewShutdown()
{
  releasePreviewProgram();
  releasePreviewFbo();
  if (sPreviewWhiteTex > 0 && gdk::texture::textureExist(sPreviewWhiteTex)) {
    gdk::texture::deleteTexture(sPreviewWhiteTex);
  }
  sPreviewWhiteTex = 0;
  for (int i = 0; i < MATERIAL_PREVIEW_SHAPE_COUNT; ++i) {
    if (sPreview.shapeMeshes[i] > 0 && gdk::mesh::meshExist(sPreview.shapeMeshes[i])) {
      gdk::mesh::deleteMesh(sPreview.shapeMeshes[i]);
    }
    sPreview.shapeMeshes[i] = 0;
  }
  memset(&sPreview, 0, sizeof(sPreview));
}

void
materialPreviewDraw(MaterialEditor& ed, float dt)
{
  if (!ed.showPreview || materialEditorCurrent(ed) == NULL) {
    return;
  }

  gdk_rt::ensure_runtime();
  renderPreview(ed, dt);

  ImGui::TextUnformatted("Preview");
  int shape = ed.previewShape;
  if (shape < 0 || shape >= MATERIAL_PREVIEW_SHAPE_COUNT) {
    shape = MATERIAL_PREVIEW_SHAPE_SPHERE;
  }
  if (ImGui::BeginCombo("Shape", previewShapeLabel(shape))) {
    for (int i = 0; i < MATERIAL_PREVIEW_SHAPE_COUNT; ++i) {
      const bool selected = i == ed.previewShape;
      if (ImGui::Selectable(previewShapeLabel(i), selected)) {
        ed.previewShape = i;
      }
      if (selected) {
        ImGui::SetItemDefaultFocus();
      }
    }
    ImGui::EndCombo();
  }

  const float size = (float)MATERIAL_PREVIEW_SIZE;
  const ImVec2 imageSize(size, size);
  if (sPreview.colorTex != NULL && sPreview.colorTex->id() != 0) {
    ImGui::Image((ImTextureID)(intptr_t)sPreview.colorTex->id(),
                 imageSize,
                 ImVec2(0.0f, 1.0f),
                 ImVec2(1.0f, 0.0f));
  } else {
    ImGui::Dummy(imageSize);
    ImGui::TextDisabled("Preview unavailable");
  }
}

} // namespace editorCore
