#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/geom/boxes/obb.h>
#include <engine/geom/cylinder.h>
#include <engine/geom/sphere.h>
#include <engine/geom/transform.h>
#include <engine/scene/controller.h>
#include <engine/scene/visual/meshes/meshinstance.h>

namespace {

class gdk_collision_ctl : public ::scene::controller
{
public:
  gdk_collision_ctl()
    : ::scene::controller("gdk_collision_ctl")
  {
  }

  gdk_collision_ctl(const gdk_collision_ctl& oth)
    : ::scene::controller(oth)
  {
  }

  void
  before_update(const float) override
  {
  }

  void
  after_update(const float) override
  {
  }

  void
  on_collision(const ::geom::collision_result& collres) override
  {
    if (ctx == NULL) {
      return;
    }
    gdk_rt::push_collision_event(ctx, collres);
  }

  mCLONEABLE(gdk_collision_ctl);
};

static ::data::game_object::game_obj_type
gdk_object_type(int collisionType)
{
  switch (collisionType) {
    case gdk::collision::COLLIDER_ANIMATED:
      return ::data::game_object::OBJTYPE_ANIM_STATIC;
    case gdk::collision::COLLIDER_MOVING:
      return ::data::game_object::OBJTYPE_ANIM_MOVING;
    case gdk::collision::COLLIDER_STATIC:
    default:
      return ::data::game_object::OBJTYPE_STATIC;
  }
}

static void
install_collision_controller(::data::game_object* obj)
{
  if (obj == NULL) {
    return;
  }
  if (obj->controller().ref() != NULL) {
    return;
  }
  PROPERTIES_DO_SILENT({ obj->set(new gdk_collision_ctl(), true, true); });
}

} // namespace

void
gdk::collision::setObjectColliderBox(int object, const gdk::Vec3& halfExtents)
{
  gdk_rt::ensure_runtime();
  ::math::vec3 size = gdk_rt::eng(halfExtents) * 2.0f;
  ::geom::obb* coll = new ::geom::obb(::math::basis(), size);
  gdk_rt::attach_object_collider(object, coll);
  install_collision_controller(gdk_rt::object_for(object));
}

void
gdk::collision::setObjectColliderSphere(int object, float radius)
{
  gdk_rt::ensure_runtime();
  ::geom::sphere* coll = new ::geom::sphere(::math::basis(), radius);
  gdk_rt::attach_object_collider(object, coll);
  install_collision_controller(gdk_rt::object_for(object));
}

void
gdk::collision::setObjectColliderCylinder(int object, float radius, float height)
{
  gdk_rt::ensure_runtime();
  const float halfH = height * 0.5f;
  ::geom::cylinder* coll =
    new ::geom::cylinder(::math::basis(), -halfH, halfH, radius);
  gdk_rt::attach_object_collider(object, coll);
  install_collision_controller(gdk_rt::object_for(object));
}

void
gdk::collision::setObjectColliderFromMesh(int object)
{
  gdk_rt::ensure_runtime();
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return;
  }

  ::scene::visual::mesh_instance* minst =
    mDYN_CAST(::scene::visual::mesh_instance*, obj->drawable_inst().ref());
  if (minst == NULL || minst->get_mesh() == NULL) {
    return;
  }

  ::geom::collider* baked = minst->get_mesh()->bake_get_collider();
  if (baked == NULL) {
    return;
  }

  ::geom::proxy_collider* coll = new ::geom::proxy_collider(baked);
  gdk_rt::attach_object_collider(object, coll);
  install_collision_controller(obj);
}

void
gdk::collision::deleteObjectCollider(int object)
{
  gdk_rt::remove_object_collider(object);
}

int
gdk::collision::objectHasCollider(int object)
{
  return gdk_rt::collider_for(object) != NULL ? 1 : 0;
}

void
gdk::collision::setColliderActive(int object, int active)
{
  ::geom::collider* coll = gdk_rt::collider_for(object);
  if (coll == NULL) {
    return;
  }
  coll->set_active(active != 0);
}

void
gdk::collision::setObjectCollisionType(int object, int collisionType)
{
  gdk_rt::set_object_collision_type(object, gdk_object_type(collisionType));
}

int
gdk::collision::objectCollisionType(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return 0;
  }
  switch (obj->object_type) {
    case ::data::game_object::OBJTYPE_ANIM_STATIC:
      return gdk::collision::COLLIDER_ANIMATED;
    case ::data::game_object::OBJTYPE_ANIM_MOVING:
      return gdk::collision::COLLIDER_MOVING;
    case ::data::game_object::OBJTYPE_STATIC:
    default:
      return gdk::collision::COLLIDER_STATIC;
  }
}

void
gdk::collision::registerCollisionTest(int object)
{
  ::scene::scene* scene = gdk_rt::active_scene();
  ::geom::collider* coll = gdk_rt::collider_for(object);
  if (scene == NULL || coll == NULL) {
    return;
  }
  scene->frame_collision_test_queue.push_back(coll);
}

int
gdk::collision::rayCast(const gdk::Vec3& from,
          const gdk::Vec3& to,
          int excludeObject,
          uint32 treeMask,
          gdk::collision::RaycastHit& hit)
{
  gdk_rt::ensure_runtime();
  ::scene::scene* scene = gdk_rt::active_scene();
  if (scene == NULL) {
    return 0;
  }

  const ::math::vec3 delta = gdk_rt::eng(to) - gdk_rt::eng(from);
  const float maxDist = delta.length();
  if (maxDist < cEPS_E5) {
    return 0;
  }

  ::geom::ray ray(from, delta);
  ::geom::collider* exclude = gdk_rt::collider_for(excludeObject);

  ::geom::raycast_res best;
  best.reset();
  bool anyHit = false;

  if ((treeMask & gdk::collision::COLLIDER_STATIC) != 0) {
    gdk_rt::merge_tree_raycast(
      scene->static_collider_tree, ray, exclude, best, anyHit, maxDist);
  }
  if ((treeMask & gdk::collision::COLLIDER_ANIMATED) != 0) {
    gdk_rt::merge_tree_raycast(
      scene->animated_collider_tree, ray, exclude, best, anyHit, maxDist);
  }
  if ((treeMask & gdk::collision::COLLIDER_MOVING) != 0) {
    gdk_rt::merge_tree_raycast(
      scene->dynamic_collider_tree, ray, exclude, best, anyHit, maxDist);
  }

  if (!anyHit || best.coll == NULL || best.distance > maxDist) {
    return 0;
  }

  hit.object = best.coll->ctx != NULL
                 ? gdk_rt::object_id_for(best.coll->ctx)
                 : 0;
  hit.position = gdk_rt::eng(from) + ray.d * best.distance;
  hit.normal = best.normal;
  hit.distance = best.distance;
  return hit.object > 0 ? hit.object : 1;
}

int
gdk::collision::queryObjectsSphere(const gdk::Vec3& center,
                     float radius,
                     uint32 treeMask,
                     int* objectIds,
                     int maxObjects)
{
  gdk_rt::ensure_runtime();
  return gdk_rt::collect_objects_in_sphere(
    center, radius, treeMask, objectIds, maxObjects);
}

int
gdk::collision::queryObjectsBox(const gdk::Vec3& boxMin,
                   const gdk::Vec3& boxMax,
                   uint32 treeMask,
                   int* objectIds,
                   int maxObjects)
{
  gdk_rt::ensure_runtime();
  return gdk_rt::collect_objects_in_aabb(
    ::geom::aabb(boxMin, boxMax), treeMask, objectIds, maxObjects);
}

int
gdk::collision::collisionEventCount(void)
{
  return gdk_rt::state().collision_events.size();
}

int
gdk::collision::getCollisionEvent(int index, gdk::collision::Event& event)
{
  const ::structs::list<gdk_rt::collision_event>& events =
    gdk_rt::state().collision_events;
  if (index < 0 || index >= events.size()) {
    return 0;
  }

  const gdk_rt::collision_event& src = events[index];
  event.object = src.object;
  event.hitObject = src.hit_object;
  event.position = src.position;
  event.normal = src.normal;
  event.penetration = src.penetration;
  return 1;
}

int
gdk::collision::objectHadCollision(int object)
{
  if (object <= 0 || object >= gdk_rt::MAX_GDK_OBJECTS) {
    return 0;
  }
  return gdk_rt::state().object_collision_flags[object] ? 1 : 0;
}

int
gdk::collision::objectCollisionCount(int object)
{
  int count = 0;
  const ::structs::list<gdk_rt::collision_event>& events =
    gdk_rt::state().collision_events;
  for (int i = 0; i < events.size(); ++i) {
    if (events[i].object == object || events[i].hit_object == object) {
      ++count;
    }
  }
  return count;
}
