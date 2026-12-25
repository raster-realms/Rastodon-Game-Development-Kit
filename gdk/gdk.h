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
/// fov: the angle it sees, top to bottom, in radians
void drawFrustrum(const Basis& bas, float fov, float znear, float zfar, float size = 2.0f, int xray = 0, const Vec4& color = Vec4(1.0f, 1.0f, 1.0f, 1.0f));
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
/// Lights, the sun, the sky and fog.
namespace light {
/// equirectangular sky panorama shown wherever nothing is drawn (u = azimuth
/// around Z, v = 0 at the zenith); 0 goes back to the flat sky colour
void setSkyTexture(int texture);
/// a procedural sky instead of the panorama (on 0: back to it): a gradient
/// from the horizon colour up to the zenith's, the sun's disk and glow in its
/// colour (towardsSun: where it stands). Colours as displayed (0..1). Water
/// (the normal buffer's w 2) reflects it.
void setProceduralSky(int on, const Vec3& zenith, const Vec3& horizon, const Vec3& sun,
                      const Vec3& towardsSun);
/// the map's water: one plane at `level` filling every low place (on 0: none),
/// its colour as displayed and how clear it is (m: half the light gone)
void setWaterPlane(int on, float level, const Vec3& colour, float clarity);
/// the screen as an old console's picture: big pixels, `across` by `down`
/// (0: off, the full picture), over `fill` of the screen's width (1: all of
/// it; less: black bars at the sides). The UI drawn over it stays sharp
void setRetroPicture(int across, int down, float fill);
/// with such a picture, its meshes too (1): their corners jump from one big
/// pixel to the next and their pictures bend, as that console drew them
void setPS1RetroMeshes(int on);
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
/// the spot light's cone, in radians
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
/// angles in radians, turned about y, then x, then z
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
/// in radians
Vec3 sunAngles(void);
/// the way the sun's light travels (unit; zero when there is no sun)
Vec3 sunDirection(void);
} // namespace light
} // namespace gdk

namespace gdk {
/// Links between objects.
namespace link {
/// A tag says what the link means ("opens", "patrol"). dir 0: both ways, else
/// from A to B.
int createLink(int objectA, int objectB, const char* tag = "", int dir = 0);
void setLinkTag(int linkHandle, const char* tag);
const char* linkTag(int linkHandle);
void setLinkDir(int linkHandle, int dir);
int linkDir(int linkHandle);
void deleteLink(int linkHandle);
int linkObjectA(int linkHandle);
int linkObjectB(int linkHandle);
int objectLinks(int object, const char* tag, int* outHandles, int maxHandles);
int objectLinked(int object, const char* tag, int* outIds, int maxIds);
int objectLinkedOut(int object, const char* tag, int* outIds, int maxIds);
int objectLinkedIn(int object, const char* tag, int* outIds, int maxIds);
int objectLinkedFirst(int object, const char* tag);
int objectLinkedOutFirst(int object, const char* tag);
int objectLinkedInFirst(int object, const char* tag);
int findLinksByTag(const char* tag, int* linkHandles, int maxLinks);
} // namespace link
} // namespace gdk

namespace gdk {
namespace m3d {
/// What the .m3d file of a mesh has beside the shape. The counts are 0 for any
/// other mesh. The get functions return 0 where there is no such index, and the
/// names and pixels they give are there until the mesh is deleted or read again.
struct Texture
{
  const char* name;
  int width;
  int height;
  int channels;
  /// NULL if it could not be read
  const unsigned char* pixels;
};
struct Material
{
  const char* name;
  int propertyCount;
};
constexpr int PROPERTY_COLOR = 0;
constexpr int PROPERTY_FLOAT = 1;
constexpr int PROPERTY_INT = 2;
constexpr int PROPERTY_TEXTURE = 3;
struct Property
{
  /// as the file has it: Kd, Pr, map_Kd, ...
  const char* key;
  int kind;
  /// (PROPERTY_COLOR)
  Vec4 color;
  /// (PROPERTY_FLOAT, PROPERTY_INT)
  float number;
  /// (PROPERTY_TEXTURE) for getTexture; -1: not in the file
  int texture;
};

int textureCount(int mesh);
int getTexture(int mesh, int index, Texture& texture);
int materialCount(int mesh);
int getMaterial(int mesh, int index, Material& material);
int getMaterialProperty(int mesh, int material, int index, Property& property);
} // namespace m3d
} // namespace gdk

namespace gdk {
/// Materials: how a surface looks.
namespace material {
int loadMaterial(const char* name);
int createMaterial(const char* name);
void deleteMaterial(int material);
int materialExist(int material);
/// for the whole mesh
void setMeshMaterial(int mesh, int material);
/// a mesh can have several materials, each for a part of it (an m3d model: in
/// the order of m3d::getMaterial, and a last one if it has faces without any)
int meshMaterialCount(int mesh);
void setMeshMaterialAt(int mesh, int index, int material);
void setMaterialShader(int material, int shader);
void setMaterialFloat(int material, const char* uniform, float value);
void setMaterialTranslucent(int material, int translucent);
/// its shadow program needs its values and pictures too (leaves cut out of a
/// card by their alpha cast leaves' shadows, not the card's); off by default
void setMaterialShadowCutout(int material, int cutout);
void setMaterialPriority(int material, float priority);
int materialCount(void);
/// the handle at index: a position, 0 .. count - 1, not a handle; handles never
/// change, but deleting one can move another to a different position
int materialAt(int index);
const char* materialName(int material);
void setMaterialVec3(int material, const char* uniform, const Vec3& vec);
void setMaterialVec4(int material, const char* uniform, const Vec4& vec);
void setMaterialColor(int material, const Vec4& color);
} // namespace material
} // namespace gdk

namespace gdk {
/// Small math helpers on plain floats.
namespace math {
/// Angles are in radians, here and everywhere in the GDK. Multiply degrees by
/// DEG_TO_RAD for radians, radians by RAD_TO_DEG for degrees.
constexpr float DEG_TO_RAD = 3.14159265358979f / 180.0f;
constexpr float RAD_TO_DEG = 180.0f / 3.14159265358979f;
float sin(float angle);
float cos(float angle);
float tan(float angle);
float aSin(float value);
float aCos(float value);
float aTan(float value);
float aTanFull(float x, float y);
float sqrt(float value);
float abs(float value);
int rnd(int lo, int hi);
/// the angle brought into 0..2 pi
float wrapValue(float angle);
float newXValue(float angle, float radius, float center);
float newYValue(float angle, float radius, float center);
float newZValue(float angle, float radius, float center);
} // namespace math
} // namespace gdk

namespace gdk {
/// Meshes: making, loading and changing them.
namespace mesh {
int createMeshCube(float size);
int createMeshSphere(float size);
int createMeshBox(float width, float height, float depth);
/// Indexed triangle mesh from raw arrays (counter-clockwise front faces seen
/// from the normal side). normals and uvs may be NULL (flat up / zero).
/// Uses the default material until setMeshMaterial is called.
int createMeshTriangles(const Vec3* positions,
                        const Vec3* normals,
                        const Vec2* uvs,
                        int vertexCount,
                        const unsigned int* indices,
                        int indexCount);
/// Same, drawn only: it cannot be picked or given a mesh collider.
int createMeshTrianglesRenderOnly(const Vec3* positions,
                                  const Vec3* normals,
                                  const Vec2* uvs,
                                  int vertexCount,
                                  const unsigned int* indices,
                                  int indexCount);
/// New places and normals for a mesh made from arrays, as many as it has (its
/// triangles stay): for shapes that bend. 0 if the count differs. A mesh
/// collider does not follow.
int updateMeshVertices(int mesh, const Vec3* positions, const Vec3* normals, int vertexCount);
/// For a render only mesh that will not change: once it is on the graphics card
/// its arrays are let go (the box around it stays known). meshTriangles and
/// updateMeshVertices do not work on it any more, and when the last object with
/// it is destroyed it cannot be given to another.
void forgetMeshArrays(int mesh);
int loadMesh(const char* filename);
/// How the next models are read; NULL: back to the defaults.
void setM3dImportOptions(const m3d::ImportOptions* options);
void getM3dImportOptions(m3d::ImportOptions* out);
int loadMeshM3d(const char* filename);
void deleteMesh(int mesh);
int meshExist(int mesh);
int meshCount(void);
/// the handle at index: a position, 0 .. count - 1, not a handle; handles never
/// change, but deleting one can move another to a different position
int meshAt(int index);
const char* meshName(int mesh);
/// the mesh's own (unscaled) bounding box; 0 if it has no vertices
int meshBounds(int mesh, Vec3& boundsMin, Vec3& boundsMax);
/// how many vertices and triangle corners (indices) the mesh has; 0 if it has
/// no vertices
int meshTriangleCounts(int mesh, int* vertexCount, int* indexCount);
/// the mesh's own (unscaled) vertices (normals and first UV set alongside, made
/// up where it has none) and its triangles, every material's in turn, copied
/// into the arrays given: each as long as meshTriangleCounts says, or NULL if
/// not wanted; 0 if it has no vertices
int meshTriangles(int mesh, Vec3* positions, Vec3* normals, Vec2* uvs, unsigned int* indices);
} // namespace mesh
} // namespace gdk

namespace gdk {
/// Scene objects: making, finding, placing and changing them.
namespace object {
constexpr int MAX_OBJECT_ID = 20479;
constexpr int HIGHLIGHT_IDLE = 0;
constexpr int HIGHLIGHT_SELECTED = 1;
constexpr int HIGHLIGHT_FOCUSED = 2;
constexpr int HIGHLIGHT_HOVER = 3;

void makeObjectCube(int object, float size);
void makeObjectSphere(int object, float size);
void makeObjectBox(int object, float width, float height, float depth);
void loadObject(const char* filename, int object);
void deleteObject(int object);
int objectExist(int object);
void hideObject(int object);
void showObject(int object);
/// out of the view (culled, 1) or back in it (0), still casting its shadow:
/// unlike hideObject, which takes it out of the shadows too
void cullObject(int object, int culled);
/// whether it casts a shadow at all (on by default)
void setObjectCastShadows(int object, int castShadows);
void forceObjectDraw(int object);
void syncObjectDrawable(int object);
void createObject(int object, int mesh);
int objectIdValid(int object);
int allocObjectId(void);
int objectIsDynamic(int object);
void setObjectDynamic(int object);
void setObjectStatic(int object);
void moveObject(int object, float dist);
/// angles are in radians
void xRotateObject(int object, float angle);
void yRotateObject(int object, float angle);
void zRotateObject(int object, float angle);
int sceneRoot(void);
int objectChildCount(int object);
int objectChild(int object, int index);
int objectParent(int object);
int findObjectByPath(const char* path);
int findObjectByPathFrom(int object, const char* path);
int queryObjectsByName(const char* name, int* objectIds, int maxObjects);
/// Properties: values of your own on an object, saved in its object graph file or set here.
/// The read functions return def where the object has no such property (or one
/// of another type); a yes or no is the number 1 or 0.
int objectHasProp(int object, const char* key);
float objectProp(int object, const char* key, float def);
const char* objectPropText(int object, const char* key, const char* def);
Vec3 objectPropVec(int object, const char* key, const Vec3& def);
void setObjectProp(int object, const char* key, float value);
void setObjectPropText(int object, const char* key, const char* value);
void setObjectPropVec(int object, const char* key, const Vec3& value);
void deleteObjectProp(int object, const char* key);
/// All objects that have the property, or only those where it is this text
/// (value may be NULL).
int queryObjectsByProp(const char* key, const char* value, int* objectIds, int maxObjects);
int getObjectPath(int object, char* buffer, int bufferSize);
/// the position, turn and scale of the child count from its new parent
void setObjectParent(int child, int parent);
void setObjectHighlight(int object, int style);
/// The position is set from the parent and read in the world; the angles
/// (radians, turned about y, then x, then z) and the scale are from the parent
/// both ways.
void positionObject(int object, const Vec3& pos);
Vec3 objectPosition(int object);
void rotateObject(int object, const Vec3& euler);
Vec3 objectAngles(int object);
void scaleObject(int object, const Vec3& scale);
Vec3 objectScale(int object);
void setObjectQuaternion(int object, const Quat& q);
Quat objectQuaternion(int object);
} // namespace object
} // namespace gdk

namespace gdk {
/// Object graphs: groups of objects saved and loaded together.
namespace og {
int appendOg(const char* path);
void clearOg(int handle);
/// the object a spawned graph hangs from: move, turn or parent it to place the
/// whole graph. 0 for a handle that isn't a spawn. Clear it with clearOg.
int objectForOg(int handle);

/// To load an og over several frames.
int openOg(const char* path);
int readOg(int reader, int count);
int spawnOg(int reader);
void closeOg(int reader);
} // namespace og
} // namespace gdk

namespace gdk {
/// Objects that follow paths.
namespace path {
constexpr int PATH_FOLLOW_ONCE = 0;
constexpr int PATH_FOLLOW_LOOP = 1;
constexpr int PATH_FOLLOW_PINGPONG = 2;

/// moves the object along the spline of splineObject
void createPathFollower(int object, int splineObject);
void deletePathFollower(int object);
int pathFollowerExist(int object);
void setPathFollowerPath(int object, int splineObject);
int pathFollowerPath(int object);
void setPathFollowerActive(int object, int active);
int pathFollowerActive(int object);
void setPathFollowerSpeed(int object, float speed);
float pathFollowerSpeed(int object);
void setPathFollowerAccel(int object, float accel);
float pathFollowerAccel(int object);
void setPathFollowerDecel(int object, float decel);
float pathFollowerDecel(int object);
void setPathFollowerMode(int object, int mode);
int pathFollowerMode(int object);
void setPathFollowerDirection(int object, float direction);
float pathFollowerDirection(int object);
void setPathFollowerDistance(int object, float distance);
float pathFollowerDistance(int object);
} // namespace path
} // namespace gdk

namespace gdk {
/// Navigation meshes and finding paths on them.
namespace nav {
/// Where one can walk on the mesh of the object. "distance" below: how far away
/// from it a point may be.
void createNavMesh(int object);
void deleteNavMesh(int object);
int navMeshExist(int object);
/// the steepest ground it walks on, in radians; 30 degrees at first
void setNavMeshMaxSlope(int object, float angle);
float navMeshMaxSlope(int object);
/// of who walks on it, 0 at first
void setNavMeshRadius(int object, float radius);
float navMeshRadius(int object);
/// after the mesh was changed
void rebuildNavMesh(int object);
int closestNavPoint(int object, const Vec3& point, float distance, Vec3& found);

/// The number of points of the way, 0 when there is none. They are there until
/// the next call.
int findPath(int object, const Vec3& from, const Vec3& to, float distance);
Vec3 pathPoint(int index);

void drawNavMesh(int object);
} // namespace nav
} // namespace gdk

namespace gdk {
namespace physics {
constexpr int PHYS_BODY_GHOST = 0;
constexpr int PHYS_BODY_DYNAMIC = 1;
constexpr int PHYS_BODY_STATIC = 2;
constexpr int PHYS_BODY_KINEMATIC = 4;

void deletePhysicsBody(int object);
int objectHasPhysicsBody(int object);
void setPhysicsFilter(int object, int group, int mask);
void createPhysicsBody(int object, int bodyType, float mass);
void applyForce(int object, const Vec3& force);
void applyForceAtPoint(int object, const Vec3& force, const Vec3& worldPoint);
void setObjectShapeOffset(int object, const Vec3& localOffset);
void setGravity(const Vec3& gravity);
Vec3 gravity(void);
void syncObjectToPhysics(int object);
void syncPhysicsToObject(int object);
void setObjectVelocity(int object, const Vec3& velocity);
Vec3 objectVelocity(int object);
void setObjectAngularVelocity(int object, const Vec3& velocity);
Vec3 objectAngularVelocity(int object);
void setObjectDamping(int object, float linear, float angular);
void setObjectFixedRotation(int object, int on);
void setObjectAngularFactor(int object, const Vec3& factor);
void setObjectAllowSleep(int object, int allow);
void setObjectCollisionResponse(int object, int on);
void setObjectMass(int object, float mass);
float objectMass(int object);
void wakeObject(int object);
void sleepObject(int object);
int physicsStats(Stats* out);
float jointRestLength(int objectA, int objectB, const Vec3& pivotA, const Vec3& pivotB);
int createDistanceJoint(int objectA, int objectB, const Vec3& pivotA, const Vec3& pivotB, float distance, float stiffness);
int createSpringJoint(int objectA, int objectB, const Vec3& pivotA, const Vec3& pivotB, float restLength, float stiffness, float damping);
int createPointToPointJoint(int objectA, int objectB, const Vec3& pivotA, const Vec3& pivotB, float stiffness);
void deleteJoint(int joint);
int createPhysicsMaterial(const char* name);
void deletePhysicsMaterial(int material);
void setObjectPhysicsMaterial(int object, int material);
void addContactMaterial(int materialA, int materialB, float friction, float restitution);
} // namespace physics
} // namespace gdk

namespace gdk {
/// Render passes of the game's own.
namespace render {
/// The code of a pass of the game, for a pipeline file that has a pass with its
/// name (see the config's `pipeline`).
class Pass
{
public:
  virtual ~Pass() {}
  virtual void begin() {} // the renderer is there
  virtual void end() {}   // before it goes
  /// Its turn in the frame. With a shader in the file that one is drawn next, if
  /// this returns true.
  virtual bool run(float dt)
  {
    (void)dt;
    return true;
  }
  /// The shader is in use: setPassValue and setPassTexture are for here.
  virtual void bind() {}
};
/// Before initGDK. The pass stays yours and has to last until closeGDK.
void addPass(const char* name, Pass* pass);
void setPassValue(const char* uniform, int value);
void setPassValue(const char* uniform, float value);
void setPassValue(const char* uniform, const Vec3& value);
void setPassValue(const char* uniform, const Vec4& value);
void setPassTexture(const char* uniform, int texture);
/// Another value for a setting a pass has in the pipeline file. 0: there is none.
int setPassSetting(const char* pass, const char* name, float value);
int setPassSetting(const char* pass, const char* name, const float* values, int count);
} // namespace render
} // namespace gdk

namespace gdk {
/// Shaders of the game's own.
namespace shader {
constexpr int SHADER_VERTEX = 0;
constexpr int SHADER_FRAGMENT = 1;

int loadShaderCode(const char* key, const char* filepath, int shaderType);
int createShaderProgram(const char* name, int vertCode, int fragCode);
int createShader(const char* name, int renderProgram, int shadowProgram);
int loadShader(const char* name);
int shaderExist(int shader);
int shaderCount(void);
/// the handle at index: a position, 0 .. count - 1, not a handle; handles never
/// change, but deleting one can move another to a different position
int shaderAt(int index);
const char* shaderName(int shader);
int shaderProgramCount(void);
/// the handle at index: a position, 0 .. count - 1, not a handle; handles never
/// change, but deleting one can move another to a different position
int shaderProgramAt(int index);
const char* shaderProgramName(int program);
int shaderCodeCount(void);
/// the handle at index: a position, 0 .. count - 1, not a handle; handles never
/// change, but deleting one can move another to a different position
int shaderCodeAt(int index);
const char* shaderCodeName(int code);
} // namespace shader
} // namespace gdk

namespace gdk {
/// Sounds and music from ogg and mp3 files, mixed and played on the default
/// audio device. The device opens when the first sound plays.
namespace sound {
/// Plays a sound file: ogg or mp3, its path as given or under the data folder.
/// `volume` 0..1; `loop` 1: it starts over at its end until stopped.
/// The sound's handle, or 0 when it can't play (no file, not ogg or mp3, all
/// channels busy, no audio device).
int playSound(const char* file, float volume = 1.0f, int loop = 0);
/// The same for music: it has its own master volume.
int playMusic(const char* file, float volume = 1.0f, int loop = 1);
/// Stops it at once, or fading out over `fadeSeconds`.
void stopSound(int sound, float fadeSeconds = 0.0f);
void stopAllSounds(void);
/// Its volume, 0..1: at once, or fading to it over `seconds`.
void setSoundVolume(int sound, float volume, float seconds = 0.0f);
float soundVolume(int sound);
/// Above 1 faster and higher, below 1 slower and lower (0..4).
void setSoundPitch(int sound, float pitch);
/// 1: holds it where it is; 0: it goes on from there.
void pauseSound(int sound, int paused);
/// 1 while it plays, paused too; 0 once it ended or was stopped.
int isSoundPlaying(int sound);
/// The master volumes, 0..1: of all sounds, and of all music.
void setMasterSoundVolume(float volume);
void setMasterMusicVolume(float volume);
float masterSoundVolume(void);
float masterMusicVolume(void);
/// How many sounds play at once now, and at most.
int soundChannelsInUse(void);
int soundChannelsMax(void);
/// 1 once the audio device is open.
int hasSoundDevice(void);
} // namespace sound
} // namespace gdk

namespace gdk {
namespace spline {
constexpr int SPLINE_CATMULL = 0;
constexpr int SPLINE_BSPLINE = 1;
constexpr int SPLINE_BEZIER = 2;
constexpr int SPLINE_LINEAR = 3;

void createSpline(int object);
void deleteSpline(int object);
int splinePointCount(int object);
int addSplinePoint(int object, const Vec3& pos);
void setSplinePoint(int object, int index, const Vec3& pos);
/// all of the spline's points at once, its samples worked out once (adding
/// or setting them one by one works them out again each time)
void setSplinePoints(int object, const Vec3* positions, int count);
Vec3 splineEvaluate(int object, float t);
int splineEvaluateSample(int object, float t, Sample& sample);
/// at a distance from the start, measured along the curve
int splineEvaluateAt(int object, float distance, Sample& sample);
Vec3 splineTangent(int object, float t);
float splineProject(int object, const Vec3& point);
float splineTravel(int object, float startT, float distance);
Vec3 splinePointPosition(int object, int index);
float splineLength(int object);
void rebuildSpline(int object);
void setSplineCurveType(int object, int curveType);
void setSplineClosed(int object, int closed);
/// samples cached per segment between two points (10 by default); evaluating
/// goes straight between them, so a long smooth curve wants many
void setSplineSampleRate(int object, int samplesPerSegment);
/// Catmull-Rom knot spacing: 0 uniform (the default), 0.5 centripetal (no
/// loops or overshoot between unevenly spaced points), 1 chordal
void setSplineKnotParam(int object, float alpha);
int splineClosed(int object);
} // namespace spline
} // namespace gdk

namespace gdk {
/// Textures and pictures.
namespace texture {
int textureCount(void);
/// the handle at index: a position, 0 .. count - 1, not a handle; handles never
/// change, but deleting one can move another to a different position
int textureAt(int index);
const char* textureName(int texture);
int findTexture(const char* name);
int loadTexture(const char* filename);
int createTextureFromPixels(const char* name, int width, int height, int channels, const unsigned char* pixels);
int createTextureFromM3d(int mesh, int m3dTextureIndex);
/// Deleting a texture leaves the other textures their handles.
void deleteTexture(int texture);
/// new pixels for a texture made by createTextureFromPixels, same size and
/// channels (no store change, so materials keep it); 0 if the size differs
int updateTexturePixels(int texture, int width, int height, const unsigned char* pixels);
/// the same for a part of it, width x height from x, y; 0 if it doesn't fit
int updateTextureArea(int texture, int x, int y, int width, int height, const unsigned char* pixels);
int textureExist(int texture);
void setMaterialTexture(int material, const char* uniform, int texture, int unit);
} // namespace texture
} // namespace gdk

namespace gdk {
/// Drawing the game's own user interface, in gdk::LoopDelegate::drawUI.
/// The user interface: panels, text and images drawn over the scene.
namespace ui {
/// Where text sits in its box.
constexpr int UI_ALIGN_LEFT = 0;
constexpr int UI_ALIGN_CENTER = 1;
constexpr int UI_ALIGN_RIGHT = 2;

/// The screen's size, in the units the UI is drawn in: pixels, from the top left.
float screenWidth(void);
float screenHeight(void);
/// How tall a line of text of that font height is, from one line to the next.
float textLineHeight(int fontH);

/// What draws the user interface. The GDK gives it to your drawUI, the moment of
/// the frame when the UI is drawn; it can't be made or copied, so the UI can't be
/// drawn at another moment.
class Painter
{
public:
  /// Where 0, 0 is on the screen for what is drawn from now on: a part of the
  /// screen with its own interface, as in split screen. Set it back to 0, 0 after.
  void setOrigin(float x, float y);
  /// The colour of the text drawn from now on, and of the panels.
  void setTextColor(float r, float g, float b, float a);
  void setPanelColor(float r, float g, float b, float a);
  /// A filled rectangle; x, y is its top left corner.
  void panel(float x, float y, float w, float h);
  /// Text in a box boxW wide, aligned in it; fontH is the font's height.
  void text(float x, float y, float boxW, int align, int fontH, const char* text);
  /// A thin line, w long.
  void line(float x, float y, float w);
  /// A texture (a gdk::texture handle) drawn in a rectangle, its alpha blended;
  /// nothing for an unknown handle.
  void image(int texture, float x, float y, float w, float h);

private:
  Painter() {}
  Painter(const Painter&) = delete;
  Painter& operator=(const Painter&) = delete;
  friend struct PainterAccess;
};
} // namespace ui
} // namespace gdk

namespace gdk {
/// Rooms and portals: what can be seen from where.
namespace visibility {
void deleteVisibilityRoom(int areaId);
void linkVisibilityRooms(int areaA, int areaB);
void unlinkVisibilityRooms(int areaA, int areaB);
int visibilityRoomCount(void);
void updateVisibility(void);
int isVisibilityRoomActive(int areaId);
int createVisibilityRoom(const char* name, const Vec3& boxMin, const Vec3& boxMax);
void setVisibilityRoomBounds(int areaId, const Vec3& boxMin, const Vec3& boxMax);
void setVisibilityRoomName(int areaId, const char* name);
int findVisibilityRoomAt(const Vec3& point);
} // namespace visibility
} // namespace gdk

namespace gdk {
int initGDK(int width, int height, const char* title);
int initGDKConfig(const Config* config);
void closeGDK(void);
/// Writes the log also into this file, from the folder the game is started in, made
/// anew; NULL or "" stops writing into a file. 0 if the file can't be made.
int setLogFile(const char* path);
/// Your game's code for one frame; dt is the frame's time, in seconds.
typedef void (*UpdateFunction)(float dt);
/// Your game's user interface for one frame, drawn with ui over the scene.
typedef void (*DrawUIFunction)(gdk::ui::Painter& ui);
/// Runs the game, frame after frame, calling update in each one, right after the
/// keys and the mouse are read, and drawUI once the scene is drawn (none if
/// NULL). Returns 1 when stopGDK ended it, 0 when the window was closed.
int runGDK(UpdateFunction update, DrawUIFunction drawUI = nullptr);
/// The same with a delegate: its update, and its other moments.
int runGDK(gdk::LoopDelegate* delegate);
/// Ends runGDK once the frame it is in is done.
void stopGDK(void);

void clearGpuPickViewport(void);
int gpuPickObject(float screenX, float screenY);
int gpuPickObjectsInRect(float screenL, float screenT, float screenR, float screenB, int* outIds, int maxIds);
int gpuPickWorldPos(float screenX, float screenY, Vec3& outPos);
void pointCamera(const Vec3& target);
void positionCamera(const Vec3& pos);
unsigned int screenColorTextureId(void);
void screenColorTextureSize(int* width, int* height);
void setGpuPickViewport(float x, float y, float w, float h);
void setPresentToDisplay(int enabled);
/// fullscreen at the desktop's resolution (1), or back to the window (0)
void setFullscreen(int fullscreen);
void updateGpuPick(void);
} // namespace gdk

namespace gdk {
/// Keyboard, mouse and game pads.
namespace input {
enum Key
{
  KEY_NONE,

  /// special
  KEY_UP,
  KEY_DOWN,
  KEY_LEFT,
  KEY_RIGHT,

  KEY_ENTER,
  KEY_SPACE,

  KEY_SHIFT,
  KEY_CTRL,
  KEY_ALT,
  KEY_TAB,

  KEY_ESCAPE,
  KEY_DELETE,

  /// symbolic
  KEY_0,
  KEY_1,
  KEY_2,
  KEY_3,
  KEY_4,
  KEY_5,
  KEY_6,
  KEY_7,
  KEY_8,
  KEY_9,

  KEY_KP_0,
  KEY_KP_1,
  KEY_KP_2,
  KEY_KP_3,
  KEY_KP_4,
  KEY_KP_5,
  KEY_KP_6,
  KEY_KP_7,
  KEY_KP_8,
  KEY_KP_9,

  KEY_A,
  KEY_B,
  KEY_C,
  KEY_D,
  KEY_E,
  KEY_F,
  KEY_G,
  KEY_H,
  KEY_I,
  KEY_J,
  KEY_K,
  KEY_L,
  KEY_M,
  KEY_N,
  KEY_O,
  KEY_P,
  KEY_Q,
  KEY_R,
  KEY_S,
  KEY_T,
  KEY_U,
  KEY_V,
  KEY_W,
  KEY_X,
  KEY_Y,
  KEY_Z,

  /// function
  KEY_F1,
  KEY_F2,
  KEY_F3,
  KEY_F4,
  KEY_F5,
  KEY_F6,
  KEY_F7,
  KEY_F8,
  KEY_F9,

  KEY_SIZE
};

enum MouseButton
{
  BUTTON_LEFT = 0,
  BUTTON_MIDDLE = 1,
  BUTTON_RIGHT = 2,
  BUTTON_SIZE = 3,
};

/// the controllers plugged in, each at a place from 0 to PAD_MAX - 1. One the
/// engine knows (padIsStandard) has the axes and buttons below; a wheel or a
/// joystick has its own numbers, its hats' directions after its buttons (up,
/// right, down, left of each)
enum
{
  PAD_MAX = 4,
  PAD_AXES_MOST = 12,
  PAD_BUTTONS_MOST = 64
};

enum PadAxis
{
  /// -1 left .. 1 right
  PAD_LEFT_X = 0,
  /// -1 up .. 1 down
  PAD_LEFT_Y = 1,
  PAD_RIGHT_X = 2,
  PAD_RIGHT_Y = 3,
  /// 0 .. 1
  PAD_LEFT_TRIGGER = 4,
  PAD_RIGHT_TRIGGER = 5
};

enum PadButton
{
  PAD_A = 0,
  PAD_B = 1,
  PAD_X = 2,
  PAD_Y = 3,
  PAD_BACK = 4,
  PAD_GUIDE = 5,
  PAD_START = 6,
  PAD_LEFT_STICK = 7,
  PAD_RIGHT_STICK = 8,
  PAD_LEFT_SHOULDER = 9,
  PAD_RIGHT_SHOULDER = 10,
  PAD_UP = 11,
  PAD_DOWN = 12,
  PAD_LEFT = 13,
  PAD_RIGHT = 14
};

int padConnected(int pad);
const char* padName(int pad);
/// the kind of device: to keep its settings by
const char* padId(int pad);
int padIsStandard(int pad);
int padAxisCount(int pad);
/// 0 until it has told where it is
int padAxisKnown(int pad, int axis);
float padAxis(int pad, int axis);
int padButtonCount(int pad);
int padButtonDown(int pad, int button);
/// 0: it can't
int padRumble(int pad, float low, float high, float seconds);

/// The fingers on a touch screen, each at a place from 0 to TOUCH_MAX - 1 that it
/// keeps until it is lifted. The first one moves the mouse too.
enum
{
  TOUCH_MAX = 10
};
/// 1 on a phone or a tablet: show buttons to touch
int hasTouchScreen(void);
int touchDown(int touch);
/// where it is, as the mouse is told
int touchX(int touch);
int touchY(int touch);

int keyDown(Key key);
int mouseX(void);
int mouseY(void);
int mouseButtonDown(MouseButton button);
int mouseWheelX(void);
int mouseWheelY(void);
} // namespace input
} // namespace gdk

#endif

#endif
