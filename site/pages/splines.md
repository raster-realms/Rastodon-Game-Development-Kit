# Splines

A spline curve belongs to an object, and moves with it. Parameter `t` is normalized in `[0, 1]` along the curve.

| Constant | Curve type |
|----------|------------|
| `gdk::spline::SPLINE_CATMULL` | Catmull-Rom |
| `gdk::spline::SPLINE_BSPLINE` | B-spline |
| `gdk::spline::SPLINE_BEZIER` | Bezier |
| `gdk::spline::SPLINE_LINEAR` | Linear |

| Function | Description |
|----------|-------------|
| `void gdk::spline::createSpline(int object)` | Add spline component. |
| `void gdk::spline::deleteSpline(int object)` | Remove spline component. |
| `int gdk::spline::splinePointCount(int object)` | Number of control points. |
| `int gdk::spline::addSplinePoint(int object, const gdk::Vec3& pos)` | Append control point. Returns index or `-1`. |
| `void gdk::spline::setSplinePoint(int object, int index, const gdk::Vec3& pos)` | Move control point. |
| `gdk::Vec3 gdk::spline::splineEvaluate(int object, float t)` | Position at `t`. |
| `int gdk::spline::splineEvaluateSample(int object, float t, gdk::spline::Sample& sample)` | Position, forward, and up at `t`. Returns `1` on success. |
| `int gdk::spline::splineEvaluateAt(int object, float distance, gdk::spline::Sample& sample)` | The same at a distance from the start, measured along the curve. |
| `gdk::Vec3 gdk::spline::splineTangent(int object, float t)` | Unit tangent at `t`. |
| `float gdk::spline::splineProject(int object, const gdk::Vec3& point)` | Closest `t` to world point. |
| `float gdk::spline::splineTravel(int object, float startT, float distance)` | Advance `startT` by arc length `distance`. |
| `gdk::Vec3 gdk::spline::splinePointPosition(int object, int index)` | World position of control point. |
| `float gdk::spline::splineLength(int object)` | Total arc length. |
| `void gdk::spline::rebuildSpline(int object)` | Rebuild curve after edits. |
| `void gdk::spline::setSplineCurveType(int object, int curveType)` | Set curve type (`DB_SPLINE_*`). |
| `void gdk::spline::setSplineClosed(int object, int closed)` | Open (`0`) or closed (`1`) loop. |
| `int gdk::spline::splineClosed(int object)` | Returns `1` if closed. |

`gdk::spline::Sample` fields: `position`, `forward`, `up`.
