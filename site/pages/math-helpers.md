# Math helpers

Angles are in **radians**, here and everywhere in the GDK, the same as C's own `sinf`, `cosf` and `atan2f`. To write an angle in degrees, or show one:

| Constant | Description |
|----------|-------------|
| `gdk::math::DEG_TO_RAD` | Multiply degrees by it to get radians: `90.0f * gdk::math::DEG_TO_RAD` is π / 2. |
| `gdk::math::RAD_TO_DEG` | Multiply radians by it to get degrees: `atan2f(y, x) * gdk::math::RAD_TO_DEG`. |

```cpp
gdk::object::zRotateObject(ship, 90.0f * gdk::math::DEG_TO_RAD); // a quarter turn
const float heading = gdk::math::aTanFull(dx, dy) * gdk::math::RAD_TO_DEG; // in degrees
```

| Function | Description |
|----------|-------------|
| `float gdk::math::sin(float angle)` | Sine. |
| `float gdk::math::cos(float angle)` | Cosine. |
| `float gdk::math::tan(float angle)` | Tangent. |
| `float gdk::math::aSin(float value)` | Arc sine, in radians. |
| `float gdk::math::aCos(float value)` | Arc cosine, in radians. |
| `float gdk::math::aTan(float value)` | Arc tangent, in radians. |
| `float gdk::math::aTanFull(float x, float y)` | `atan2(y, x)`, in radians. |
| `float gdk::math::sqrt(float value)` | Square root. |
| `float gdk::math::abs(float value)` | Absolute value. |
| `int gdk::math::rnd(int lo, int hi)` | Random integer in `[lo, hi]` inclusive. |
| `float gdk::math::wrapValue(float angle)` | Wrap angle to `[0, 2π)`. |
| `float gdk::math::newXValue(float angle, float radius, float center)` | `center + radius * cos(angle)`. |
| `float gdk::math::newYValue(float angle, float radius, float center)` | `center + radius * sin(angle)`. |
| `float gdk::math::newZValue(float angle, float radius, float center)` | `center + radius * sin(angle)` (polar Z helper). |
