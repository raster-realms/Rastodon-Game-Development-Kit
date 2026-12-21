# Nav meshes

A nav mesh is where one can walk on the mesh of an object, and it finds the way from one place to another. It is a component of the object, so it can come from an og file as well. It is made when it is used for the first time, and again when the object gets another mesh, rotation or scale. All positions are in the world.

One can walk from a triangle to the next only over an edge that they share.

| Function | Description |
|----------|-------------|
| `void gdk::nav::createNavMesh(int object)` | The object's mesh can be walked on. |
| `void gdk::nav::deleteNavMesh(int object)` | Remove it. |
| `int gdk::nav::navMeshExist(int object)` | 1 if the object has one. |
| `void gdk::nav::setNavMeshMaxSlope(int object, float angle)` | Steeper triangles are walls, in radians. 30 degrees at first. |
| `void gdk::nav::setNavMeshRadius(int object, float radius)` | Corners are passed at this distance, narrower gaps are closed. 0 at first. |
| `void gdk::nav::rebuildNavMesh(int object)` | Call it after the mesh itself was changed. |
| `int gdk::nav::closestNavPoint(int object, const gdk::Vec3& point, float distance, gdk::Vec3& found)` | The closest place to walk on, no further than `distance`. 0: there is none. |
| `int gdk::nav::findPath(int object, const gdk::Vec3& from, const gdk::Vec3& to, float distance)` | Finds the way and returns how many points it has, 0: there is no way. `from` and `to` may be up to `distance` away from the nav mesh. |
| `gdk::Vec3 gdk::nav::pathPoint(int index)` | A point of the way that was found last. |
| `void gdk::nav::drawNavMesh(int object)` | Draws its edges for this frame. |

```cpp
gdk::nav::createNavMesh(level);
const int count = gdk::nav::findPath(level, enemyPos, playerPos, 2.0f);
if (count > 1) {
  walkTo(gdk::nav::pathPoint(1)); // (0 is where it stands)
}
```
