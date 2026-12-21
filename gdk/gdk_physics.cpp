#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/geom/boxes/obb.h>
#include <engine/geom/sphere.h>
#include <engine/geom/transform.h>
#include <engine/physics/constraints/distanceconstraint.h>
#include <engine/physics/constraints/pointtopointconstraint.h>
#include <engine/physics/constraints/springconstraint.h>
#include <engine/physics/material/contactmaterial.h>
#include <engine/physics/material/material.h>
#include <engine/physics/objects/body.h>
#include <engine/physics/shapes/box.h>
#include <engine/physics/shapes/sphere.h>
#include <engine/physics/world/world.h>
#include <engine/scene/scene.h>
#include <engine/scene/visual/meshes/mesh.h>
#include <engine/scene/visual/meshes/meshinstance.h>
#include <engine/settings.h>

static const int MAX_GDK_PHYS_MATERIALS = 64;
static gdk_rt::handle_table<::physics::material, MAX_GDK_PHYS_MATERIALS> g_phys_materials;

static ::physics::body::body_type
gdk_body_type(int bodyType)
{
  switch (bodyType) {
    case gdk::physics::PHYS_BODY_DYNAMIC:
      return ::physics::body::DYNAMIC;
    case gdk::physics::PHYS_BODY_STATIC:
      return ::physics::body::STATIC;
    case gdk::physics::PHYS_BODY_KINEMATIC:
      return ::physics::body::KINEMATIC;
    case gdk::physics::PHYS_BODY_GHOST:
    default:
      return ::physics::body::GHOST;
  }
}

static ::math::vec3
object_world_pos(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return ::math::vec3(0.0f);
  }
  ::geom::transform* tr = obj->transform().ref();
  return tr != NULL ? tr->refresh_world().pos() : ::math::vec3(0.0f);
}

static ::math::quat
object_world_rot(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return ::math::quat();
  }
  ::geom::transform* tr = obj->transform().ref();
  return tr != NULL ? tr->refresh_world().rot() : ::math::quat();
}

static ::physics::shape*
shape_from_collider(::geom::collider* coll)
{
  if (coll == NULL) {
    return NULL;
  }

  ::geom::obb* box = mDYN_CAST(::geom::obb*, coll);
  if (box != NULL) {
    return new ::physics::box(box->half_length());
  }

  ::geom::sphere* sphere = mDYN_CAST(::geom::sphere*, coll);
  if (sphere != NULL) {
    const float r = sphere->radius;
    return new ::physics::sphere(r);
  }

  return new ::physics::box(::math::vec3(0.5f, 0.5f, 0.5f));
}

static ::physics::body*
body_for(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return NULL;
  }
  return obj->phys_body().ref();
}

static const int MAX_GDK_JOINTS = 256;
static gdk_rt::handle_table<::physics::rigid_constraint, MAX_GDK_JOINTS> g_joints;

static ::physics::material*
phys_material_for(int material)
{
  if (material <= 0 || material >= MAX_GDK_PHYS_MATERIALS) {
    return NULL;
  }
  return g_phys_materials[material];
}

static ::physics::world*
active_world();

namespace gdk_rt {

void
shutdown_physics()
{
  for (int i = 0; i < g_phys_materials.count(); ++i) {
    ::physics::material* mat = g_phys_materials[g_phys_materials.at(i)];
    mSAFE_DELETE(mat);
  }
  g_phys_materials.reset();
  g_joints.reset();
}

} // namespace gdk_rt

void
gdk::physics::createPhysicsBody(int object, int bodyType, float mass)
{
  gdk_rt::ensure_runtime();
  ::data::game_object* obj = gdk_rt::object_for(object);
  ::scene::scene* scene = gdk_rt::active_scene();
  if (obj == NULL || scene == NULL || scene->physics_world() == NULL) {
    return;
  }

  gdk::physics::deletePhysicsBody(object);

  const ::math::vec3 pos = object_world_pos(object);
  const ::math::quat rot = object_world_rot(object);
  ::physics::body* body = new ::physics::body(
    gdk_body_type(bodyType), pos, rot, mass, NULL);

  ::physics::shape* shape = shape_from_collider(obj->collider().ref());
  if (shape != NULL) {
    body->addShape(shape);
  }

  PROPERTIES_DO_SILENT({
    obj->set(body, true, true);
    scene->physics_world()->addBody(body);
  });

  ::geom::collider* coll = obj->collider().ref();
  if (coll != NULL) {
    coll->set_physEnt(body);
  }
}

void
gdk::physics::deletePhysicsBody(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  ::scene::scene* scene = gdk_rt::active_scene();
  if (obj == NULL) {
    return;
  }

  ::physics::body* body = obj->phys_body().ref();
  ::geom::collider* coll = obj->collider().ref();
  if (coll != NULL) {
    coll->set_physEnt(NULL);
  }

  if (body != NULL) {
    if (scene != NULL && scene->physics_world() != NULL) {
      scene->physics_world()->removeBody(body);
    }
  }

  PROPERTIES_DO_SILENT({ obj->unset(::data::component_type::COMP_PHYS_BODY, true); });
}

int
gdk::physics::objectHasPhysicsBody(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  return obj != NULL && obj->phys_body().ref() != NULL ? 1 : 0;
}

void
gdk::physics::setPhysicsFilter(int object, int group, int mask)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return;
  }
  ::physics::body* body = obj->phys_body().ref();
  if (body == NULL) {
    return;
  }
  body->collisionFilterGroup = group;
  body->collisionFilterMask = mask;
  for (_size i = 0; i < body->shapes.size(); ++i) {
    ::physics::shape* shape = body->shapes[i];
    if (shape != NULL) {
      shape->collisionFilterGroup = group;
      shape->collisionFilterMask = mask;
    }
  }
}

void
gdk::physics::setObjectVelocity(int object, const gdk::Vec3& velocity)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return;
  }
  ::physics::body* body = obj->phys_body().ref();
  if (body == NULL) {
    return;
  }
  body->velocity = velocity;
}

gdk::Vec3
gdk::physics::objectVelocity(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return ::math::vec3(0.0f);
  }
  ::physics::body* body = obj->phys_body().ref();
  return body != NULL ? body->velocity : ::math::vec3(0.0f);
}

void
gdk::physics::setObjectAngularVelocity(int object, const gdk::Vec3& velocity)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return;
  }
  ::physics::body* body = obj->phys_body().ref();
  if (body == NULL) {
    return;
  }
  body->angularVelocity = velocity;
}

gdk::Vec3
gdk::physics::objectAngularVelocity(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return ::math::vec3(0.0f);
  }
  ::physics::body* body = obj->phys_body().ref();
  return body != NULL ? body->angularVelocity : ::math::vec3(0.0f);
}

void
gdk::physics::applyForce(int object, const gdk::Vec3& force)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return;
  }
  ::physics::body* body = obj->phys_body().ref();
  if (body == NULL) {
    return;
  }
  body->force += force;
  body->wakeUp();
}

void
gdk::physics::applyForceAtPoint(int object,
                                const gdk::Vec3& force,
                                const gdk::Vec3& worldPoint)
{
  ::physics::body* body = body_for(object);
  if (body == NULL) {
    return;
  }
  body->force += force;
  body->torque += (gdk_rt::eng(worldPoint) - body->position).cross(force);
  body->wakeUp();
}

void
gdk::physics::setObjectShapeOffset(int object, const gdk::Vec3& localOffset)
{
  ::physics::body* body = body_for(object);
  if (body == NULL || body->shapeOffsets.size() == 0) {
    return;
  }
  body->shapeOffsets[0] = localOffset;
  body->updateMassProperties();
  body->updateBoundingRadius();
  body->aabbNeedsUpdate = true;
  body->wakeUp();
}

void
gdk::physics::setGravity(const gdk::Vec3& gravity)
{
  ::scene::scene* scene = gdk_rt::active_scene();
  if (scene == NULL || scene->physics_world() == NULL) {
    return;
  }
  scene->physics_world()->gravity = gravity;
}

gdk::Vec3
gdk::physics::gravity(void)
{
  ::scene::scene* scene = gdk_rt::active_scene();
  if (scene == NULL || scene->physics_world() == NULL) {
    return ::math::vec3(0.0f);
  }
  return scene->physics_world()->gravity;
}

void
gdk::physics::syncObjectToPhysics(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return;
  }
  ::physics::body* body = obj->phys_body().ref();
  if (body == NULL) {
    return;
  }
  body->position = object_world_pos(object);
  body->quaternion = object_world_rot(object);
}

void
gdk::physics::syncPhysicsToObject(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return;
  }
  ::physics::body* body = obj->phys_body().ref();
  ::geom::transform* tr = obj->transform().ref();
  if (body == NULL || tr == NULL) {
    return;
  }
  tr->set_world_pose(body->position, body->quaternion);
  ::geom::collider* coll = obj->collider().ref();
  if (coll != NULL) {
    coll->update_collider(true);
  }
  gdk_rt::sync_object_drawable(object);
}

void
gdk::physics::setObjectDamping(int object, float linear, float angular)
{
  ::physics::body* body = body_for(object);
  if (body == NULL) {
    return;
  }
  body->linearDamping = linear;
  body->angularDamping = angular;
}

void
gdk::physics::setObjectFixedRotation(int object, int on)
{
  ::physics::body* body = body_for(object);
  if (body == NULL) {
    return;
  }
  body->fixedRotation = on != 0;
  body->updateMassProperties();
  if (on != 0) {
    body->angularVelocity = ::math::vec3(0.0f);
  }
  body->wakeUp();
}

void
gdk::physics::setObjectAngularFactor(int object, const gdk::Vec3& factor)
{
  ::physics::body* body = body_for(object);
  if (body == NULL) {
    return;
  }
  body->angularFactor = factor;
  body->wakeUp();
}

void
gdk::physics::setObjectAllowSleep(int object, int allow)
{
  ::physics::body* body = body_for(object);
  if (body == NULL) {
    return;
  }
  body->allowSleep = allow != 0;
}

void
gdk::physics::setObjectCollisionResponse(int object, int on)
{
  ::physics::body* body = body_for(object);
  if (body == NULL) {
    return;
  }
  body->collisionResponse = on != 0;
}

void
gdk::physics::setObjectMass(int object, float mass)
{
  ::physics::body* body = body_for(object);
  if (body == NULL) {
    return;
  }
  body->mass = mass;
  body->updateMassProperties();
  body->wakeUp();
}

float
gdk::physics::objectMass(int object)
{
  ::physics::body* body = body_for(object);
  return body != NULL ? body->mass : 0.0f;
}

void
gdk::physics::wakeObject(int object)
{
  ::physics::body* body = body_for(object);
  if (body != NULL) {
    body->wakeUp();
  }
}

void
gdk::physics::sleepObject(int object)
{
  ::physics::body* body = body_for(object);
  if (body != NULL) {
    body->sleep();
    body->updateSolveMassProperties();
  }
}

int
gdk::physics::physicsStats(gdk::physics::Stats* out)
{
  if (out == NULL) {
    return 0;
  }

  ::platf::memset(out, 0, sizeof(*out));

  ::physics::world* world = active_world();
  if (world == NULL) {
    return 0;
  }

  const ::physics::world_step_stats& stats = world->stepStats;
  out->bodiesTotal = (int)stats.bodiesTotal;
  out->bodiesDynamic = (int)stats.bodiesDynamic;
  out->bodiesAsleep = (int)stats.bodiesAsleep;
  out->jointsTotal = (int)stats.jointsTotal;
  out->jointsAsleep = (int)stats.jointsAsleep;
  out->bodyPairsTested = (int)stats.bodyPairsTested;
  out->bodyPairsFiltered = (int)stats.bodyPairsFiltered;
  out->bodyPairsWithContacts = (int)stats.bodyPairsWithContacts;
  out->contactEquations = (int)stats.contactEquations;
  out->frictionEquations = (int)stats.frictionEquations;
  out->frictionTorsional = (int)stats.frictionTorsional;
  out->jointEquations = (int)stats.jointEquations;
  out->solverEquations = (int)stats.solverEquations;
  out->solverIterations = (int)stats.solverIterations;
  out->solverIterationLimit = (int)stats.solverIterationLimit;
  out->solverIslands = (int)stats.solverIslands;
  return 1;
}

float
gdk::physics::jointRestLength(int objectA,
                  int objectB,
                  const gdk::Vec3& pivotA,
                  const gdk::Vec3& pivotB)
{
  ::physics::body* a = body_for(objectA);
  ::physics::body* b = body_for(objectB);
  if (a == NULL || b == NULL) {
    return 0.0f;
  }
  const ::math::vec3 wa = a->pointToWorldFrame(pivotA);
  const ::math::vec3 wb = b->pointToWorldFrame(pivotB);
  return (wb - wa).length();
}

int
gdk::physics::createPhysicsMaterial(const char* name)
{
  gdk_rt::ensure_runtime();
  const int handle = g_phys_materials.free_handle();
  if (handle == 0) {
    return 0;
  }
  const char* matName = (name != NULL) ? name : "";
  g_phys_materials.set(handle, new ::physics::material(matName, -1.0f, -1.0f));
  return handle;
}

void
gdk::physics::deletePhysicsMaterial(int material)
{
  ::physics::material* mat = phys_material_for(material);
  if (mat == NULL) {
    return;
  }
  g_phys_materials.set(material, NULL);
  mSAFE_DELETE(mat);
}

void
gdk::physics::setObjectPhysicsMaterial(int object, int material)
{
  ::physics::body* body = body_for(object);
  ::physics::material* mat = phys_material_for(material);
  if (body == NULL || mat == NULL) {
    return;
  }
  body->material = mat;
}

void
gdk::physics::addContactMaterial(int materialA,
                     int materialB,
                     float friction,
                     float restitution)
{
  ::scene::scene* scene = gdk_rt::active_scene();
  ::physics::material* a = phys_material_for(materialA);
  ::physics::material* b = phys_material_for(materialB);
  if (scene == NULL || scene->physics_world() == NULL || a == NULL ||
      b == NULL) {
    return;
  }
  ::physics::contact_material cm(a, b, friction, restitution);
  cm.contactEquationStiffness = 1e6f;
  cm.contactEquationRelaxation = 4.0f;
  cm.frictionEquationStiffness = 1e6f;
  cm.frictionEquationRelaxation = 4.0f;
  scene->physics_world()->addContactMaterial(cm);
}

static ::physics::world*
active_world()
{
  ::scene::scene* scene = gdk_rt::active_scene();
  return scene != NULL ? scene->physics_world() : NULL;
}

static int
alloc_joint(::physics::world* world, ::physics::rigid_constraint* joint)
{
  if (joint == NULL) {
    return 0;
  }
  const int handle = g_joints.free_handle();
  if (handle != 0) {
    g_joints.set(handle, joint);
    return handle;
  }
  if (world != NULL) {
    world->removeConstraint(joint);
  }
  delete joint;
  return 0;
}

int
gdk::physics::createDistanceJoint(int objectA,
                      int objectB,
                      const gdk::Vec3& pivotA,
                      const gdk::Vec3& pivotB,
                      float distance,
                      float stiffness)
{
  gdk_rt::ensure_runtime();
  ::physics::world* world = active_world();
  ::physics::body* a = body_for(objectA);
  ::physics::body* b = body_for(objectB);
  if (world == NULL || a == NULL || b == NULL) {
    return 0;
  }
  ::physics::distance_constraint* joint =
    new ::physics::distance_constraint(a, b, distance, stiffness, 4.0f);
  joint->pivotA = pivotA;
  joint->pivotB = pivotB;
  joint->collideConnected = false;
  world->addConstraint(joint);
  return alloc_joint(world, joint);
}

int
gdk::physics::createSpringJoint(int objectA,
                    int objectB,
                    const gdk::Vec3& pivotA,
                    const gdk::Vec3& pivotB,
                    float restLength,
                    float stiffness,
                    float damping)
{
  gdk_rt::ensure_runtime();
  ::physics::world* world = active_world();
  ::physics::body* a = body_for(objectA);
  ::physics::body* b = body_for(objectB);
  if (world == NULL || a == NULL || b == NULL) {
    return 0;
  }
  ::physics::spring_constraint* joint =
    new ::physics::spring_constraint(a, b, restLength, stiffness, damping, 4.0f);
  joint->pivotA = pivotA;
  joint->pivotB = pivotB;
  joint->collideConnected = false;
  world->addConstraint(joint);
  return alloc_joint(world, joint);
}

int
gdk::physics::createPointToPointJoint(int objectA,
                          int objectB,
                          const gdk::Vec3& pivotA,
                          const gdk::Vec3& pivotB,
                          float stiffness)
{
  gdk_rt::ensure_runtime();
  ::physics::world* world = active_world();
  ::physics::body* a = body_for(objectA);
  ::physics::body* b = body_for(objectB);
  if (world == NULL || a == NULL || b == NULL) {
    return 0;
  }
  ::physics::point_to_point_constraint* joint =
    new ::physics::point_to_point_constraint(a, b, stiffness, 4.0f);
  joint->pivotA = pivotA;
  joint->pivotB = pivotB;
  joint->collideConnected = false;
  world->addConstraint(joint);
  return alloc_joint(world, joint);
}

void
gdk::physics::deleteJoint(int joint)
{
  if (joint <= 0 || joint >= MAX_GDK_JOINTS) {
    return;
  }
  ::physics::rigid_constraint* c = g_joints[joint];
  g_joints.set(joint, NULL);
  if (c == NULL) {
    return;
  }

  ::scene::scene* scene = gdk_rt::active_scene();
  if (scene == NULL || scene->state == ::scene::scene::STATE_DEACTIVATED) {
    return;
  }

  ::physics::world* world = scene->physics_world();
  if (world == NULL) {
    return;
  }

  auto idx = world->constraints.find(c);
  if (idx == world->constraints.end()) {
    return;
  }

  world->removeConstraint(c);
  delete c;
}
