#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/geom/transform.h>
#include <engine/math/constants.h>
#include <engine/math/functions.h>
#include <engine/math/vec3.h>
#include <engine/scene/lights/lightctl.h>
#include <engine/scene/scene.h>

static ::scene::light::light_type
gdk_light_type(int lightType)
{
  switch (lightType) {
    case gdk::light::LIGHT_PROJ:
      return ::scene::light::LIGHT_TYPE_PROJ;
    case gdk::light::LIGHT_PROJ_CONE:
      return ::scene::light::LIGHT_TYPE_PROJ_CONE;
    case gdk::light::LIGHT_OMNI:
      return ::scene::light::LIGHT_TYPE_OMNI;
    default:
      return ::scene::light::LIGHT_TYPE_PROJ_CONE;
  }
}

int
gdk::light::createLight(int lightType)
{
  gdk_rt::ensure_runtime();
  const int lightHandle = gdk_rt::alloc_light_handle();
  if (lightHandle == 0) {
    return 0;
  }

  ::data::game_object* obj = gdk_rt::spawn_light(gdk_light_type(lightType));
  if (obj == NULL) {
    return 0;
  }

  gdk_rt::state().lights.set(lightHandle, obj);
  return lightHandle;
}

void
gdk::light::deleteLight(int light)
{
  if (gdk_rt::light_for(light) == NULL) {
    return;
  }
  gdk_rt::destroy_light_slot(light);
}

int
gdk::light::lightExist(int light)
{
  return gdk_rt::light_for(light) != NULL ? 1 : 0;
}

void
gdk::light::setLightEnabled(int light, int enabled)
{
  ::scene::light_ctl* lctl = gdk_rt::light_ctl_for(light);
  if (lctl == NULL) {
    return;
  }
  lctl->enabled = enabled != 0;
  lctl->refresh_runtime();
}

void
gdk::light::setLightCastShadows(int light, int castShadows)
{
  ::scene::light_ctl* lctl = gdk_rt::light_ctl_for(light);
  if (lctl == NULL) {
    return;
  }
  lctl->cast_shadows = castShadows != 0;
  lctl->refresh_runtime();
}

void
gdk::light::setLightColor(int light, const gdk::Vec3& color)
{
  ::scene::light_ctl* lctl = gdk_rt::light_ctl_for(light);
  if (lctl == NULL) {
    return;
  }
  lctl->color = color;
  lctl->refresh_runtime();
}

void
gdk::light::setLightIntensity(int light, float intensity)
{
  ::scene::light_ctl* lctl = gdk_rt::light_ctl_for(light);
  if (lctl == NULL) {
    return;
  }
  lctl->intensity = intensity;
  lctl->refresh_runtime();
}

void
gdk::light::setLightRange(int light, float range)
{
  ::scene::light_ctl* lctl = gdk_rt::light_ctl_for(light);
  if (lctl == NULL) {
    return;
  }
  lctl->range = range;
  lctl->refresh_runtime();
}

void
gdk::light::setLightSpotAngle(int light, float angle)
{
  ::scene::light_ctl* lctl = gdk_rt::light_ctl_for(light);
  if (lctl == NULL) {
    return;
  }
  lctl->spot_angle_deg = angle * cRAD2DEG; // (the engine's are degrees)
  lctl->refresh_runtime();
}

void
gdk::light::setLightArea(int light, int areaId)
{
  ::scene::light_ctl* lctl = gdk_rt::light_ctl_for(light);
  if (lctl == NULL) {
    return;
  }
  lctl->area_id = areaId > 0 ? (_size)areaId : cNPOS;
  lctl->refresh_runtime();
}

static ::geom::transform*
light_object_transform(int light)
{
  ::data::game_object* obj = gdk_rt::light_for(light);
  if (obj == NULL) {
    return NULL;
  }
  return obj->transform().ref();
}

static ::math::quat
quat_from_to(const ::math::vec3& fromUnit, const ::math::vec3& toUnit)
{
  const float dot = fromUnit.dot(toUnit);
  if (dot > 0.9999f) {
    return ::math::quat(0.0f, 0.0f, 0.0f, 1.0f);
  }
  if (dot < -0.9999f) {
    ::math::vec3 axis = cGLOBAL_VEC_UP.cross(fromUnit);
    if (axis.length2() < 1e-8f) {
      axis = cGLOBAL_VEC_SIDE.cross(fromUnit);
    }
    return ::math::quat(axis.normal(), cPI);
  }
  const ::math::vec3 axis = fromUnit.cross(toUnit).normal();
  return ::math::quat(axis, ::acosf(::math::clamp(dot, -1.0f, 1.0f)));
}

static void
set_object_world_look_at(::data::game_object* obj,
                         ::geom::transform* tr,
                         ::scene::light_ctl* lctl,
                         const ::math::vec3& worldPos,
                         const ::math::vec3& target)
{
  if (obj == NULL || tr == NULL) {
    return;
  }

  const ::math::vec3 dir = (gdk_rt::eng(target) - worldPos).normal();
  const ::math::quat worldRot = quat_from_to(cGLOBAL_VEC_FORWARD, dir);
  tr->set_world_pose(worldPos, worldRot);

  if (lctl != NULL) {
    lctl->aim_target = target;
    lctl->use_aim_target = true;
    lctl->refresh_runtime();
  }
}

void
gdk::light::positionLight(int light, const gdk::Vec3& worldPos)
{
  ::data::game_object* obj = gdk_rt::light_for(light);
  ::geom::transform* tr = light_object_transform(light);
  if (obj == NULL || tr == NULL) {
    return;
  }

  tr->recompute_transform(false);
  tr->set_world_pose(worldPos, tr->world().rot());
}

gdk::Vec3
gdk::light::lightPosition(int light)
{
  ::data::game_object* obj = gdk_rt::light_for(light);
  if (obj == NULL) {
    return ::math::vec3(0.0f);
  }
  ::geom::transform* tr = obj->transform().ref();
  return tr != NULL ? tr->world().pos() : ::math::vec3(0.0f);
}

void
gdk::light::setLightWorldLookAt(int light,
                      const gdk::Vec3& worldPos,
                      const gdk::Vec3& target)
{
  ::data::game_object* obj = gdk_rt::light_for(light);
  ::scene::light_ctl* lctl = gdk_rt::light_ctl_for(light);
  ::geom::transform* tr = light_object_transform(light);
  if (obj == NULL || lctl == NULL || tr == NULL) {
    return;
  }

  set_object_world_look_at(obj, tr, lctl, worldPos, target);
}

void
gdk::light::pointLight(int light, const gdk::Vec3& target)
{
  ::data::game_object* obj = gdk_rt::light_for(light);
  ::geom::transform* tr = light_object_transform(light);
  if (obj == NULL || tr == NULL) {
    return;
  }

  tr->recompute_transform(false);
  gdk::light::setLightWorldLookAt(light, tr->world().pos(), target);
}

static ::scene::light_ctl*
object_light_ctl(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return NULL;
  }
  return obj->light_ctl().ref();
}

int
gdk::light::objectForLight(int light)
{
  ::data::game_object* obj = gdk_rt::light_for(light);
  if (obj == NULL) {
    return 0;
  }
  return gdk_rt::ensure_scene_object_id(obj);
}

int
gdk::light::objectHasLight(int object)
{
  return object_light_ctl(object) != NULL ? 1 : 0;
}

static int
db_light_type_from_ctl(::scene::light::light_type type)
{
  switch (type) {
    case ::scene::light::LIGHT_TYPE_PROJ:
      return gdk::light::LIGHT_PROJ;
    case ::scene::light::LIGHT_TYPE_OMNI:
      return gdk::light::LIGHT_OMNI;
    default:
      return gdk::light::LIGHT_PROJ_CONE;
  }
}

void
gdk::light::createObjectLight(int object, int lightType)
{
  gdk_rt::ensure_runtime();
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL || obj->light_ctl().ref() != NULL) {
    return;
  }
  obj->set(new ::scene::light_ctl(gdk_light_type(lightType)), true, false);
  if (gdk_rt::state().scene != NULL) {
    gdk_rt::state().scene->connect_light_ctl(obj);
  }
}

int
gdk::light::objectLightType(int object)
{
  ::scene::light_ctl* lctl = object_light_ctl(object);
  if (lctl == NULL) {
    return gdk::light::LIGHT_PROJ_CONE;
  }
  return db_light_type_from_ctl(lctl->light_type);
}

void
gdk::light::setObjectLightType(int object, int lightType)
{
  ::scene::light_ctl* lctl = object_light_ctl(object);
  if (lctl == NULL) {
    return;
  }
  lctl->rebuild_light_type(gdk_light_type(lightType));
}

void
gdk::light::setObjectLightEnabled(int object, int enabled)
{
  ::scene::light_ctl* lctl = object_light_ctl(object);
  if (lctl == NULL) {
    return;
  }
  lctl->enabled = enabled != 0;
  lctl->refresh_runtime();
}

void
gdk::light::setObjectLightCastShadows(int object, int castShadows)
{
  ::scene::light_ctl* lctl = object_light_ctl(object);
  if (lctl == NULL) {
    return;
  }
  lctl->cast_shadows = castShadows != 0;
  lctl->refresh_runtime();
}

void
gdk::light::setObjectLightUseDynamicShadow(int object, int useDynamicShadow)
{
  ::scene::light_ctl* lctl = object_light_ctl(object);
  if (lctl == NULL) {
    return;
  }
  lctl->use_dynamic_shadow = useDynamicShadow != 0;
  lctl->refresh_runtime();
}

void
gdk::light::setObjectLightColor(int object, const gdk::Vec3& color)
{
  ::scene::light_ctl* lctl = object_light_ctl(object);
  if (lctl == NULL) {
    return;
  }
  lctl->color = color;
  lctl->refresh_runtime();
}

void
gdk::light::setObjectLightIntensity(int object, float intensity)
{
  ::scene::light_ctl* lctl = object_light_ctl(object);
  if (lctl == NULL) {
    return;
  }
  lctl->intensity = intensity;
  lctl->refresh_runtime();
}

void
gdk::light::setObjectLightRange(int object, float range)
{
  ::scene::light_ctl* lctl = object_light_ctl(object);
  if (lctl == NULL) {
    return;
  }
  lctl->range = range;
  lctl->refresh_runtime();
}

void
gdk::light::setObjectLightSpotAngle(int object, float angle)
{
  ::scene::light_ctl* lctl = object_light_ctl(object);
  if (lctl == NULL) {
    return;
  }
  lctl->spot_angle_deg = angle * cRAD2DEG; // (the engine's are degrees)
  lctl->refresh_runtime();
}

void
gdk::light::setObjectLightArea(int object, int areaId)
{
  ::scene::light_ctl* lctl = object_light_ctl(object);
  if (lctl == NULL) {
    return;
  }
  lctl->area_id = areaId > 0 ? (_size)areaId : cNPOS;
  lctl->refresh_runtime();
}

void
gdk::light::pointObjectLight(int object, const gdk::Vec3& target)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  ::scene::light_ctl* lctl = object_light_ctl(object);
  if (obj == NULL || lctl == NULL) {
    return;
  }

  ::geom::transform* tr = obj->transform().ref();
  if (tr == NULL) {
    return;
  }

  tr->recompute_transform(false);
  const ::math::vec3 worldPos = tr->world().pos();
  const ::math::vec3 dir = (gdk_rt::eng(target) - worldPos).normal();
  tr->set_world_pose(worldPos, quat_from_to(cGLOBAL_VEC_FORWARD, dir));

  lctl->aim_target = target;
  lctl->use_aim_target = true;
  lctl->refresh_runtime();
}

void
gdk::light::createSun(void)
{
  gdk_rt::ensure_runtime();
  gdk_rt::create_sun();
  gdk_rt::finalize_scene_object(gdk_rt::sun_for());
}

void
gdk::light::deleteSun(void)
{
  gdk_rt::destroy_sun();
}

int
gdk::light::sunExist(void)
{
  return gdk_rt::sun_for() != NULL ? 1 : 0;
}

void
gdk::light::setSunEnabled(int enabled)
{
  ::scene::light_ctl* lctl = gdk_rt::sun_ctl_for();
  if (lctl == NULL) {
    return;
  }
  lctl->enabled = enabled != 0;
  lctl->refresh_runtime();
}

void
gdk::light::setSunCastShadows(int castShadows)
{
  ::scene::light_ctl* lctl = gdk_rt::sun_ctl_for();
  if (lctl == NULL) {
    return;
  }
  lctl->cast_shadows = castShadows != 0;
  lctl->refresh_runtime();
}

void
gdk::light::setSunShadowBounds(const gdk::Vec3& boundsMin, const gdk::Vec3& boundsMax, int mapSize)
{
  ::scene::light_ctl* lctl = gdk_rt::sun_ctl_for();
  if (lctl == NULL) {
    return;
  }
  lctl->sun_world_min = boundsMin;
  lctl->sun_world_max = boundsMax;
  lctl->sun_world_size = mapSize > 0 ? mapSize : 0;
  lctl->refresh_runtime();
}

void
gdk::light::setSunCascadeSplits(float split0, float split1, float split2, float split3)
{
  ::scene::light_ctl* lctl = gdk_rt::sun_ctl_for();
  if (lctl == NULL) {
    return;
  }
  const float s[4] = { split0, split1, split2, split3 };
  for (int i = 0; i < 4; ++i) {
    lctl->sun_cascade_split_set[i] = s[i] > 0.0f ? s[i] : 0.0f;
  }
  lctl->refresh_runtime();
}

void
gdk::light::rebakeSunShadow(void)
{
  ::scene::light_ctl* lctl = gdk_rt::sun_ctl_for();
  if (lctl == NULL) {
    return;
  }
  ++lctl->sun_world_revision;
  lctl->refresh_runtime();
}

void
gdk::light::setSunColor(const gdk::Vec3& color)
{
  ::scene::light_ctl* lctl = gdk_rt::sun_ctl_for();
  if (lctl == NULL) {
    return;
  }
  lctl->color = color;
  lctl->refresh_runtime();
}

void
gdk::light::setSunIntensity(float intensity)
{
  ::scene::light_ctl* lctl = gdk_rt::sun_ctl_for();
  if (lctl == NULL) {
    return;
  }
  lctl->intensity = intensity;
  lctl->refresh_runtime();
}

void
gdk::light::pointSun(const gdk::Vec3& target)
{
  ::data::game_object* obj = gdk_rt::sun_for();
  ::scene::light_ctl* lctl = gdk_rt::sun_ctl_for();
  if (obj == NULL || lctl == NULL) {
    return;
  }

  ::geom::transform* tr = obj->transform().ref();
  if (tr == NULL) {
    return;
  }

  const ::math::vec3 dir = (gdk_rt::eng(target) - tr->world().pos()).normal();
  tr->set_world_pose(
    tr->world().pos(), quat_from_to(cGLOBAL_VEC_FORWARD, dir));
  lctl->refresh_runtime();
}

void
gdk::light::setSunDirection(const gdk::Vec3& direction)
{
  ::data::game_object* obj = gdk_rt::sun_for();
  ::scene::light_ctl* lctl = gdk_rt::sun_ctl_for();
  if (obj == NULL || lctl == NULL || gdk_rt::eng(direction).length2() < 1e-12f) {
    return;
  }
  ::geom::transform* tr = obj->transform().ref();
  if (tr == NULL) {
    return;
  }
  tr->set_world_pose(tr->world().pos(), quat_from_to(cGLOBAL_VEC_FORWARD, gdk_rt::eng(direction).normal()));
  lctl->refresh_runtime();
}

void
gdk::light::rotateSun(const gdk::Vec3& euler)
{
  ::data::game_object* obj = gdk_rt::sun_for();
  ::scene::light_ctl* lctl = gdk_rt::sun_ctl_for();
  if (obj == NULL || lctl == NULL) {
    return;
  }

  ::geom::transform* tr = obj->transform().ref();
  if (tr == NULL) {
    return;
  }
  tr->rot.set(::math::rot_xyz(gdk_rt::eng(euler)));
  lctl->refresh_runtime();
}

gdk::Vec3
gdk::light::sunAngles(void)
{
  ::data::game_object* obj = gdk_rt::sun_for();
  if (obj == NULL) {
    return ::math::vec3(0.0f);
  }
  ::geom::transform* tr = obj->transform().ref();
  return tr != NULL ? ::math::quat2_xyz(*tr->rot) : ::math::vec3(0.0f);
}

gdk::Vec3
gdk::light::sunDirection(void)
{
  ::scene::light_ctl* lctl = gdk_rt::sun_ctl_for();
  if (lctl == NULL || lctl->projector_camera() == NULL) {
    return ::math::vec3(0.0f);
  }
  lctl->sync_projector_camera();
  ::scene::camera* cam = lctl->projector_camera();
  cam->recompute_basis_vectors();
  return cam->dir();
}
