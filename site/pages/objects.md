# Objects

Object IDs are chosen by the user (e.g. `1`, `2`, …).

| Function | Description |
|----------|-------------|
| `void gdk::object::createObject(int object, int mesh)` | Spawn static object from an existing mesh handle. |
| `int gdk::object::objectIsDynamic(int object)` | Returns `1` if the object is `OBJTYPE_ANIM_MOVING`. |
| `void gdk::object::setObjectDynamic(int object)` | Mark object as moving (`OBJTYPE_ANIM_MOVING`) so it keeps updating when you reposition it each tick. |
| `void gdk::object::setObjectStatic(int object)` | Mark object as static after it stops moving. |
| `void gdk::object::makeObjectCube(int object, float size)` | Create cube mesh and spawn object. |
| `void gdk::object::makeObjectSphere(int object, float size)` | Create sphere mesh and spawn object. |
| `void gdk::object::makeObjectBox(int object, float w, float h, float d)` | Create box mesh and spawn object. |
| `void gdk::object::loadObject(const char* filename, int object)` | `gdk::mesh::loadMesh` + `gdk::object::createObject`. |
| `void gdk::object::deleteObject(int object)` | Remove object from scene. Does not delete its mesh. |
| `int gdk::object::objectExist(int object)` | Returns `1` if object exists. |
| `void gdk::object::hideObject(int object)` | Hide mesh instance. |
| `void gdk::object::showObject(int object)` | Show mesh instance. |

### Transform

| Function | Description |
|----------|-------------|
| `void gdk::object::positionObject(int object, const gdk::Vec3& pos)` | Set world position. |
| `gdk::Vec3 gdk::object::objectPosition(int object)` | Get world position. |
| `void gdk::object::rotateObject(int object, const gdk::Vec3& euler)` | Set rotation from Euler XYZ (radians). |
| `gdk::Vec3 gdk::object::objectAngles(int object)` | Get Euler XYZ angles (radians). |
| `void gdk::object::scaleObject(int object, const gdk::Vec3& scale)` | Set non-uniform scale. |
| `gdk::Vec3 gdk::object::objectScale(int object)` | Get scale vector. |
| `void gdk::object::setObjectQuaternion(int object, const gdk::Quat& q)` | Set rotation quaternion. |
| `gdk::Quat gdk::object::objectQuaternion(int object)` | Get rotation quaternion. |
| `void gdk::object::setObjectParent(int child, int parent)` | Reparent under `parent` (`0` = scene root). |
| `void gdk::object::moveObject(int object, float dist)` | Move along local forward axis. |
| `void gdk::object::xRotateObject(int object, float angle)` | Increment X euler angle (radians). |
| `void gdk::object::yRotateObject(int object, float angle)` | Increment Y euler angle. |
| `void gdk::object::zRotateObject(int object, float angle)` | Increment Z euler angle. |
