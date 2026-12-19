# Math helpers

All trig functions use **degrees**.

C's own `sinf`, `cosf`, `atan2f` and the like use radians. To go between the two:

| Constant | Description |
|----------|-------------|
| `gdk::math::DEG_TO_RAD` | Multiply degrees by it to get radians: `90.0f * gdk::math::DEG_TO_RAD` is π / 2. |
| `gdk::math::RAD_TO_DEG` | Multiply radians by it to get degrees: `atan2f(y, x) * gdk::math::RAD_TO_DEG`. |

```cpp
const float turn = sinf(angle * gdk::math::DEG_TO_RAD); // the same as gdk::math::sin(angle)
gdk::object::zRotateObject(ship, atan2f(dy, dx) * gdk::math::RAD_TO_DEG);
```

| Function | Description |
|----------|-------------|
| `float gdk::math::sin(float angle)` | Sine. |
| `float gdk::math::cos(float angle)` | Cosine. |
| `float gdk::math::tan(float angle)` | Tangent. |
| `float gdk::math::aSin(float value)` | Arc sine, result in degrees. |
| `float gdk::math::aCos(float value)` | Arc cosine, result in degrees. |
| `float gdk::math::aTan(float value)` | Arc tangent, result in degrees. |
| `float gdk::math::aTanFull(float x, float y)` | `atan2(y, x)` in degrees. |
| `float gdk::math::sqrt(float value)` | Square root. |
| `float gdk::math::abs(float value)` | Absolute value. |
| `int gdk::math::rnd(int lo, int hi)` | Random integer in `[lo, hi]` inclusive. |
| `float gdk::math::wrapValue(float angle)` | Wrap angle to `[0, 360)`. |
| `float gdk::math::newXValue(float angle, float radius, float center)` | `center + radius * cos(angle)`. |
| `float gdk::math::newYValue(float angle, float radius, float center)` | `center + radius * sin(angle)`. |
| `float gdk::math::newZValue(float angle, float radius, float center)` | `center + radius * sin(angle)` (polar Z helper). |
