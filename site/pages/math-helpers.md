# Math helpers

All trig functions use **degrees**.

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
