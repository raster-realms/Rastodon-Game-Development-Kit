# Scene object search

Search the active scene. Objects found in the scene graph are assigned GDK object IDs on demand (not owned by GDK unless created via `gdk::object::createObject` / `gdk::og::appendOg`).

Pass `0` as the parent object to mean the scene root.

| Function | Description |
|----------|-------------|
| `int gdk::object::sceneRoot(void)` | Scene root object id. |
| `int gdk::object::objectChildCount(int object)` | Number of direct children (`0` = scene root). |
| `int gdk::object::objectChild(int object, int index)` | Child object id by index. |
| `int gdk::object::objectParent(int object)` | Parent object id (`gdk::object::sceneRoot()` for root's children). |
| `int gdk::object::findObjectByPath(const char* path)` | Find by `/`-separated path from scene root, e.g. `"player/gun"`. |
| `int gdk::object::findObjectByPathFrom(int object, const char* path)` | Find by path relative to `object` (`0` = scene root). |
| `int gdk::object::queryObjectsByName(const char* name, int* objectIds, int maxObjects)` | Depth-first search for all objects with exact name. Returns count. |
| `int gdk::object::objectHasProp(int object, const char* key)` | 1 if the object has this property (`"props"` in an [object graph file](og-file-format.md#properties)). |
| `float gdk::object::objectProp(int object, const char* key, float def)` | A number, or a yes/no as 1 or 0. `def` if there is none. |
| `const char* gdk::object::objectPropText(int object, const char* key, const char* def)` | A text. |
| `gdk::Vec3 gdk::object::objectPropVec(int object, const char* key, const gdk::Vec3& def)` | A vector. |
| `void gdk::object::setObjectProp / setObjectPropText / setObjectPropVec(int object, const char* key, value)` | Add or change a property. |
| `void gdk::object::deleteObjectProp(int object, const char* key)` | Remove it. |
| `int gdk::object::queryObjectsByProp(const char* key, const char* value, int* objectIds, int maxObjects)` | All objects with this property, also those inside ogs; with a `value`, only those with this text. Returns count. |
| `int gdk::object::getObjectPath(int object, char* buffer, int bufferSize)` | Write hierarchy path into buffer. Returns path length or `0`. |
| `int gdk::link::findLinksByTag(const char* tag, int* linkHandles, int maxLinks)` | Find links with matching `link_tag`. Returns count. |
| `void gdk::object::setObjectParent(int child, int parent)` | Reparent `child` under `parent` (`0` = scene root). Child inherits parent transform. |

Objects discovered via search are mapped to GDK object ids on demand (`ensure_scene_object_id`). They are not GDK-owned unless created with `gdk::object::createObject` / `gdk::og::appendOg`.

```cpp
const int mover = gdk::object::findObjectByPath("mover");
const int target = gdk::object::findObjectByPath("target");

int children[16];
const int n = gdk::object::objectChildCount(0);  // 0 = scene root
for (int i = 0; i < n; ++i) {
  children[i] = gdk::object::objectChild(0, i);
}

char path[128];
gdk::object::getObjectPath(mover, path, sizeof(path));

int linkHandles[16];
const int linkCount = gdk::link::findLinksByTag("patrol", linkHandles, 16);
```
