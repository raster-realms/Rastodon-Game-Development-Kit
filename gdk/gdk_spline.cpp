#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/geom/spline/spline_ctl.h>
#include <engine/geom/spline/spline_types.h>
#include <engine/math/functions.h>

static ::geom::spline::spline_ctl*
spline_for(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return NULL;
  }
  return obj->spline().ref();
}

static ::geom::spline::CurveType
curve_type_from_db(int curveType)
{
  switch (curveType) {
    case gdk::spline::SPLINE_BSPLINE:
      return ::geom::spline::CurveType::B_SPLINE;
    case gdk::spline::SPLINE_BEZIER:
      return ::geom::spline::CurveType::BEZIER;
    case gdk::spline::SPLINE_LINEAR:
      return ::geom::spline::CurveType::LINEAR;
    case gdk::spline::SPLINE_CATMULL:
    default:
      return ::geom::spline::CurveType::CATMULL_ROM;
  }
}

void
gdk::spline::createSpline(int object)
{
  gdk_rt::ensure_runtime();
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return;
  }
  if (obj->spline().ref() != NULL) {
    return;
  }
  obj->set(::geom::spline::spline_ctl::create_default(), true, false);
}

void
gdk::spline::deleteSpline(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL || obj->spline().ref() == NULL) {
    return;
  }
  // (hard: gone, not just detached, so a createSpline after it starts a new
  // one instead of keeping the old points)
  obj->unset(::data::component_type::COMP_SPLINE, true);
}

int
gdk::spline::splinePointCount(int object)
{
  ::geom::spline::spline_ctl* ctl = spline_for(object);
  if (ctl == NULL) {
    return 0;
  }
  return ctl->computer.curve.points.size();
}

int
gdk::spline::addSplinePoint(int object, const gdk::Vec3& pos)
{
  ::geom::spline::spline_ctl* ctl = spline_for(object);
  if (ctl == NULL) {
    return -1;
  }
  const ::geom::spline::spline_point point(pos);
  const int index = ctl->computer.curve.points.size();
  ctl->computer.insert_point(index, point, true);
  return index;
}

void
gdk::spline::setSplinePoint(int object, int index, const gdk::Vec3& pos)
{
  ::geom::spline::spline_ctl* ctl = spline_for(object);
  if (ctl == NULL || index < 0 ||
      index >= ctl->computer.curve.points.size()) {
    return;
  }
  ::geom::spline::spline_point point(pos);
  ctl->computer.set_point(index, point, true);
}

gdk::Vec3
gdk::spline::splineEvaluate(int object, float t)
{
  gdk::spline::Sample sample;
  if (!gdk::spline::splineEvaluateSample(object, t, sample)) {
    return cVEC_ZERO;
  }
  return sample.position;
}

int
gdk::spline::splineEvaluateSample(int object, float t, gdk::spline::Sample& sample)
{
  ::geom::spline::spline_ctl* ctl = spline_for(object);
  if (ctl == NULL) {
    return 0;
  }
  ctl->sync_transform();
  const double percent = ::math::clamp((double)t, 0.0, 1.0);
  const ::geom::spline::spline_sample splineSample =
    ctl->computer.evaluate(percent);
  sample.position = splineSample.position;
  sample.forward = splineSample.forward;
  sample.up = splineSample.up;
  return 1;
}

int
gdk::spline::splineEvaluateAt(int object, float distance, gdk::spline::Sample& sample)
{
  return gdk::spline::splineEvaluateSample(
    object, gdk::spline::splineTravel(object, 0.0f, distance), sample);
}

gdk::Vec3
gdk::spline::splineTangent(int object, float t)
{
  gdk::spline::Sample sample;
  if (!gdk::spline::splineEvaluateSample(object, t, sample)) {
    return cVEC_ZERO;
  }
  return sample.forward;
}

float
gdk::spline::splineProject(int object, const gdk::Vec3& point)
{
  ::geom::spline::spline_ctl* ctl = spline_for(object);
  if (ctl == NULL) {
    return 0.0f;
  }
  ctl->sync_transform();
  return (float)ctl->computer.project(point);
}

float
gdk::spline::splineTravel(int object, float startT, float distance)
{
  ::geom::spline::spline_ctl* ctl = spline_for(object);
  if (ctl == NULL) {
    return startT;
  }
  ctl->sync_transform();
  return (float)ctl->computer.travel(::math::clamp((double)startT, 0.0, 1.0),
                                     distance);
}

void
gdk::spline::setSplinePoints(int object, const gdk::Vec3* positions, int count)
{
  ::geom::spline::spline_ctl* ctl = spline_for(object);
  if (ctl == NULL || positions == NULL || count < 0) {
    return;
  }
  ::structs::list<::geom::spline::spline_point> points;
  for (int i = 0; i < count; ++i) {
    points.push_back(::geom::spline::spline_point(positions[i]));
  }
  ctl->computer.set_points(points, true);
}

gdk::Vec3
gdk::spline::splinePointPosition(int object, int index)
{
  ::geom::spline::spline_ctl* ctl = spline_for(object);
  if (ctl == NULL || index < 0 ||
      index >= ctl->computer.curve.points.size()) {
    return cVEC_ZERO;
  }
  ctl->sync_transform();
  ::structs::list<::geom::spline::spline_point> worldPoints;
  ctl->computer.get_world_points(worldPoints);
  if (index >= worldPoints.size()) {
    return cVEC_ZERO;
  }
  return worldPoints[index].position;
}

float
gdk::spline::splineLength(int object)
{
  ::geom::spline::spline_ctl* ctl = spline_for(object);
  if (ctl == NULL) {
    return 0.0f;
  }
  ctl->sync_transform();
  return ctl->computer.calculate_length();
}

void
gdk::spline::rebuildSpline(int object)
{
  ::geom::spline::spline_ctl* ctl = spline_for(object);
  if (ctl == NULL) {
    return;
  }
  ctl->rebuild();
}

void
gdk::spline::setSplineCurveType(int object, int curveType)
{
  ::geom::spline::spline_ctl* ctl = spline_for(object);
  if (ctl == NULL) {
    return;
  }
  ctl->computer.curve.type = curve_type_from_db(curveType);
  ctl->computer.is_dirty = true;
  ctl->rebuild();
}

void
gdk::spline::setSplineKnotParam(int object, float alpha)
{
  ::geom::spline::spline_ctl* ctl = spline_for(object);
  if (ctl == NULL) {
    return;
  }
  ctl->computer.curve.knot_parametrization = alpha;
  ctl->computer.is_dirty = true;
  ctl->rebuild();
}

void
gdk::spline::setSplineSampleRate(int object, int samplesPerSegment)
{
  ::geom::spline::spline_ctl* ctl = spline_for(object);
  if (ctl == NULL || samplesPerSegment < 2) {
    return;
  }
  ctl->computer.curve.sample_rate = samplesPerSegment;
  ctl->computer.is_dirty = true;
  ctl->rebuild();
}

void
gdk::spline::setSplineClosed(int object, int closed)
{
  ::geom::spline::spline_ctl* ctl = spline_for(object);
  if (ctl == NULL) {
    return;
  }
  ctl->computer.curve.closed = closed != 0;
  ctl->computer.is_dirty = true;
  ctl->rebuild();
}

int
gdk::spline::splineClosed(int object)
{
  ::geom::spline::spline_ctl* ctl = spline_for(object);
  if (ctl == NULL) {
    return 0;
  }
  return ctl->computer.curve.closed ? 1 : 0;
}
