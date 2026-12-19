# Visibility rooms and portals

Visibility partitioning splits the world into **rooms** (axis-aligned boxes) connected by **portals** (links between rooms). The engine uses this to decide which rooms are “active” from the camera position.

### Concepts

- **Room** — A box, given by two opposite corners, with a numeric ID and optional name.
- **Portal** — A bidirectional link between two room IDs (`gdk::visibility::linkVisibilityRooms`). There is no separate portal geometry; overlapping room bounds or a thin connector box can represent a doorway.
- **Active set** — The room containing the camera **plus all directly linked neighbors**. Updated every gameplay frame and on `gdk::visibility::updateVisibility()`.

### Functions

| Function | Description |
|----------|-------------|
| `int gdk::visibility::createVisibilityRoom(const char* name, const gdk::Vec3& boxMin, const gdk::Vec3& boxMax)` | Create a room, the box from `boxMin` to `boxMax`. Returns room ID (`>0`) or `0` on failure. |
| `void gdk::visibility::setVisibilityRoomBounds(int areaId, const gdk::Vec3& boxMin, const gdk::Vec3& boxMax)` | Move or resize a room's box. |
| `void gdk::visibility::setVisibilityRoomName(int areaId, const char* name)` | Rename a room. |
| `void gdk::visibility::deleteVisibilityRoom(int areaId)` | Remove room and all links to it. |
| `void gdk::visibility::linkVisibilityRooms(int areaA, int areaB)` | Add portal between rooms (bidirectional). |
| `void gdk::visibility::unlinkVisibilityRooms(int areaA, int areaB)` | Remove portal. |
| `int gdk::visibility::findVisibilityRoomAt(const gdk::Vec3& point)` | Room ID at point, or `0`. |
| `int gdk::visibility::visibilityRoomCount(void)` | Number of rooms. |
| `void gdk::visibility::updateVisibility(void)` | Recompute active set from camera (also called automatically each frame). |
| `int gdk::visibility::isVisibilityRoomActive(int areaId)` | Returns `1` if room is in the active set for the current camera. |

### Typical setup

```cpp
const int roomA = gdk::visibility::createVisibilityRoom(
  "hall", gdk::Vec3(0, 0, 0), gdk::Vec3(20, 5, 10));

const int roomB = gdk::visibility::createVisibilityRoom(
  "kitchen", gdk::Vec3(18, 0, 0), gdk::Vec3(30, 5, 10));

gdk::visibility::linkVisibilityRooms(roomA, roomB);

const int kitchenLight = gdk::light::createLight(gdk::light::LIGHT_OMNI);
gdk::light::positionLight(kitchenLight, gdk::Vec3(20.0f, 3.0f, 5.0f));
gdk::light::setLightArea(kitchenLight, roomB);
```

### Using active rooms in game logic

- Call `gdk::visibility::isVisibilityRoomActive(roomId)` to gate spawning, AI, or audio.
- Assign lights to rooms with `gdk::light::setLightArea` so they only affect linked visibility zones (engine light culling uses `area_id`).
- If no rooms exist, `gdk::visibility::isVisibilityRoomActive` returns `1` for all IDs (no partitioning).

Rooms can also be saved in an object graph's file: see [Rooms in the object graph file format](og-file-format.md#rooms). They join the scene's rooms when the graph is loaded, moved to where the graph is placed.
