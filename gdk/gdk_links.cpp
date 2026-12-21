#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/data/objects/object_link.h>

static int
object_id_for_link_endpoint(::data::game_object* obj)
{
  return gdk_rt::object_id_for(obj);
}

int
gdk::link::createLink(int objectA, int objectB, const char* tag, int dir)
{
  ::data::game_object* objA = gdk_rt::object_for(objectA);
  ::data::game_object* objB = gdk_rt::object_for(objectB);
  if (objA == NULL || objB == NULL || objA->id.graph == NULL ||
      objA->id.graph != objB->id.graph) {
    return 0;
  }
  const int handle = gdk_rt::alloc_link_handle();
  if (handle <= 0) {
    return 0;
  }

  ::data::objects_graph* graph = objA->id.graph;
  ::data::object_link* link =
    new ::data::object_link(objA->id, objB->id, true);
  PROPERTIES_DO_SILENT({
    link->link_tag = tag != NULL ? tag : "";
    link->dir = dir;
    graph->add_object_link(link);
    link->on_post_elem_added();
    link->set_alive(true);
  });

  gdk_rt::state().link_slots[handle].used = true;
  gdk_rt::state().link_pool.take(handle);
  gdk_rt::state().link_slots[handle].link = link;
  return handle;
}

void
gdk::link::deleteLink(int linkHandle)
{
  ::data::object_link* link = gdk_rt::link_for_handle(linkHandle);
  if (link == NULL || link->id.graph == NULL) {
    return;
  }

  ::data::objects_graph* graph = link->id.graph;
  PROPERTIES_DO_SILENT({
    graph->remove_object_link(link);
  });
  mSAFE_DELETE(link);
  gdk_rt::clear_link_slot(linkHandle);
}

int
gdk::link::linkObjectA(int linkHandle)
{
  ::data::object_link* link = gdk_rt::link_for_handle(linkHandle);
  if (link == NULL || link->m_obj_A == NULL) {
    return 0;
  }
  return object_id_for_link_endpoint(link->m_obj_A);
}

int
gdk::link::linkObjectB(int linkHandle)
{
  ::data::object_link* link = gdk_rt::link_for_handle(linkHandle);
  if (link == NULL || link->m_obj_B == NULL) {
    return 0;
  }
  return object_id_for_link_endpoint(link->m_obj_B);
}

void
gdk::link::setLinkTag(int linkHandle, const char* tag)
{
  ::data::object_link* link = gdk_rt::link_for_handle(linkHandle);
  if (link == NULL) {
    return;
  }
  const char* value = (tag != NULL) ? tag : "";
  link->link_tag = value;
}

const char*
gdk::link::linkTag(int linkHandle)
{
  ::data::object_link* link = gdk_rt::link_for_handle(linkHandle);
  if (link == NULL) {
    return "";
  }
  return link->link_tag.cstr();
}

void
gdk::link::setLinkDir(int linkHandle, int dir)
{
  ::data::object_link* link = gdk_rt::link_for_handle(linkHandle);
  if (link == NULL) {
    return;
  }
  link->dir = dir;
}

int
gdk::link::linkDir(int linkHandle)
{
  ::data::object_link* link = gdk_rt::link_for_handle(linkHandle);
  if (link == NULL) {
    return 0;
  }
  return link->dir;
}
