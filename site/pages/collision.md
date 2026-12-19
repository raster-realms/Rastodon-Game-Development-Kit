# Collision

A collider is the shape the GDK uses to find out what an object touches: a box, a sphere, a cylinder, or the object's own model. An object has at most one. With it, the object can be hit by rays, found by queries, and report when it bumps into things.

Colliders are separate from physics: a [physics](physics.md) body has a shape of its own.

## Giving an object a collider

| Function | Description |
|----------|-------------|
| `void gdk::collision::setObjectColliderBox(int object, const gdk::Vec3& halfExtents)` | A box around the object's centre. `halfExtents` is half its size on each axis: `(1, 1, 1)` is a 2 m cube. |
| `void gdk::collision::setObjectColliderSphere(int object, float radius)` | A sphere around the object's centre. |
| `void gdk::collision::setObjectColliderCylinder(int object, float radius, float height)` | A cylinder around the object's centre. |
| `void gdk::collision::setObjectColliderFromMesh(int object)` | The shape of the model the object shows. A model loaded from a `.m3d` file, or made from triangles, gives its own triangles; a box, sphere or plane mesh gives that exact shape. Nothing happens if the object has no model. |
| `void gdk::collision::deleteObjectCollider(int object)` | Takes the collider away. |
| `int gdk::collision::objectHasCollider(int object)` | `1` if the object has a collider. |
| `void gdk::collision::setColliderActive(int object, int active)` | `0`: the collider is ignored for now, without taking it away; `1`: it counts again. |

## What kind of object it is

Each collider is one of three kinds. The kind says how often the GDK has to look at it, so the right kind keeps collision fast:

| Kind | For |
|------|-----|
| `gdk::collision::COLLIDER_STATIC` | Things that never move: the ground, walls, buildings. |
| `gdk::collision::COLLIDER_ANIMATED` | Things that stay in their place but are animated there: a door turning on its hinges, a turning fan, a swinging barrier. |
| `gdk::collision::COLLIDER_MOVING` | Things that move freely: the player, cars, thrown things. |

An animated object does not go anywhere: only its pose changes, and its collider is looked at again when it does, for example when it goes to another frame of its clip. Something that leaves its place, such as a lift or a moving platform, is `COLLIDER_MOVING`.

| Function | Description |
|----------|-------------|
| `void gdk::collision::setObjectCollisionType(int object, int type)` | Sets the object's kind. |
| `int gdk::collision::objectCollisionType(int object)` | The object's kind. |

Rays and queries take a `mask` of the kinds to look at: one of them, several joined with `|`, or `gdk::collision::COLLIDER_ALL` for all three.

## Rays and queries

| Function | Description |
|----------|-------------|
| `int gdk::collision::rayCast(const gdk::Vec3& from, const gdk::Vec3& to, int excludeObject, unsigned int mask, gdk::collision::RaycastHit& hit)` | Looks along the line from `from` to `to` for the first collider it meets, leaving out `excludeObject` (`0`: none). Returns the object it hit, `0` for nothing, and fills `hit`. |
| `int gdk::collision::queryObjectsSphere(const gdk::Vec3& center, float radius, unsigned int mask, int* objectIds, int maxObjects)` | Finds the objects whose colliders reach into a sphere. Writes up to `maxObjects` of them into `objectIds`, and returns how many. |
| `int gdk::collision::queryObjectsBox(const gdk::Vec3& boxMin, const gdk::Vec3& boxMax, unsigned int mask, int* objectIds, int maxObjects)` | The same for a box with sides along the axes, from its lowest corner to its highest. |

What the ray hit:

```cpp
struct RaycastHit
{
  int object;     // the object hit; 0: a collider of no GDK object, such as part of a loaded level
  Vec3 position;  // where the ray met it
  Vec3 normal;    // which way the surface faces there
  float distance; // how far from `from`
};
```

When the ray hits a collider of no GDK object, `rayCast` returns `1`.

```cpp
gdk::collision::RaycastHit hit;
if (gdk::collision::rayCast(eye, eye + forward * 100.0f, player, gdk::collision::COLLIDER_ALL, hit)) {
  gdk::debug::drawSphereAt(hit.position, 0.1f, 8); // where the player looks
}

int near[16];
const int count = gdk::collision::queryObjectsSphere(bombPos, 5.0f, gdk::collision::COLLIDER_MOVING, near, 16);
for (int i = 0; i < count; ++i) {
  hurt(near[i]);
}
```

## Bumping into things

A moving object finds out what it bumped into in two steps: ask for the test during the physics step, then read what was found.

| Function | Description |
|----------|-------------|
| `void gdk::collision::registerCollisionTest(int object)` | Tests the object's collider against the static ones in this physics step. Call it in `beforeSceneUpdate`, every step, for each object to test. |
| `int gdk::collision::collisionEventCount(void)` | How many bumps were found this frame. |
| `int gdk::collision::getCollisionEvent(int index, gdk::collision::Event& event)` | Reads one of them. |
| `int gdk::collision::objectHadCollision(int object)` | `1` if the object bumped into anything this frame. |
| `int gdk::collision::objectCollisionCount(int object)` | How many bumps the object was in this frame. |

What happened in one bump:

```cpp
struct Event
{
  int object;        // the object that was tested
  int hitObject;     // what it bumped into
  Vec3 position;     // where they touch
  Vec3 normal;       // which way the surface it hit faces there
  float penetration; // how far it went into it, in metres
};
```

The list is cleared each frame, right after `update`. Read it in `afterFrame`, or in the next frame's `update`; see [Loop delegate](loop-delegate.md#collisions-during-the-loop).

```cpp
class Game : public gdk::LoopDelegate
{
public:
  void
  update(float) override
  {
    if (gdk::collision::objectHadCollision(player)) { // in the frame before
      playBumpSound();
    }
  }

  void beforeSceneUpdate(float) override { gdk::collision::registerCollisionTest(player); }
};

Game game;
gdk::runGDK(&game);
```
