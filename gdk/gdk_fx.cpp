#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/scene/visual/effects/particle_emitter.h>
#include <engine/scene/visual/effects/trail_renderer.h>
#include <engine/scene/visual/effects/decal_spawner.h>
#include <engine/scene/visual/effects/decal_pool.h>
#include <engine/scene/visual/effects/billboard_pool.h>
#include <engine/scene/visual/effects/effects.h>
#include <engine/scene/visual/effects/effects_util.h>
#include <engine/scene/visual/meshes/billboard.h>

static ::scene::visual::effects::particle_emitter*
particle_emitter_for(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return NULL;
  }
  return obj->particle_emitter().ref();
}

static ::scene::visual::effects::trail_renderer*
trail_renderer_for(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return NULL;
  }
  return obj->trail_renderer().ref();
}

static ::scene::visual::billboard*
billboard_for(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return NULL;
  }
  return mDYN_CAST(::scene::visual::billboard*, obj->drawable_inst().ref());
}

void
gdk::fx::createParticleEmitter(int object)
{
  gdk_rt::ensure_runtime();
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return;
  }
  if (obj->particle_emitter().ref() != NULL) {
    return;
  }
  obj->set(new ::scene::visual::effects::particle_emitter(), true, false);
}

void
gdk::fx::deleteParticleEmitter(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL || obj->particle_emitter().ref() == NULL) {
    return;
  }
  obj->unset(::data::component_type::COMP_PARTICLE_EMITTER);
}

void
gdk::fx::setParticleEmitterEnabled(int object, int enabled)
{
  ::scene::visual::effects::particle_emitter* emitter =
    particle_emitter_for(object);
  if (emitter == NULL) {
    return;
  }
  emitter->enabled = enabled != 0;
}

void
gdk::fx::setParticleEmitterRate(int object, float rate)
{
  ::scene::visual::effects::particle_emitter* emitter =
    particle_emitter_for(object);
  if (emitter == NULL) {
    return;
  }
  emitter->spawn_rate = rate;
}

void
gdk::fx::setParticleEmitterLifetime(int object, float lifetime)
{
  ::scene::visual::effects::particle_emitter* emitter =
    particle_emitter_for(object);
  if (emitter == NULL) {
    return;
  }
  emitter->particle_lifetime = lifetime;
}

void
gdk::fx::setParticleEmitterRadius(int object, float radius)
{
  ::scene::visual::effects::particle_emitter* emitter =
    particle_emitter_for(object);
  if (emitter == NULL) {
    return;
  }
  emitter->spawn_radius = radius;
}

void
gdk::fx::setParticleEmitterVelocity(int object, float x, float y, float z)
{
  ::scene::visual::effects::particle_emitter* emitter =
    particle_emitter_for(object);
  if (emitter == NULL) {
    return;
  }
  emitter->velocity = ::math::vec3(x, y, z);
}

void
gdk::fx::setParticleEmitterSpread(int object, float spread)
{
  ::scene::visual::effects::particle_emitter* emitter =
    particle_emitter_for(object);
  if (emitter == NULL) {
    return;
  }
  emitter->velocity_spread = spread;
}

void
gdk::fx::setParticleEmitterSpin(int object, float spin)
{
  ::scene::visual::effects::particle_emitter* emitter =
    particle_emitter_for(object);
  if (emitter == NULL) {
    return;
  }
  emitter->spin = spin;
}

void
gdk::fx::setParticleEmitterFall(int object, float fall, float airDrag)
{
  ::scene::visual::effects::particle_emitter* emitter = particle_emitter_for(object);
  if (emitter == NULL) {
    return;
  }
  emitter->fall = fall;
  emitter->air_drag = airDrag;
}

void
gdk::fx::setParticleEmitterSize(int object, float size)
{
  ::scene::visual::effects::particle_emitter* emitter =
    particle_emitter_for(object);
  if (emitter == NULL) {
    return;
  }
  emitter->size = size;
}

void
gdk::fx::setParticleEmitterTexture(int object, const char* path)
{
  ::scene::visual::effects::particle_emitter* emitter =
    particle_emitter_for(object);
  if (emitter == NULL) {
    return;
  }
  emitter->set_texture(path);
}

void
gdk::fx::createTrailRenderer(int object)
{
  gdk_rt::ensure_runtime();
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return;
  }
  if (obj->trail_renderer().ref() != NULL) {
    return;
  }
  obj->set(new ::scene::visual::effects::trail_renderer(), true, true);
  obj->set_is_updated();
}

void
gdk::fx::deleteTrailRenderer(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL || obj->trail_renderer().ref() == NULL) {
    return;
  }
  obj->unset(::data::component_type::COMP_TRAIL_RENDERER);
}

void
gdk::fx::setTrailEnabled(int object, int enabled)
{
  ::scene::visual::effects::trail_renderer* trail = trail_renderer_for(object);
  if (trail == NULL) {
    return;
  }
  trail->enabled = enabled != 0;
}

void
gdk::fx::setTrailWidth(int object, float width)
{
  ::scene::visual::effects::trail_renderer* trail = trail_renderer_for(object);
  if (trail == NULL) {
    return;
  }
  trail->width = width;
}

void
gdk::fx::setTrailFollowObject(int object, int follow)
{
  ::scene::visual::effects::trail_renderer* trail = trail_renderer_for(object);
  if (trail == NULL) {
    return;
  }
  trail->follow_object = follow != 0;
}

void
gdk::fx::setTrailMinSegmentLen(int object, float length)
{
  ::scene::visual::effects::trail_renderer* trail = trail_renderer_for(object);
  if (trail == NULL) {
    return;
  }
  trail->min_segment_len = length;
}

void
gdk::fx::setTrailLength(int object, float length)
{
  ::scene::visual::effects::trail_renderer* trail = trail_renderer_for(object);
  if (trail == NULL) {
    return;
  }
  trail->length = length;
}

void
gdk::fx::setTrailSections(int object, int sections)
{
  ::scene::visual::effects::trail_renderer* trail = trail_renderer_for(object);
  if (trail == NULL) {
    return;
  }
  trail->sections = sections;
}

void
gdk::fx::createBillboard(int object)
{
  gdk_rt::ensure_runtime();
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return;
  }
  if (obj->drawable_inst().ref() != NULL) {
    return;
  }
  ::scene::visual::billboard* bb = new ::scene::visual::billboard();
  bb->build();
  obj->set(bb, true, true);
  obj->set_is_updated();
}

void
gdk::fx::deleteBillboard(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL || billboard_for(object) == NULL) {
    return;
  }
  obj->unset(::data::component_type::COMP_DRAWABLE_INST);
}

void
gdk::fx::setBillboardEnabled(int object, int enabled)
{
  ::scene::visual::billboard* bb = billboard_for(object);
  if (bb == NULL) {
    return;
  }
  bb->enabled = enabled != 0;
  bb->sync_to_pool();
}

void
gdk::fx::setBillboardSize(int object, float size)
{
  ::scene::visual::billboard* bb = billboard_for(object);
  if (bb == NULL) {
    return;
  }
  bb->set_size(size);
}

void
gdk::fx::setBillboardMode(int object, int mode)
{
  ::scene::visual::billboard* bb = billboard_for(object);
  if (bb == NULL) {
    return;
  }
  bb->set_mode(::scene::visual::billboard::type_from_int(mode));
}

void
gdk::fx::setBillboardTexture(int object, const char* path)
{
  ::scene::visual::billboard* bb = billboard_for(object);
  if (bb == NULL) {
    return;
  }
  bb->set_texture(path);
}

int
gdk::fx::spawnBillboard(float x,
                 float y,
                 float z,
                 float size,
                 int mode,
                 const char* texture)
{
  gdk_rt::ensure_runtime();
  ::scene::visual::effects::init_effects_visuals();
  ::gl::texture* albedo = NULL;
  if (texture != NULL && texture[0] != '\0') {
    albedo = ::scene::visual::effects::load_effects_texture(texture);
  }
  const float half = ::math::fmax(size * 0.5f, 0.001f);
  return ::scene::visual::effects::billboard_pool::get().spawn(
    ::math::vec3(x, y, z),
    half,
    half,
    mode,
    albedo);
}


int
gdk::fx::spawnBillboardRect(float x, float y, float z, float width, float height, int mode, const char* texture)
{
  gdk_rt::ensure_runtime();
  ::scene::visual::effects::init_effects_visuals();
  ::gl::texture* albedo = NULL;
  if (texture != NULL && texture[0] != '\0') {
    albedo = ::scene::visual::effects::load_effects_texture(texture);
  }
  return ::scene::visual::effects::billboard_pool::get().spawn(::math::vec3(x, y, z),
                                                            ::math::fmax(width * 0.5f, 0.001f),
                                                            ::math::fmax(height * 0.5f, 0.001f),
                                                            mode,
                                                            albedo);
}
void
gdk::fx::despawnBillboard(int slot)
{
  ::scene::visual::effects::billboard_pool::get().release(slot);
}
void
gdk::fx::setBillboardCrown(int slot, int shape, float middle)
{
  ::scene::visual::effects::billboard_pool::get().set_crown(slot, shape, middle);
}

static ::scene::visual::effects::decal_spawner*
decal_spawner_for(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return NULL;
  }
  return obj->decal_spawner().ref();
}

void
gdk::fx::createDecalSpawner(int object)
{
  gdk_rt::ensure_runtime();
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return;
  }
  if (obj->decal_spawner().ref() != NULL) {
    return;
  }
  obj->set(new ::scene::visual::effects::decal_spawner(), true, false);
}

void
gdk::fx::deleteDecalSpawner(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL || obj->decal_spawner().ref() == NULL) {
    return;
  }
  obj->unset(::data::component_type::COMP_DECALSPAWNER);
}

void
gdk::fx::setDecalSpawnerEnabled(int object, int enabled)
{
  ::scene::visual::effects::decal_spawner* spawner = decal_spawner_for(object);
  if (spawner == NULL) {
    return;
  }
  spawner->enabled = enabled != 0;
}

void
gdk::fx::setDecalSpawnerSize(int object, float size)
{
  ::scene::visual::effects::decal_spawner* spawner = decal_spawner_for(object);
  if (spawner == NULL) {
    return;
  }
  spawner->size = size;
}

void
gdk::fx::setDecalSpawnerLifetime(int object, float lifetime)
{
  ::scene::visual::effects::decal_spawner* spawner = decal_spawner_for(object);
  if (spawner == NULL) {
    return;
  }
  spawner->lifetime = lifetime;
}

void
gdk::fx::setDecalSpawnerInterval(int object, float interval)
{
  ::scene::visual::effects::decal_spawner* spawner = decal_spawner_for(object);
  if (spawner == NULL) {
    return;
  }
  spawner->spawn_interval = interval;
}

void
gdk::fx::setDecalSpawnerTexture(int object, const char* path)
{
  ::scene::visual::effects::decal_spawner* spawner = decal_spawner_for(object);
  if (spawner == NULL) {
    return;
  }
  spawner->set_texture(path);
}

int
gdk::fx::projectDecal(int object)
{
  gdk_rt::ensure_runtime();
  ::scene::visual::effects::decal_spawner* spawner = decal_spawner_for(object);
  if (spawner == NULL) {
    return 0;
  }
  return spawner->try_spawn_decal() ? 1 : 0;
}

// the decal box's frame: x across, y down (the shader projects along +y), z
// along, with its half sizes as the scale
static bool
decal_box_basis(const gdk::fx::DecalBox& d, ::math::basis& basis)
{
  if (gdk_rt::eng(d.down).length2() < 1e-8f) {
    return false;
  }
  const ::math::vec3 y = gdk_rt::eng(d.down).normal();
  ::math::vec3 z = gdk_rt::eng(d.along) - y * gdk_rt::eng(d.along).dot(y);
  if (z.length2() < 1e-8f) {
    return false;
  }
  z = z.normal();
  const ::math::vec3 x = y.cross(z);
  float qx, qy, qz, qw;
  const float tr = x.x + y.y + z.z;
  if (tr > 0.0f) {
    const float s = ::math::sqrtf(tr + 1.0f) * 2.0f;
    qw = 0.25f * s;
    qx = (y.z - z.y) / s;
    qy = (z.x - x.z) / s;
    qz = (x.y - y.x) / s;
  } else if (x.x > y.y && x.x > z.z) {
    const float s = ::math::sqrtf(1.0f + x.x - y.y - z.z) * 2.0f;
    qw = (y.z - z.y) / s;
    qx = 0.25f * s;
    qy = (y.x + x.y) / s;
    qz = (z.x + x.z) / s;
  } else if (y.y > z.z) {
    const float s = ::math::sqrtf(1.0f + y.y - x.x - z.z) * 2.0f;
    qw = (z.x - x.z) / s;
    qx = (y.x + x.y) / s;
    qy = 0.25f * s;
    qz = (z.y + y.z) / s;
  } else {
    const float s = ::math::sqrtf(1.0f + z.z - x.x - y.y) * 2.0f;
    qw = (x.y - y.x) / s;
    qx = (z.x + x.z) / s;
    qy = (z.y + y.z) / s;
    qz = 0.25f * s;
  }
  basis.set_pos(d.pos);
  basis.set_rot(::math::quat(qx, qy, qz, qw).normal());
  basis.set_scale(::math::mat3(::math::vec3(::math::fmax(d.width * 0.5f, 0.001f),
                                            ::math::fmax(d.depth * 0.5f, 0.001f),
                                            ::math::fmax(d.length * 0.5f, 0.001f))));
  return true;
}

// the decal pool, ready in the active scene (false: no scene or visuals)
static bool
decal_pool_ready()
{
  gdk_rt::ensure_runtime();
  ::scene::scene* scn = ::scene::scene::active_scene;
  if (scn == NULL) {
    return false;
  }
  if (!::scene::visual::effects::are_effects_visuals_ready()) {
    ::scene::visual::effects::init_effects_visuals();
    if (!::scene::visual::effects::are_effects_visuals_ready()) {
      return false;
    }
  }
  ::scene::visual::effects::register_with_scene(scn);
  ::scene::visual::effects::decal_pool::get().ensure(scn);
  return true;
}

int
gdk::fx::createDecal(const DecalBox& d)
{
  ::math::basis basis;
  if (!decal_pool_ready() || !decal_box_basis(d, basis)) {
    return 0;
  }
  ::gl::texture* albedo = NULL;
  if (d.texture != NULL && d.texture[0] != '\0') {
    albedo = ::scene::visual::effects::load_effects_texture(d.texture);
  }
  const int slot = ::scene::visual::effects::decal_pool::get().spawn_pinned(
    basis, albedo, d.strength, ::math::vec4(1.0f, d.vScale, 0.0f, d.vOffset));
  return slot >= 0 ? slot + 1 : 0;
}

void
gdk::fx::moveDecal(int decal, const DecalBox& d)
{
  ::math::basis basis;
  if (decal <= 0 || !decal_box_basis(d, basis)) {
    return;
  }
  ::scene::visual::effects::decal_pool::get().move_pinned(decal - 1, basis, d.strength);
}

void
gdk::fx::deleteDecal(int decal)
{
  if (decal > 0) {
    ::scene::visual::effects::decal_pool::get().release_pinned(decal - 1);
  }
}

int
gdk::fx::projectDecalBox(const DecalBox& d)
{
  gdk_rt::ensure_runtime();
  ::scene::scene* scn = ::scene::scene::active_scene;
  if (scn == NULL) {
    return 0;
  }
  if (!::scene::visual::effects::are_effects_visuals_ready()) {
    ::scene::visual::effects::init_effects_visuals();
    if (!::scene::visual::effects::are_effects_visuals_ready()) {
      return 0;
    }
  }
  // the decal draw list needs the scene registration (material binding,
  // per-instance draw) a decal spawner refreshes every frame
  ::scene::visual::effects::register_with_scene(scn);
  ::scene::visual::effects::decal_pool::get().ensure(scn);

  // box axes: x across, y down (the shader projects along +y), z along;
  // x = y cross z keeps the frame right-handed
  if (gdk_rt::eng(d.down).length2() < 1e-8f) {
    return 0;
  }
  const ::math::vec3 y = gdk_rt::eng(d.down).normal();
  ::math::vec3 z = gdk_rt::eng(d.along) - y * gdk_rt::eng(d.along).dot(y);
  if (z.length2() < 1e-8f) {
    return 0;
  }
  z = z.normal();
  const ::math::vec3 x = y.cross(z);
  // rotation matrix (columns x, y, z) to quaternion
  float qx, qy, qz, qw;
  const float tr = x.x + y.y + z.z;
  if (tr > 0.0f) {
    const float s = ::math::sqrtf(tr + 1.0f) * 2.0f;
    qw = 0.25f * s;
    qx = (y.z - z.y) / s;
    qy = (z.x - x.z) / s;
    qz = (x.y - y.x) / s;
  } else if (x.x > y.y && x.x > z.z) {
    const float s = ::math::sqrtf(1.0f + x.x - y.y - z.z) * 2.0f;
    qw = (y.z - z.y) / s;
    qx = 0.25f * s;
    qy = (y.x + x.y) / s;
    qz = (z.x + x.z) / s;
  } else if (y.y > z.z) {
    const float s = ::math::sqrtf(1.0f + y.y - x.x - z.z) * 2.0f;
    qw = (z.x - x.z) / s;
    qx = (y.x + x.y) / s;
    qy = 0.25f * s;
    qz = (z.y + y.z) / s;
  } else {
    const float s = ::math::sqrtf(1.0f + z.z - x.x - y.y) * 2.0f;
    qw = (x.y - y.x) / s;
    qx = (z.x + x.z) / s;
    qy = (z.y + y.z) / s;
    qz = 0.25f * s;
  }
  ::math::basis basis;
  basis.set_pos(d.pos);
  basis.set_rot(::math::quat(qx, qy, qz, qw).normal());
  basis.set_scale(::math::mat3(::math::vec3(::math::fmax(d.width * 0.5f, 0.001f),
                                            ::math::fmax(d.depth * 0.5f, 0.001f),
                                            ::math::fmax(d.length * 0.5f, 0.001f))));
  ::gl::texture* albedo = NULL;
  if (d.texture != NULL && d.texture[0] != '\0') {
    albedo = ::scene::visual::effects::load_effects_texture(d.texture);
  }
  return ::scene::visual::effects::decal_pool::get().spawn(basis,
                                                           ::math::fmax(d.lifetime, 0.01f),
                                                           albedo,
                                                           d.strength,
                                                           d.fadeTime,
                                                           ::math::vec4(1.0f, d.vScale, 0.0f, d.vOffset))
           ? 1
           : 0;
}

void
gdk::fx::clearDecals(void)
{
  gdk_rt::ensure_runtime();
  ::scene::visual::effects::decal_pool::get().clear_active();
}

void
gdk::fx::setEffectsPaused(int paused)
{
  ::scene::visual::effects::set_effects_paused(paused != 0);
}
