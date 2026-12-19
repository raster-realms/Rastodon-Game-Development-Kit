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
  float lightsMs;
  float ssaoMs;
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

namespace gdk {
/// Particles, trails, billboards and decals.
namespace fx {
/// freezes the particles and decals where they are (a game's pause menu):
/// emitters stop, particles hold still and don't age, decals don't fade
void setEffectsPaused(int paused);
void createParticleEmitter(int object);
void deleteParticleEmitter(int object);
void setParticleEmitterEnabled(int object, int enabled);
void setParticleEmitterRate(int object, float rate);
void setParticleEmitterLifetime(int object, float lifetime);
void setParticleEmitterRadius(int object, float radius);
void setParticleEmitterVelocity(int object, float x, float y, float z);
void setParticleEmitterSpread(int object, float spread);
void setParticleEmitterSpin(int object, float spin);
void setParticleEmitterSize(int object, float size);
/// its particles thrown and falling: fall times g, air drag 1/s (0, 0: they
/// float like smoke)
void setParticleEmitterFall(int object, float fall, float airDrag);
void setParticleEmitterTexture(int object, const char* path);
void createTrailRenderer(int object);
void deleteTrailRenderer(int object);
void setTrailEnabled(int object, int enabled);
void setTrailWidth(int object, float width);
void setTrailFollowObject(int object, int follow);
void setTrailMinSegmentLen(int object, float length);
void setTrailLength(int object, float length);
void setTrailSections(int object, int sections);
void createBillboard(int object);
void deleteBillboard(int object);
void setBillboardEnabled(int object, int enabled);
void setBillboardSize(int object, float size);
void setBillboardMode(int object, int mode);
void setBillboardTexture(int object, const char* path);
int spawnBillboard(float x, float y, float z, float size, int mode, const char* texture);
/// width x height billboard (mode 0 faces the camera, 1 stays upright and
/// turns around Z); returns the pool slot for despawnBillboard
int spawnBillboardRect(float x, float y, float z, float width, float height, int mode, const char* texture);
void despawnBillboard(int slot);
/// an upright one (mode 1) lit as the round crown of a tree: shape 1 an egg
/// round `middle` (-1 the picture's bottom, 1 its top), 2 a cone; 0 flat
void setBillboardCrown(int slot, int shape, float middle);
void createDecalSpawner(int object);
void deleteDecalSpawner(int object);
void setDecalSpawnerEnabled(int object, int enabled);
void setDecalSpawnerSize(int object, float size);
void setDecalSpawnerLifetime(int object, float lifetime);
void setDecalSpawnerInterval(int object, float interval);
void setDecalSpawnerTexture(int object, const char* path);
int projectDecal(int object);
/// one projected decal box, placed directly (no spawner): a box centred on pos,
/// width across, length along 'along', depth along 'down' (the projection
/// direction, into the surface). The texture's u runs across, v along.
struct DecalBox
{
  Vec3 pos;
  Vec3 along;
  Vec3 down;
  float width = 0.3f;
  float length = 1.0f;
  float depth = 0.5f;
  float lifetime = 10.0f;
  /// > 0: hold, then fade over the last fadeTime s; 0: fade all life
  float fadeTime = 0.0f;
  /// opacity
  float strength = 1.0f;
  /// texture repeats along the box
  float vScale = 1.0f;
  /// texture v at the box's back end
  float vOffset = 0.0f;
  const char* texture = nullptr;
};
int projectDecalBox(const DecalBox& d);
/// a decal that stays until deleted and is moved with moveDecal (a car's
/// shadow, say): lifetime and fading are ignored. Returns a handle, 0 if none
int createDecal(const DecalBox& d);
/// moves (and resizes, and sets the strength of) a decal from createDecal
void moveDecal(int decal, const DecalBox& d);
void deleteDecal(int decal);
void clearDecals(void);
} // namespace fx
} // namespace gdk

namespace gdk {
/// Layers of the scene.
namespace layer {
int appendScene(void);
void clearScene(int handle);
} // namespace layer
} // namespace gdk

namespace gdk {
/// Lights, the sun, the sky and fog.
namespace light {
/// equirectangular sky panorama shown wherever nothing is drawn (u = azimuth
/// around Z, v = 0 at the zenith); 0 goes back to the flat sky colour
void setSkyTexture(int texture);
/// a procedural sky instead of the panorama (on 0: back to it): a gradient
/// from the horizon colour up to the zenith's, the sun's disk and glow in its
/// colour (towardsSun: where it stands), clouds 0 none .. 1 overcast. Colours
/// as displayed (0..1). Water (the normal buffer's w 2) reflects it.
void setProceduralSky(int on, const Vec3& zenith, const Vec3& horizon, const Vec3& sun,
                      const Vec3& towardsSun, float clouds);
/// the clouds of the procedural sky. Baked (1): the whole sky is drawn once and
/// stands still until it is changed, next to free every frame (a change of the
/// sky takes about half a second to show). Moving (0, the default): they drift with
/// the wind and the camera can fly between and over them, some ms a frame
void setCloudsBaked(int baked);
/// where their layer is (m over z 0) and how they look: softness 0 crisp puffs
/// .. 1 soft banks
void setCloudShape(float base, float top, float softness);
/// the wind that carries moving clouds, m/s over the ground
void setCloudWind(float x, float y);
/// the map's water: one plane at `level` filling every low place (on 0: none),
/// its colour as displayed and how clear it is (m: half the light gone)
void setWaterPlane(int on, float level, const Vec3& colour, float clarity);
/// the screen as an old console's picture: big pixels, `across` by `down`
/// (0: off, the full picture), over `fill` of the screen's width (1: all of
/// it; less: black bars at the sides). The UI drawn over it stays sharp
void setRetroPicture(int across, int down, float fill);
/// the finished picture's colour tone (the UI over it keeps its colours). As
/// it stands here it changes nothing
struct PictureTone
{
  float brightness = 1.0f, contrast = 1.0f, saturation = 1.0f;
  /// -1 blue .. 1 orange
  float warmth = 0.0f;
  /// -1 green .. 1 magenta
  float tint = 0.0f;
  /// how far the black is raised to grey
  float blacks = 0.0f;
  /// how much darker the corners are
  float vignette = 0.0f;
  /// the steps a colour has, dithered (0: all; a PlayStation: 32)
  float levels = 0.0f;
  /// a colour added where it is dark
  Vec3 shadows = Vec3(0.0f, 0.0f, 0.0f);
  /// and where it is light
  Vec3 lights = Vec3(0.0f, 0.0f, 0.0f);
};
void setPictureTone(const PictureTone& tone);
/// the finished picture blurred, 0 (sharp) to 1 (the UI over it stays sharp)
void setPictureBlur(float amount);
/// with it, something held up to the camera: what is nearer than `within` (m)
/// stays sharp and bright (0: nothing), the rest is `dark` (0..1) darker
void setPictureFront(float within, float dark);
constexpr int LIGHT_PROJ = 0;
constexpr int LIGHT_PROJ_CONE = 1;
constexpr int LIGHT_OMNI = 2;

int createLight(int lightType);
void deleteLight(int light);
int lightExist(int light);
void setLightEnabled(int light, int enabled);
void setLightCastShadows(int light, int castShadows);
void setLightIntensity(int light, float intensity);
void setLightRange(int light, float range);
void setLightSpotAngle(int light, float angle);
void setLightArea(int light, int areaId);
void createSun(void);
void deleteSun(void);
int sunExist(void);
void setSunEnabled(int enabled);
void setSunCastShadows(int castShadows);
void setSunIntensity(float intensity);
void setLightColor(int light, const Vec3& color);
void positionLight(int light, const Vec3& pos);
Vec3 lightPosition(int light);
void setLightWorldLookAt(int light, const Vec3& worldPos, const Vec3& target);
void pointLight(int light, const Vec3& target);
int objectForLight(int light);
int objectHasLight(int object);
void createObjectLight(int object, int lightType);
int objectLightType(int object);
void setObjectLightType(int object, int lightType);
void setObjectLightEnabled(int object, int enabled);
void setObjectLightCastShadows(int object, int castShadows);
void setObjectLightUseDynamicShadow(int object, int useDynamicShadow);
void setObjectLightColor(int object, const Vec3& color);
void setObjectLightIntensity(int object, float intensity);
void setObjectLightRange(int object, float range);
void setObjectLightSpotAngle(int object, float angle);
void setObjectLightArea(int object, int areaId);
void pointObjectLight(int object, const Vec3& target);
void setSunColor(const Vec3& color);
void pointSun(const Vec3& target);
/// the way the sun's light travels (a direction; it is normalized)
void setSunDirection(const Vec3& direction);
void rotateSun(const Vec3& euler);
/// the sun's static shadows (everything not dynamic, billboards included,
/// turned to the sun and cut out by their alpha) baked once over these world
/// bounds into a map of mapSize texels a side. The camera's cascades are still
/// drawn live on top: the static scenery in the near ones, the dynamic objects
/// in all. mapSize 0 turns it off.
void setSunShadowBounds(const Vec3& boundsMin, const Vec3& boundsMax, int mapSize);
/// bake the sun's world shadow map again (the static scenery changed)
void rebakeSunShadow(void);
/// where the sun's four shadow cascades end, in metres in front of the camera
/// (the last is how far the live shadows reach); all 0: worked out by the
/// engine from its shadow distance
void setSunCascadeSplits(float split0, float split1, float split2, float split3);
Vec3 sunAngles(void);
/// the way the sun's light travels (unit; zero when there is no sun)
Vec3 sunDirection(void);
} // namespace light
} // namespace gdk
#endif

#endif
