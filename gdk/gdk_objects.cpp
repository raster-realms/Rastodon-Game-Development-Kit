#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/data/objects/object_link.h>
#include <engine/data/objects/objects_graph.h>
#include <engine/data/objects/og/og_instance.h>
#include <engine/geom/transform.h>
#include <engine/data/json/jsmnpp.h>
#include <engine/data/objects/properties_map.h>
#include <engine/data/property.h>
#include <engine/scene/scene.h>
#include <engine/scene/visual/core/drawable_instance.h>
#include <string.h>

namespace {

static ::data::game_object*
object_ptr(int object)
{
  if (object <= 0) {
    return NULL;
  }
  return gdk_rt::object_for(object);
}

static ::data::game_object*
resolve_start_object(int object)
{
  if (object > 0) {
    return object_ptr(object);
  }
  return gdk_rt::scene_root_object();
}

static ::data::game_object*
child_by_name(::data::game_object* parent, const char* name)
{
  if (parent == NULL || name == NULL || name[0] == '\0') {
    return NULL;
  }
  ::data::game_object** slot = parent->child_map()[::structs::string(name)];
  return slot != NULL ? *slot : NULL;
}

static ::data::game_object*
resolve_relative_path(::data::game_object* start, const char* path)
{
  if (start == NULL || path == NULL || path[0] == '\0') {
    return start;
  }

  ::data::game_object* cur = start;
  const char* segmentStart = path;
  for (const char* p = path; ; ++p) {
    if (*p == '/' || *p == '\\' || *p == '\0') {
      if (p > segmentStart) {
        char segment[256];
        const int len = (int)(p - segmentStart);
        if (len >= (int)sizeof(segment)) {
          return NULL;
        }
        memcpy(segment, segmentStart, (size_t)len);
        segment[len] = '\0';
        cur = child_by_name(cur, segment);
        if (cur == NULL) {
          return NULL;
        }
      }
      if (*p == '\0') {
        break;
      }
      segmentStart = p + 1;
    }
  }
  return cur;
}

static void
collect_objects_by_name(::data::game_object* obj,
                        const char* name,
                        int* objectIds,
                        int& count,
                        int maxObjects)
{
  if (obj == NULL || name == NULL || objectIds == NULL || count >= maxObjects) {
    return;
  }

  if (obj->name().getLength() > 0 && strcmp(obj->name().cstr(), name) == 0) {
    const int objectId = gdk_rt::ensure_scene_object_id(obj);
    if (objectId > 0) {
      objectIds[count++] = objectId;
      if (count >= maxObjects) {
        return;
      }
    }
  }

  const ::structs::list<::data::game_object*>& children = obj->child_objects();
  for (int i = 0; i < children.size(); ++i) {
    collect_objects_by_name(children[i], name, objectIds, count, maxObjects);
    if (count >= maxObjects) {
      return;
    }
  }
}

static void
collect_links_on_graph(::data::objects_graph* graph,
                       const char* tag,
                       int* linkHandles,
                       int& count,
                       int maxLinks)
{
  if (graph == NULL || tag == NULL || linkHandles == NULL ||
      count >= maxLinks) {
    return;
  }

  const ::structs::list<::data::object_link*>& links = graph->links();
  for (int i = 0; i < links.size(); ++i) {
    ::data::object_link* link = links[i];
    if (link == NULL || !link->is_alive()) {
      continue;
    }
    if (strcmp(link->link_tag.cstr(), tag) != 0) {
      continue;
    }
    const int handle = gdk_rt::ensure_link_handle(link);
    if (handle > 0) {
      linkHandles[count++] = handle;
    }
    if (count >= maxLinks) {
      return;
    }
  }
}

static void
collect_links_in_spawned_graphs(::data::game_object* obj,
                                const char* tag,
                                int* linkHandles,
                                int& count,
                                int maxLinks,
                                int depth)
{
  if (obj == NULL || count >= maxLinks || depth > 256) {
    return;
  }
  if (obj->og_instance().ref() != NULL) {
    collect_links_on_graph(obj->og_instance().ref(), tag, linkHandles, count, maxLinks);
  }
  const ::structs::list<::data::game_object*>& children = obj->child_objects();
  for (int i = 0; i < children.size(); ++i) {
    collect_links_in_spawned_graphs(children[i], tag, linkHandles, count, maxLinks, depth + 1);
  }
}

static void
collect_links_by_tag(const char* tag, int* linkHandles, int& count, int maxLinks)
{
  ::scene::scene* scene = gdk_rt::active_scene();
  if (scene == NULL) {
    scene = ::scene::scene::active_scene;
  }
  if (scene == NULL) {
    return;
  }

  collect_links_on_graph(scene, tag, linkHandles, count, maxLinks);
  // and those of the object graphs spawned from files, which keep their own
  collect_links_in_spawned_graphs(gdk_rt::scene_root_object(), tag, linkHandles, count, maxLinks, 0);
}

} // namespace

int
gdk::object::sceneRoot(void)
{
  ::data::game_object* root = gdk_rt::scene_root_object();
  if (root == NULL) {
    return 0;
  }
  return gdk_rt::ensure_scene_object_id(root);
}

int
gdk::object::objectChildCount(int object)
{
  ::data::game_object* obj = resolve_start_object(object);
  if (obj == NULL) {
    return 0;
  }
  return obj->child_objects().size();
}

int
gdk::object::objectChild(int object, int index)
{
  ::data::game_object* obj = resolve_start_object(object);
  if (obj == NULL || index < 0 || index >= obj->child_objects().size()) {
    return 0;
  }
  ::data::game_object* child = obj->child_objects()[index];
  if (child == NULL) {
    return 0;
  }
  return gdk_rt::ensure_scene_object_id(child);
}

int
gdk::object::objectParent(int object)
{
  ::data::game_object* obj = object_ptr(object);
  if (obj == NULL) {
    return 0;
  }
  ::data::game_object* parent = obj->parent();
  if (parent == NULL) {
    return 0;
  }
  ::data::game_object* root = gdk_rt::scene_root_object();
  if (parent == root) {
    return gdk::object::sceneRoot();
  }
  return gdk_rt::ensure_scene_object_id(parent);
}

int
gdk::object::findObjectByPath(const char* path)
{
  return gdk::object::findObjectByPathFrom(gdk::object::sceneRoot(), path);
}

int
gdk::object::findObjectByPathFrom(int object, const char* path)
{
  ::data::game_object* start = resolve_start_object(object);
  if (start == NULL || path == NULL || path[0] == '\0') {
    return 0;
  }
  ::data::game_object* found = resolve_relative_path(start, path);
  if (found == NULL) {
    return 0;
  }
  return gdk_rt::ensure_scene_object_id(found);
}

int
gdk::object::queryObjectsByName(const char* name, int* objectIds, int maxObjects)
{
  if (name == NULL || objectIds == NULL || maxObjects <= 0) {
    return 0;
  }

  ::data::game_object* root = gdk_rt::scene_root_object();
  if (root == NULL) {
    return 0;
  }

  int count = 0;
  collect_objects_by_name(root, name, objectIds, count, maxObjects);
  return count;
}

static ::data::json::value*
prop_of(int object, const char* key)
{
  ::data::game_object* obj = object_ptr(object);
  if (obj == NULL || key == NULL || obj->properties_map().ref() == NULL) {
    return NULL;
  }
  return obj->properties_map()->values[key];
}

static void
set_prop(int object, const char* key, const ::data::json::value& value)
{
  ::data::game_object* obj = object_ptr(object);
  if (obj == NULL || key == NULL || key[0] == '\0') {
    return;
  }
  if (obj->properties_map().ref() == NULL) {
    PROPERTIES_DO_SILENT({ obj->set(new ::data::properties_map(), true, true); });
  }
  obj->properties_map()->values.set(key, value);
}

int
gdk::object::objectHasProp(int object, const char* key)
{
  return prop_of(object, key) != NULL ? 1 : 0;
}

float
gdk::object::objectProp(int object, const char* key, float def)
{
  ::data::json::value* value = prop_of(object, key);
  if (value == NULL) {
    return def;
  }
  if (value->type() == ::data::json::value::TYPE_BOOLEAN) {
    return value->unwrap<bool>() ? 1.0f : 0.0f;
  }
  return value->type() == ::data::json::value::TYPE_NUMBER
           ? (float)value->unwrap<double>()
           : def;
}

const char*
gdk::object::objectPropText(int object, const char* key, const char* def)
{
  ::data::json::value* value = prop_of(object, key);
  return value != NULL && value->type() == ::data::json::value::TYPE_STRING
           ? value->unwrap<::structs::string>().cstr()
           : def;
}

gdk::Vec3
gdk::object::objectPropVec(int object, const char* key, const gdk::Vec3& def)
{
  ::data::json::value* value = prop_of(object, key);
  ::math::vec3 res;
  return value != NULL && value->type() == ::data::json::value::TYPE_ARRAY &&
             ::data::json::parse<::math::vec3>(value, &res)
           ? res
           : def;
}

void
gdk::object::setObjectProp(int object, const char* key, float value)
{
  set_prop(object, key, ::data::json::value((double)value));
}

void
gdk::object::setObjectPropText(int object, const char* key, const char* value)
{
  set_prop(object, key, ::data::json::value(value != NULL ? value : ""));
}

void
gdk::object::setObjectPropVec(int object, const char* key, const gdk::Vec3& value)
{
  ::data::json::value json;
  ::math::vec3 vec = value;
  ::data::json::to_json(vec, &json);
  set_prop(object, key, json);
}

void
gdk::object::deleteObjectProp(int object, const char* key)
{
  if (prop_of(object, key) != NULL) {
    object_ptr(object)->properties_map()->values.remove(key);
  }
}

static void
collect_objects_by_prop(::data::game_object* obj,
                        const char* key,
                        const char* text,
                        int* objectIds,
                        int& count,
                        int maxObjects)
{
  if (obj == NULL || count >= maxObjects) {
    return;
  }
  if (obj->properties_map().ref() != NULL) {
    ::data::json::value* value = obj->properties_map()->values[key];
    if (value != NULL &&
        (text == NULL ||
         (value->type() == ::data::json::value::TYPE_STRING &&
          value->unwrap<::structs::string>() == text))) {
      const int id = gdk_rt::ensure_scene_object_id(obj);
      if (id > 0) {
        objectIds[count++] = id;
      }
    }
  }
  for (int i = 0; i < obj->child_objects().size(); ++i) {
    collect_objects_by_prop(
      obj->child_objects()[i], key, text, objectIds, count, maxObjects);
  }
}

int
gdk::object::queryObjectsByProp(const char* key, const char* value, int* objectIds, int maxObjects)
{
  if (key == NULL || objectIds == NULL || maxObjects <= 0) {
    return 0;
  }
  int count = 0;
  collect_objects_by_prop(
    gdk_rt::scene_root_object(), key, value, objectIds, count, maxObjects);
  return count;
}

int
gdk::object::getObjectPath(int object, char* buffer, int bufferSize)
{
  if (buffer == NULL || bufferSize <= 0) {
    return 0;
  }
  buffer[0] = '\0';

  ::data::game_object* obj = object_ptr(object);
  if (obj == NULL) {
    return 0;
  }

  ::data::game_object* root = gdk_rt::scene_root_object();
  ::structs::list<::structs::string> segments;
  ::data::game_object* cur = obj;
  while (cur != NULL && cur != root) {
    if (cur->name().getLength() > 0) {
      segments.push_back(cur->name());
    }
    cur = cur->parent();
  }

  int written = 0;
  for (int i = segments.size() - 1; i >= 0; --i) {
    const char* part = segments[i].cstr();
    const int partLen = (int)strlen(part);
    const int needSlash = written > 0 ? 1 : 0;
    if (written + needSlash + partLen + 1 > bufferSize) {
      return 0;
    }
    if (needSlash) {
      buffer[written++] = '/';
    }
    memcpy(buffer + written, part, (size_t)partLen);
    written += partLen;
    buffer[written] = '\0';
  }
  return written;
}

int
gdk::link::findLinksByTag(const char* tag, int* linkHandles, int maxLinks)
{
  if (tag == NULL || linkHandles == NULL || maxLinks <= 0) {
    return 0;
  }
  int count = 0;
  collect_links_by_tag(tag, linkHandles, count, maxLinks);
  return count;
}

namespace {

bool
link_tag_matches(::data::object_link* link, const char* tag)
{
  if (link == NULL) {
    return false;
  }
  if (tag == NULL || tag[0] == '\0') {
    return true;
  }
  return strcmp(link->link_tag.cstr(), tag) == 0;
}

enum object_link_query
{
  LINK_QUERY_ANY = 0,
  LINK_QUERY_OUT = 1,
  LINK_QUERY_IN = 2,
  LINK_QUERY_HANDLES = 3
};

int
query_object_links(int object,
                   const char* tag,
                   const int mode,
                   int* outIds,
                   int maxIds)
{
  ::data::game_object* obj = object_ptr(object);
  if (obj == NULL || outIds == NULL || maxIds <= 0) {
    return 0;
  }

  int count = 0;
  const ::structs::list<::data::object_link*>& links = obj->links();
  for (int i = 0; i < links.size() && count < maxIds; ++i) {
    ::data::object_link* link = links[i];
    if (link == NULL || !link->is_alive() || !link_tag_matches(link, tag)) {
      continue;
    }

    const int dir = link->dir;
    const bool isA = link->m_obj_A == obj;
    const bool isB = link->m_obj_B == obj;
    if (!isA && !isB) {
      continue;
    }

    if (mode == LINK_QUERY_HANDLES) {
      const int handle = gdk_rt::ensure_link_handle(link);
      if (handle > 0) {
        outIds[count++] = handle;
      }
      continue;
    }

    int other = 0;
    if (mode == LINK_QUERY_ANY) {
      other = gdk_rt::object_id_for(isA ? link->m_obj_B : link->m_obj_A);
    } else if (mode == LINK_QUERY_OUT) {
      if (dir == 0 || !isA) {
        continue;
      }
      other = gdk_rt::object_id_for(link->m_obj_B);
    } else {
      if (dir == 0 || !isB) {
        continue;
      }
      other = gdk_rt::object_id_for(link->m_obj_A);
    }
    if (other > 0) {
      outIds[count++] = other;
    }
  }
  return count;
}

int
query_object_linked_first(int object, const char* tag, const int mode)
{
  int id = 0;
  if (query_object_links(object, tag, mode, &id, 1) <= 0) {
    return 0;
  }
  return id;
}

} // namespace

int
gdk::link::objectLinks(int object, const char* tag, int* outHandles, int maxHandles)
{
  return query_object_links(
    object, tag, LINK_QUERY_HANDLES, outHandles, maxHandles);
}

int
gdk::link::objectLinked(int object, const char* tag, int* outIds, int maxIds)
{
  return query_object_links(object, tag, LINK_QUERY_ANY, outIds, maxIds);
}

int
gdk::link::objectLinkedOut(int object, const char* tag, int* outIds, int maxIds)
{
  return query_object_links(object, tag, LINK_QUERY_OUT, outIds, maxIds);
}

int
gdk::link::objectLinkedIn(int object, const char* tag, int* outIds, int maxIds)
{
  return query_object_links(object, tag, LINK_QUERY_IN, outIds, maxIds);
}

int
gdk::link::objectLinkedFirst(int object, const char* tag)
{
  return query_object_linked_first(object, tag, LINK_QUERY_ANY);
}

int
gdk::link::objectLinkedOutFirst(int object, const char* tag)
{
  return query_object_linked_first(object, tag, LINK_QUERY_OUT);
}

int
gdk::link::objectLinkedInFirst(int object, const char* tag)
{
  return query_object_linked_first(object, tag, LINK_QUERY_IN);
}

void
gdk::object::setObjectParent(int child, int parent)
{
  if (child <= 0) {
    return;
  }
  ::data::game_object* childObj = gdk_rt::object_for(child);
  if (childObj == NULL) {
    return;
  }

  ::data::game_object* parentObj = NULL;
  if (parent > 0) {
    parentObj = gdk_rt::object_for(parent);
    if (parentObj == NULL) {
      return;
    }
  } else {
    parentObj = gdk_rt::scene_root_object();
  }
  if (parentObj == NULL) {
    return;
  }

  PROPERTIES_DO_SILENT({ childObj->change_parent(parentObj); });
  childObj->transform()->m_is_updated = true;
}

namespace {

void
set_object_highlight_recursive(::data::game_object* obj, int style, int depth)
{
  if (obj == NULL || depth > 256) {
    return;
  }
#ifdef ENV_MODE_DEBUG
  if (obj->drawable_inst().ref() != NULL) {
    ::scene::visual::drawable_instance::datactx* data =
      obj->drawable_inst()->dataobj();
    if (data != NULL) {
      data->m_editor_params.y = (float)style;
    }
  }
#endif
  const ::structs::list<::data::game_object*>& children = obj->child_objects();
  for (int i = 0; i < children.size(); ++i) {
    set_object_highlight_recursive(children[i], style, depth + 1);
  }
}

} // namespace

void
gdk::object::setObjectHighlight(int object, int style)
{
  set_object_highlight_recursive(object_ptr(object), style, 0);
}
