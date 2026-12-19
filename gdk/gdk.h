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

/// Drawing the game's own user interface.
namespace ui {
typedef int (*DrawFn)(void);
} // namespace ui

} // namespace gdk
#endif

#endif
