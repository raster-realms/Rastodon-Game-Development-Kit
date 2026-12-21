#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/data/objects/object.h>
#include <engine/geom/spline/path_follower.h>

// (gdk::path::PATH_FOLLOW_* are the numbers of path_follower::follow_mode)

static ::geom::spline::path_follower*
follower_for(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  return obj != NULL ? obj->path_follower().ref() : NULL;
}

void
gdk::path::createPathFollower(int object, int pathObject)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return;
  }
  gdk::path::deletePathFollower(object);
  obj->set(new ::geom::spline::path_follower(), true, true);
  gdk::path::setPathFollowerPath(object, pathObject);
  gdk::object::setObjectDynamic(object);
}

void
gdk::path::deletePathFollower(int object)
{
  if (follower_for(object) != NULL) {
    gdk_rt::object_for(object)->unset(
      ::data::component_type::COMP_PATH_FOLLOWER, true);
  }
}

int
gdk::path::pathFollowerExist(int object)
{
  return follower_for(object) != NULL ? 1 : 0;
}

void
gdk::path::setPathFollowerPath(int object, int pathObject)
{
  ::geom::spline::path_follower* follower = follower_for(object);
  if (follower != NULL) {
    follower->set_path_object(gdk_rt::object_for(pathObject));
  }
}

int
gdk::path::pathFollowerPath(int object)
{
  ::geom::spline::path_follower* follower = follower_for(object);
  ::data::game_object* path = follower != NULL ? follower->path_object() : NULL;
  return path != NULL ? gdk_rt::object_id_for(path) : 0;
}

void
gdk::path::setPathFollowerActive(int object, int active)
{
  ::geom::spline::path_follower* follower = follower_for(object);
  if (follower != NULL) {
    follower->set_active(active != 0);
  }
}

int
gdk::path::pathFollowerActive(int object)
{
  ::geom::spline::path_follower* follower = follower_for(object);
  return follower != NULL ? (follower->is_active() ? 1 : 0) : 0;
}

void
gdk::path::setPathFollowerSpeed(int object, float speed)
{
  ::geom::spline::path_follower* follower = follower_for(object);
  if (follower != NULL) {
    follower->set_speed(speed);
  }
}

float
gdk::path::pathFollowerSpeed(int object)
{
  ::geom::spline::path_follower* follower = follower_for(object);
  return follower != NULL ? follower->speed : 0.0f;
}

void
gdk::path::setPathFollowerAccel(int object, float accel)
{
  ::geom::spline::path_follower* follower = follower_for(object);
  if (follower != NULL) {
    follower->accel = accel;
  }
}

float
gdk::path::pathFollowerAccel(int object)
{
  ::geom::spline::path_follower* follower = follower_for(object);
  return follower != NULL ? follower->accel : 0.0f;
}

void
gdk::path::setPathFollowerDecel(int object, float decel)
{
  ::geom::spline::path_follower* follower = follower_for(object);
  if (follower != NULL) {
    follower->decel = decel;
  }
}

float
gdk::path::pathFollowerDecel(int object)
{
  ::geom::spline::path_follower* follower = follower_for(object);
  return follower != NULL ? follower->decel : 0.0f;
}

void
gdk::path::setPathFollowerMode(int object, int mode)
{
  ::geom::spline::path_follower* follower = follower_for(object);
  if (follower != NULL) {
    follower->mode = (::geom::spline::path_follower::follow_mode)mode;
  }
}

int
gdk::path::pathFollowerMode(int object)
{
  ::geom::spline::path_follower* follower = follower_for(object);
  return follower != NULL ? (int)follower->mode : gdk::path::PATH_FOLLOW_ONCE;
}

void
gdk::path::setPathFollowerDirection(int object, float direction)
{
  ::geom::spline::path_follower* follower = follower_for(object);
  if (follower != NULL) {
    follower->set_direction(direction);
  }
}

float
gdk::path::pathFollowerDirection(int object)
{
  ::geom::spline::path_follower* follower = follower_for(object);
  return follower != NULL ? follower->direction : 1.0f;
}

void
gdk::path::setPathFollowerDistance(int object, float distance)
{
  ::geom::spline::path_follower* follower = follower_for(object);
  if (follower != NULL) {
    follower->distance = distance;
  }
}

float
gdk::path::pathFollowerDistance(int object)
{
  ::geom::spline::path_follower* follower = follower_for(object);
  return follower != NULL ? follower->distance : 0.0f;
}
