#ifndef GDK_H_
#define GDK_H_

#include "./gdk_config.h"
#include "./gdk_loop.h"

#include "./gdk_types.h"

#ifdef __cplusplus

namespace gdk {

namespace m3d {
/// How gdk::mesh::loadMeshM3d reads a model file (set with gdk::mesh::setM3dImportOptions).
struct ImportOptions
{
  /// 1: the file has Y pointing up, as most modelling tools write it; it is turned to the game's Z up.
  int yUp;
};
} // namespace m3d

/// Colliders, ray casts and collision events.
namespace collision {
struct Event
{
  int object;
  int hitObject;
  Vec3 position;
  Vec3 normal;
  float penetration;
};

struct RaycastHit
{
  int object;
  Vec3 position;
  Vec3 normal;
  float distance;
};
} // namespace collision

/// Rigid bodies, forces and joints.
namespace physics {
struct Stats
{
  int bodiesTotal;
  int bodiesDynamic;
  int bodiesAsleep;
  int jointsTotal;
  int jointsAsleep;
  int bodyPairsTested;
  int bodyPairsFiltered;
  int bodyPairsWithContacts;
  int contactEquations;
  int frictionEquations;
  int frictionTorsional;
  int jointEquations;
  int solverEquations;
  int solverIterations;
  int solverIterationLimit;
  int solverIslands;
};
} // namespace physics

/// Splines: smooth curves through points.
namespace spline {
struct Sample
{
  Vec3 position;
  Vec3 forward;
  Vec3 up;
};
} // namespace spline

} // namespace gdk

namespace gdk {
/// Skeletal animation: the clips of a mesh, played on its objects.
namespace anim {
/// A clip: one movement of a mesh's skeleton, such as "walk" or "jump".
struct Clip
{
  /// As the file names it; "" if it has none. There until the mesh is deleted.
  const char* name;
  /// How many frames it has; 2.5 is halfway between frames 2 and 3.
  int frames;
  /// How long it takes from its first frame to its last.
  float seconds;
};
/// How many clips the mesh has; 0 if it has no skeleton.
int clipCount(int mesh);
/// The clip of that name, as an index from 0; -1 if the mesh has none by that name.
int findClip(int mesh, const char* name);
/// Fills clip with what the clip is. 0 if the mesh has no such clip.
int getClip(int mesh, int clip, Clip& info);
/// A moment of a clip: the clip, and the frame in it; 2.5 is halfway between
/// frames 2 and 3.
struct ClipFrame
{
  int clip;
  float frame;
};
/// Plays a clip on the object, from that moment, at the clip's own speed; with
/// loop 1, over and over. 0 if the object's mesh has no such clip.
int playClip(int object, ClipFrame from, int loop);
/// Stops the object where it is.
void stopClip(int object);
/// Shows the object still, at that moment of a clip. 0 if the object's mesh
/// has no such clip.
int setClipFrame(int object, ClipFrame at);
/// Shows the object still, in a pose between two moments, of one clip or of
/// two: t 0 is a, t 1 is b. 0 if the object's mesh has no such clip.
int blendClipFrames(int object, ClipFrame a, ClipFrame b, float t);
/// The object's clip and where in it the object is; clip -1 if its mesh has
/// none. While blended, the moment it is blended from.
ClipFrame objectClipFrame(int object);
/// 1 if the object's clip is playing.
int objectClipPlaying(int object);
/// 1 if it is playing over and over.
int objectClipLooping(int object);
} // namespace anim
} // namespace gdk

namespace gdk {
/// Asset files and the resources in them.
/// Asset files, and what they hold: the store of the game's resources.
namespace assets {
/// The kinds of resources in the store.
constexpr int STORE_MATERIAL = 0;
constexpr int STORE_SHADER = 1;
constexpr int STORE_SHADER_PROGRAM = 2;
constexpr int STORE_SHADER_CODE = 3;
constexpr int STORE_TEXTURE = 4;
/// A mesh of an asset file is named as there ("crate"); one of a bin is "bin/mesh".
constexpr int STORE_MESH = 5;
/// The bins: files that hold meshes. Listed only; their meshes are loaded.
constexpr int STORE_BIN = 6;

/// Loads one more asset file, from the data folder. 0 if it could not be read.
int loadAssetsFile(const char* path);
/// Loads again the asset files that changed on the disk; returns how many.
int reloadAllAssetFiles(void);
/// 1 if the store has a resource of that kind and name.
int resourceExist(int kind, const char* name);
/// The handle of a resource of the store, by its kind and name; the same handle
/// each time. A mesh name without a bin is looked for in the asset files first,
/// then in every bin. 0 if the store has no such resource.
int loadResource(int kind, const char* name);
/// How many resources of that kind the store has.
int storeResourceCount(int kind);
/// The name of one, from 0 to storeResourceCount - 1; it lasts until asset
/// files are loaded or read again. "" if there is none.
const char* storeResourceName(int kind, int index);
} // namespace assets
} // namespace gdk

namespace gdk {
namespace collision {
constexpr int COLLIDER_STATIC = 1u;
constexpr int COLLIDER_ANIMATED = 2u;
constexpr int COLLIDER_MOVING = 4u;
constexpr int COLLIDER_ALL = 7u;

void deleteObjectCollider(int object);
int objectHasCollider(int object);
void setColliderActive(int object, int active);
void setObjectCollisionType(int object, int collisionType);
int objectCollisionType(int object);
void registerCollisionTest(int object);
int collisionEventCount(void);
int objectHadCollision(int object);
int objectCollisionCount(int object);
int rayCast(const Vec3& from, const Vec3& to, int excludeObject, unsigned int treeMask, RaycastHit& hit);
int queryObjectsSphere(const Vec3& center, float radius, unsigned int treeMask, int* objectIds, int maxObjects);
int queryObjectsBox(const Vec3& boxMin, const Vec3& boxMax, unsigned int treeMask, int* objectIds, int maxObjects);
int getCollisionEvent(int index, Event& event);
void setObjectColliderBox(int object, const Vec3& halfExtents);
void setObjectColliderSphere(int object, float radius);
void setObjectColliderCylinder(int object, float radius, float height);
void setObjectColliderFromMesh(int object);
} // namespace collision
} // namespace gdk

namespace gdk {
/// Lines and shapes drawn to see what is going on.
namespace debug {
constexpr int DEBUG_DRAW_NONE = 0u;
constexpr int DEBUG_DRAW_NO_SELECTION_TINT = 1u;
constexpr int DEBUG_DRAW_NO_GPU_PICK = 2u;
constexpr int DEBUG_DRAW_GRID_BACKGROUND = 4u;
constexpr int DEBUG_DRAW_DECORATIVE = 3u;
constexpr int DEBUG_DRAW_GRID = 7u;

/// How long the parts of the last whole frame took, in milliseconds of CPU
/// time. A pass that did not run, or is not in the pipeline, is 0.
struct Stats
{
  /// The whole frame, without waiting for the screen.
  float frameMs;
  /// The objects' own updates, before and after physics, in all the frame's steps.
  float objectsMs;
  /// Finding what touches what, in all the frame's steps.
  float collisionMs;
  /// Moving the physics bodies, in all the frame's steps.
  float physicsMs;
  /// Drawing the scene: all the passes below, and afterRender.
  float renderMs;
  /// Drawing the user interface, with drawUI.
  float uiMs;
  /// The render passes, by name.
  float shadowsMs;
  float gbufferMs;
  float giBakeMs;
  float lightsMs;
  float ssaoGiMs;
  float bloomMs;
  float skyMs;
  float composeMs;
  float antialiasMs;
  float displayMs;
  /// All your own passes together.
  float gamePassesMs;
};
/// Starts measuring each frame. It is off at the start, as it costs a little
/// time each frame.
void statsOn(void);
void statsOff(void);
int statsEnabled(void);
/// Fills stats with the last whole frame's times. Returns 0 and leaves stats
/// as it is when there is none yet: when measuring is off, in the frame
/// statsOn is called, and in web builds, which cannot measure.
int getStats(Stats& stats);
void debugDrawOn(void);
void debugDrawOff(void);
int debugDrawEnabled(void);
void drawPoint(const Vec3& pos, float size = 2.0f, int xray = 0, const Vec4& color = Vec4(1.0f, 1.0f, 1.0f, 1.0f));
void drawLine(const Vec3& v1, const Vec3& v2, float size = 2.0f, int xray = 0, const Vec4& color = Vec4(1.0f, 1.0f, 1.0f, 1.0f), unsigned int drawFlags = gdk::debug::DEBUG_DRAW_NONE);
void drawLines(const Vec3* segments, int lineCount, float size = 2.0f, int xray = 0, const Vec4& color = Vec4(1.0f, 1.0f, 1.0f, 1.0f));
void drawLineBasis(const Basis& bas, const Vec3& v1, const Vec3& v2, float size = 2.0f, int xray = 0, const Vec4& color = Vec4(1.0f, 1.0f, 1.0f, 1.0f), unsigned int drawFlags = gdk::debug::DEBUG_DRAW_NONE);
void drawVec(const Vec3& from, const Vec3& to, float size = 2.0f, int xray = 0, const Vec4& color = Vec4(1.0f, 1.0f, 1.0f, 1.0f));
void drawBox(const Basis& bas, float size = 2.0f, int xray = 0, const Vec4& color = Vec4(1.0f, 1.0f, 1.0f, 1.0f));
void drawBoxExtents(const Vec3& vmin, const Vec3& vmax, float size = 2.0f, int xray = 0, const Vec4& color = Vec4(1.0f, 1.0f, 1.0f, 1.0f));
void drawBasis(const Basis& bas, float size = 2.0f, int xray = 0);
void drawTriangle(const Vec3& v1, const Vec3& v2, const Vec3& v3, const Basis& bas, float size = 2.0f, int xray = 0, const Vec4& color = Vec4(1.0f, 1.0f, 1.0f, 1.0f));
void drawCircle(const Basis& bas, float radius, int segments, float size = 2.0f, int xray = 0, const Vec4& color = Vec4(1.0f, 1.0f, 1.0f, 1.0f));
void drawSphere(const Basis& bas, float radius, int segments, float size = 2.0f, int xray = 0, const Vec4& color = Vec4(1.0f, 1.0f, 1.0f, 1.0f));
void drawSphereAt(const Vec3& pos, float radius, int segments, float size = 2.0f, int xray = 0, const Vec4& color = Vec4(1.0f, 1.0f, 1.0f, 1.0f));
void drawCone(const Basis& bas, float radius, float height, int segments, float size = 2.0f, int xray = 0, const Vec4& color = Vec4(1.0f, 1.0f, 1.0f, 1.0f));
void drawCylinder(const Basis& bas, float radius, float height, int segments, float size = 2.0f, int xray = 0, const Vec4& color = Vec4(1.0f, 1.0f, 1.0f, 1.0f));
void drawFrustrum(const Basis& bas, float fovDeg, float znear, float zfar, float size = 2.0f, int xray = 0, const Vec4& color = Vec4(1.0f, 1.0f, 1.0f, 1.0f));
void drawOrthoFrustrum(const Basis& bas, float halfWidth, float halfHeight, float znear, float zfar, float size = 2.0f, int xray = 0, const Vec4& color = Vec4(1.0f, 1.0f, 1.0f, 1.0f));
} // namespace debug
} // namespace gdk
#endif

#endif
