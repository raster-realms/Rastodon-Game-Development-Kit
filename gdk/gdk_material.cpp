#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/data/memstore/memstore.h>
#include <engine/game/game.h>
#include <engine/scene/scene.h>
#include <engine/scene/visual/core/m3d_material.h>
#include <engine/math/vec3.h>
#include <engine/math/vec4.h>
#include <platforms/gles/common/shaders/shader.h>

static ::structs::string
alloc_material_key(const char* prefix)
{
  char keyBuf[64];
  static int matSerial = 0;
  ::platf::snprintf(keyBuf, sizeof(keyBuf), "%s_%d", prefix, ++matSerial);
  return ::structs::string(keyBuf);
}

static ::scene::visual::material*
resolve_material(int material)
{
  return gdk_rt::material_for(material);
}

// The draw order, as asset files give it: the translucent materials after the
// others, then by their priority (-999 .. 999), then by their number in the store.
static float
own_priority(const ::scene::visual::material* mat)
{
  return (float)(((double)mat->priority - (mat->is_translucent ? 1e6 : 0.0) - (double)mat->id) / 1e3);
}

static void
set_draw_order(::scene::visual::material* mat, bool translucent, float priority)
{
  priority = priority < -999.0f ? -999.0f : (priority > 999.0f ? 999.0f : priority);
  mat->is_translucent = translucent;
  mat->priority = (float)((translucent ? 1e6 : 0.0) + (double)priority * 1e3 + (double)mat->id);
  if (::scene::scene::active_scene != NULL) {
    ::scene::scene::active_scene->priorities_changed();
  }
}

int
gdk::material::loadMaterial(const char* name)
{
  if (name == NULL) {
    return 0;
  }

  gdk_rt::ensure_runtime();
  if (game_instance == NULL || game_instance->assets == NULL) {
    return 0;
  }

  ::scene::visual::material** matObj =
    game_instance->assets->materials_map[::structs::string(name)];
  if (matObj == NULL || *matObj == NULL) {
    mLOG(::platf::log_type::WARNING,
         "GDK: gdk::material::loadMaterial could not find material \"%s\".",
         name);
    return 0;
  }

  const int material = gdk_rt::alloc_material_handle();
  if (material == 0) {
    return 0;
  }

  gdk_rt::runtime_state& rs = gdk_rt::state();
  rs.materials.set(material, *matObj);
  rs.material_owned[material] = false;
  return material;
}

int
gdk::material::createMaterial(const char* name)
{
  if (name == NULL) {
    return 0;
  }

  gdk_rt::ensure_runtime();
  if (game_instance == NULL || game_instance->assets == NULL) {
    return 0;
  }

  const int material = gdk_rt::alloc_material_handle();
  if (material == 0) {
    return 0;
  }

  ::scene::visual::material* def = gdk_rt::default_material();
  ::scene::visual::material* mat = new ::scene::visual::material(
    alloc_material_key(name), def != NULL ? def->get_shader() : NULL);
  if (def != NULL) {
    // the default's pictures and values as well (its white texture0, Kd white):
    // without them a new material samples whatever texture is bound
    mat->vars.uniforms_texmap = def->vars.uniforms_texmap;
    mat->vars.uniforms_float = def->vars.uniforms_float;
    mat->vars.uniforms_vec3 = def->vars.uniforms_vec3;
    mat->vars.uniforms_vec4 = def->vars.uniforms_vec4;
    mat->vars.set_shader(mat->get_shader()); // (their places in the new one)
  }
  game_instance->assets->add_material(mat);
  set_draw_order(mat, false, 0.0f); // (now that it has its number)

  gdk_rt::runtime_state& rs = gdk_rt::state();
  rs.materials.set(material, mat);
  rs.material_owned[material] = true;
  return material;
}

void
gdk::material::deleteMaterial(int material)
{
  ::scene::visual::material* mat = gdk_rt::material_for(material);
  if (mat == NULL) {
    return;
  }

  gdk_rt::runtime_state& rs = gdk_rt::state();
  if (rs.material_owned[material]) {
    if (game_instance != NULL && game_instance->assets != NULL &&
        mat->storeref != NULL) {
      game_instance->assets->remove_material(mat->name);
    }
    mSAFE_DELETE(mat);
  }
  rs.materials.set(material, NULL);
  rs.material_owned[material] = false;
}

int
gdk::material::materialExist(int material)
{
  return gdk_rt::material_for(material) != NULL ? 1 : 0;
}

int
gdk::material::materialCount(void)
{
  gdk_rt::ensure_runtime();
  return gdk_rt::state().materials.count();
}

int
gdk::material::materialAt(int index)
{
  gdk_rt::ensure_runtime();
  const gdk_rt::runtime_state& rs = gdk_rt::state();
  return index >= 0 && index < rs.materials.count() ? rs.materials.at(index) : 0;
}

const char*
gdk::material::materialName(int material)
{
  ::scene::visual::material* mat = gdk_rt::material_for(material);
  if (mat == NULL || mat->name.cstr() == NULL) {
    return "";
  }
  return mat->name.cstr();
}

void
gdk::material::setMeshMaterial(int mesh, int material)
{
  ::scene::visual::mesh* m = gdk_rt::mesh_for(mesh);
  ::scene::visual::material* mat = resolve_material(material);
  gdk_rt::set_mesh_material(m, mat);
}

int
gdk::material::meshMaterialCount(int mesh)
{
  ::scene::visual::mesh* m = gdk_rt::mesh_for(mesh);
  return m != NULL ? (int)m->meshdata.default_mat_refs.size() : 0;
}

void
gdk::material::setMeshMaterialAt(int mesh, int index, int material)
{
  ::scene::visual::mesh* m = gdk_rt::mesh_for(mesh);
  ::scene::visual::material* mat = resolve_material(material);
  if (m == NULL || mat == NULL || index < 0 ||
      index >= (int)m->meshdata.default_mat_refs.size()) {
    return;
  }
  m->meshdata.default_mat_refs[index] = mat->get_reference();
}

void
gdk::material::setMaterialShadowCutout(int material, int cutout)
{
  ::scene::visual::material* mat = gdk_rt::material_for(material);
  if (mat != NULL) {
    mat->shadow_bind_textures = cutout != 0;
  }
}

void
gdk::material::setMaterialShader(int material, int shader)
{
  ::scene::visual::material* mat = gdk_rt::material_for(material);
  if (mat == NULL || shader <= 0 ||
      shader >= gdk_rt::MAX_GDK_SHADERS) {
    return;
  }
  ::gl::shader* shad = gdk_rt::state().shaders[shader];
  if (shad == NULL) {
    return;
  }
  mat->set_shader(shad);
  ::scene::visual::complete_m3d_material(mat);
}

void
gdk::material::setMaterialFloat(int material, const char* uniform, float value)
{
  ::scene::visual::material* mat = gdk_rt::material_for(material);
  if (mat == NULL || uniform == NULL) {
    return;
  }
  mat->vars.set_float(::structs::string(uniform), value);
}

void
gdk::material::setMaterialVec3(int material,
                  const char* uniform,
                  const gdk::Vec3& vec)
{
  ::scene::visual::material* mat = gdk_rt::material_for(material);
  if (mat == NULL || uniform == NULL) {
    return;
  }
  ::math::vec3 vecCopy = vec;
  mat->vars.set_vec3(::structs::string(uniform), vecCopy);
}

void
gdk::material::setMaterialVec4(int material,
                  const char* uniform,
                  const gdk::Vec4& vec)
{
  ::scene::visual::material* mat = gdk_rt::material_for(material);
  if (mat == NULL || uniform == NULL) {
    return;
  }
  ::math::vec4 vecCopy = vec;
  mat->vars.set_vec4(::structs::string(uniform), vecCopy);
}

void
gdk::material::setMaterialColor(int material, const gdk::Vec4& color)
{
  // Kd, as the engine's shaders read it; color, for shaders of a game's own
  gdk::material::setMaterialVec4(material, "Kd", color);
  gdk::material::setMaterialVec4(material, "color", color);
}

void
gdk::material::setMaterialTranslucent(int material, int translucent)
{
  ::scene::visual::material* mat = gdk_rt::material_for(material);
  if (mat == NULL) {
    return;
  }
  set_draw_order(mat, translucent != 0, own_priority(mat));
}

void
gdk::material::setMaterialPriority(int material, float priority)
{
  ::scene::visual::material* mat = gdk_rt::material_for(material);
  if (mat == NULL) {
    return;
  }
  set_draw_order(mat, mat->is_translucent, priority);
}
