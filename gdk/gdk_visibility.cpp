#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/data/objects/og/og_definition.h>
#include <engine/data/objects/og/og_instance.h>
#include <engine/geom/boxes/aabb.h>
#include <engine/geom/transform.h>

int
gdk::visibility::createVisibilityRoom(const char* name,
                                      const gdk::Vec3& boxMin,
                                      const gdk::Vec3& boxMax)
{
  const ::structs::string roomName =
    name != NULL ? ::structs::string(name) : ::structs::string("__room");
  const _size areaId =
    gdk_rt::rooms().create_area(roomName, ::geom::aabb(boxMin, boxMax));
  return areaId != cNPOS ? (int)areaId : 0;
}

void
gdk::visibility::deleteVisibilityRoom(int areaId)
{
  if (areaId <= 0) {
    return;
  }
  gdk_rt::rooms().remove_area((_size)areaId);
}

void
gdk::visibility::setVisibilityRoomBounds(int areaId,
                                         const gdk::Vec3& boxMin,
                                         const gdk::Vec3& boxMax)
{
  if (areaId <= 0) {
    return;
  }
  gdk_rt::rooms().set_area_bounds((_size)areaId,
                                               ::geom::aabb(boxMin, boxMax));
}

void
gdk::visibility::setVisibilityRoomName(int areaId, const char* name)
{
  if (areaId <= 0) {
    return;
  }
  const ::structs::string roomName =
    name != NULL ? ::structs::string(name) : ::structs::string("visib");
  gdk_rt::rooms().set_area_name((_size)areaId, roomName);
}

void
gdk::visibility::linkVisibilityRooms(int areaA, int areaB)
{
  if (areaA <= 0 || areaB <= 0) {
    return;
  }
  gdk_rt::rooms().link_areas((_size)areaA, (_size)areaB);
}

void
gdk::visibility::unlinkVisibilityRooms(int areaA, int areaB)
{
  if (areaA <= 0 || areaB <= 0) {
    return;
  }
  gdk_rt::rooms().unlink_areas((_size)areaA, (_size)areaB);
}

int
gdk::visibility::findVisibilityRoomAt(const gdk::Vec3& point)
{
  const _size areaId =
    gdk_rt::rooms().find_area_at_point(point);
  return areaId != cNPOS ? (int)areaId : 0;
}

int
gdk::visibility::visibilityRoomCount(void)
{
  return gdk_rt::rooms().area_count();
}

void
gdk::visibility::updateVisibility(void)
{
  gdk_rt::update_visibility();
}

int
gdk::visibility::isVisibilityRoomActive(int areaId)
{
  if (areaId <= 0 || gdk_rt::state().scene == NULL ||
      gdk_rt::state().scene->active_camera == NULL) {
    return 0;
  }
  return gdk_rt::rooms().is_area_in_active_set(
           (_size)areaId, gdk_rt::state().scene->active_camera->pos())
           ? 1
           : 0;
}

namespace gdk_rt {

void
merge_og_instance_visibility_graph(::data::og_instance* inst)
{
  if (inst == NULL || inst->definition == NULL || inst->ctx == NULL) {
    return;
  }

  const ::data::json::object* graphJson = inst->definition->visibility_graph_json();
  if (graphJson == NULL || graphJson->size() == 0) {
    return;
  }

  ::math::basis hostWorld;
  hostWorld.identity();
  ::geom::transform* hostTr = inst->ctx->transform().ref();
  if (hostTr != NULL) {
    hostTr->m_is_updated = true;
    hostTr->recompute_transform(false);
    hostWorld = hostTr->world();
  }

  rooms().merge_from_json(*graphJson, &hostWorld);
}

} // namespace gdk_rt
