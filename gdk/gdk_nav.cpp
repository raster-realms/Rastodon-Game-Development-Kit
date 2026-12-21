#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/data/objects/object.h>
#include <engine/geom/nav/nav_mesh.h>
#include <engine/scene/visual/debug/functions.h>

// the way that was found last
static structs::list<math::vec3> sPath;

static ::geom::nav::nav_mesh*
nav_for(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  return obj != NULL ? obj->nav_mesh().ref() : NULL;
}

void
gdk::nav::createNavMesh(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj != NULL && obj->nav_mesh().ref() == NULL) {
    obj->set(new ::geom::nav::nav_mesh(), true, true);
  }
}

void
gdk::nav::deleteNavMesh(int object)
{
  if (nav_for(object) != NULL) {
    gdk_rt::object_for(object)->unset(
      ::data::component_type::COMP_NAV_MESH, true);
  }
}

int
gdk::nav::navMeshExist(int object)
{
  return nav_for(object) != NULL ? 1 : 0;
}

void
gdk::nav::setNavMeshMaxSlope(int object, float angle)
{
  if (nav_for(object) != NULL) {
    nav_for(object)->set_max_slope(angle * cRAD2DEG); // (the engine's is degrees)
  }
}

float
gdk::nav::navMeshMaxSlope(int object)
{
  return nav_for(object) != NULL ? nav_for(object)->max_slope() * cDEG2RAD : 0.0f; // (the engine's is degrees)
}

void
gdk::nav::setNavMeshRadius(int object, float radius)
{
  if (nav_for(object) != NULL) {
    nav_for(object)->radius = radius;
  }
}

float
gdk::nav::navMeshRadius(int object)
{
  return nav_for(object) != NULL ? nav_for(object)->radius : 0.0f;
}

void
gdk::nav::rebuildNavMesh(int object)
{
  if (nav_for(object) != NULL) {
    nav_for(object)->rebuild();
  }
}

int
gdk::nav::closestNavPoint(int object,
                          const gdk::Vec3& point,
                          float distance,
                          gdk::Vec3& found)
{
  ::geom::nav::nav_mesh* nav = nav_for(object);
  ::math::vec3 at;
  if (nav == NULL || !nav->closest_point(point, distance, at)) {
    return 0;
  }
  found = at;
  return 1;
}

int
gdk::nav::findPath(int object,
                   const gdk::Vec3& from,
                   const gdk::Vec3& to,
                   float distance)
{
  sPath.clear();
  ::geom::nav::nav_mesh* nav = nav_for(object);
  if (nav == NULL || !nav->find_path(from, to, distance, sPath)) {
    return 0;
  }
  return (int)sPath.size();
}

gdk::Vec3
gdk::nav::pathPoint(int index)
{
  return index >= 0 && index < (int)sPath.size() ? sPath[index]
                                                 : ::math::vec3(0.0f);
}

void
gdk::nav::drawNavMesh(int object)
{
  if (nav_for(object) == NULL) {
    return;
  }
  structs::list<::math::vec3> lines;
  nav_for(object)->outline(lines);
  if (lines.size() > 0) {
    ::scene::visual::debug::draw_lines(lines.data(),
                                       (int)lines.size() / 2,
                                       2.0f,
                                       true,
                                       ::math::vec4(0.1f, 0.8f, 1.0f, 1.0f));
  }
}
