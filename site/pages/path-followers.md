# Path followers

Path followers move an object along a spline, at a steady speed. A path is simply an object with a spline. State is per follower object (not a separate handle).

| Constant | Mode |
|----------|------|
| `gdk::path::PATH_FOLLOW_ONCE` | Stop at ends |
| `gdk::path::PATH_FOLLOW_LOOP` | Wrap distance |
| `gdk::path::PATH_FOLLOW_PINGPONG` | Reverse at ends |

| Function | Description |
|----------|-------------|
| `void gdk::path::createPathFollower(int object, int splineObject)` | `object` follows the spline of `splineObject`. |
| `void gdk::path::deletePathFollower(int object)` | Remove follower state. |
| `void gdk::path::setPathFollowerActive(int object, int active)` | Enable/disable movement. |
| `void gdk::path::setPathFollowerSpeed(int object, float speed)` | Speed in world units per second. |
| `void gdk::path::setPathFollowerMode(int object, int mode)` | `DB_PATH_FOLLOW_*` mode. |
| `void gdk::path::setPathFollowerDistance(int object, float distance)` | Set current arc-length position. |
| `float gdk::path::pathFollowerDistance(int object)` | Get current arc-length position. |

Follower sets world position from the spline and yaw from the forward vector.

```cpp
gdk::path::createPathFollower(player, 1);
gdk::path::setPathFollowerSpeed(player, 3.0f);
gdk::path::setPathFollowerMode(player, gdk::path::PATH_FOLLOW_LOOP);
```
