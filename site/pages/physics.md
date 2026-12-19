# Physics

| Function | Description |
|----------|-------------|
| `void gdk::physics::createPhysicsBody(int object, int bodyType, float mass)` | Create rigid body from collider shape. |
| `void gdk::physics::deletePhysicsBody(int object)` | Remove physics body. |
| `int gdk::physics::objectHasPhysicsBody(int object)` | Returns `1` if present. |
| `void gdk::physics::setPhysicsFilter(int object, int group, int mask)` | Collision filter group/mask. |
| `void gdk::physics::setObjectVelocity(int object, const gdk::Vec3& vel)` | Linear velocity. |
| `gdk::Vec3 gdk::physics::objectVelocity(int object)` | Get linear velocity. |
| `void gdk::physics::setObjectAngularVelocity(int object, const gdk::Vec3& vel)` | Angular velocity. |
| `gdk::Vec3 gdk::physics::objectAngularVelocity(int object)` | Get angular velocity. |
| `void gdk::physics::setObjectDamping(int object, float linear, float angular)` | Linear and angular damping. |
| `void gdk::physics::setObjectAllowSleep(int object, int allow)` | Allow the solver to sleep the body (`0`/`1`). |
| `void gdk::physics::setObjectCollisionResponse(int object, int on)` | Enable/disable rigid-body contact response (`0`/`1`). |
| `void gdk::physics::setObjectMass(int object, float mass)` | Set mass and rebuild inertia. |
| `float gdk::physics::objectMass(int object)` | Get mass. |
| `void gdk::physics::wakeObject(int object)` | Wake a sleeping body. |
| `void gdk::physics::applyForce(int object, const gdk::Vec3& force)` | Apply force to body. |
| `void gdk::physics::applyForceAtPoint(int object, const gdk::Vec3& force, const gdk::Vec3& worldPoint)` | Apply force at a world point (adds the matching torque). |
| `void gdk::physics::setObjectShapeOffset(int object, const gdk::Vec3& localOffset)` | Offset the body's collision shape from its centre of mass (body-local). |
| `int gdk::physics::createPhysicsMaterial(const char* name)` | Create a physics material handle. |
| `void gdk::physics::deletePhysicsMaterial(int material)` | Delete a physics material. |
| `void gdk::physics::setObjectPhysicsMaterial(int object, int material)` | Assign a physics material to a body. |
| `void gdk::physics::addContactMaterial(int a, int b, float friction, float restitution)` | Pair friction/restitution for two physics materials. |
| `void gdk::physics::setGravity(const gdk::Vec3& g)` | World gravity. |
| `gdk::Vec3 gdk::physics::gravity(void)` | Get world gravity. |
| `void gdk::physics::syncObjectToPhysics(int object)` | Copy transform → body. |
| `void gdk::physics::syncPhysicsToObject(int object)` | Copy body → transform + collider. |
| `void gdk::object::forceObjectDraw(int object)` | Force the object's drawable visible this frame. |
| `void gdk::object::syncObjectDrawable(int object)` | Recompute object transform and drawable basis. |

| Constant | Body type |
|----------|-----------|
| `gdk::physics::PHYS_BODY_GHOST` | Ghost (no simulation) |
| `gdk::physics::PHYS_BODY_DYNAMIC` | Dynamic rigid body |
| `gdk::physics::PHYS_BODY_STATIC` | Static rigid body |
| `gdk::physics::PHYS_BODY_KINEMATIC` | Kinematic body |

### Rigid joints

Rigid constraints solved each physics step via the world SPOOK/GS solver. Pivots are in **local body space**. Connected bodies do not collide with each other (`collideConnected = false`).

| Function | Description |
|----------|-------------|
| `int gdk::physics::createDistanceJoint(int objectA, int objectB, const gdk::Vec3& pivotA, const gdk::Vec3& pivotB, float distance, float stiffness)` | Fixed-distance constraint between two anchor points. Returns joint handle (`>0`) or `0`. `stiffness` is the SPOOK constraint stiffness (use `1e6` for hard chains). |
| `int gdk::physics::createSpringJoint(int objectA, int objectB, const gdk::Vec3& pivotA, const gdk::Vec3& pivotB, float restLength, float stiffness, float damping)` | Spring constraint between two anchor points. `restLength` is the rest distance; typical values are ~`100` stiffness / ~`1` damping for light links. |
| `int gdk::physics::createPointToPointJoint(int objectA, int objectB, const gdk::Vec3& pivotA, const gdk::Vec3& pivotB, float stiffness)` | Lock two anchor points together (three axis equations). Use for pins and cloth attachment. |
| `void gdk::physics::deleteJoint(int joint)` | Remove a joint created by the APIs above. |

Both bodies must already have physics bodies (`gdk::physics::createPhysicsBody`). Set rest length / distance from the spawned pose (measure anchor-to-anchor distance at setup time) to avoid frame-1 impulses.

```cpp
const gdk::Vec3 pivotA(0.0f, -0.25f, 0.0f);
const gdk::Vec3 pivotB(0.0f,  0.22f, 0.0f);
const gdk::Vec3 a = gdk::object::objectPosition(anchor) + pivotA;
const gdk::Vec3 b = gdk::object::objectPosition(link) + pivotB;
const float rest = (b - a).length();

int chainLink = gdk::physics::createDistanceJoint(anchor, link, pivotA, pivotB, rest, 1e6f);
int ropeLink  = gdk::physics::createSpringJoint(prev, link, pivotA, pivotB, rest, 120.0f, 1.5f);
int clothPin  = gdk::physics::createPointToPointJoint(pin, node, gdk::Vec3(0.0f), gdk::Vec3(0.0f), 1e6f);

gdk::physics::deleteJoint(chainLink);
```
