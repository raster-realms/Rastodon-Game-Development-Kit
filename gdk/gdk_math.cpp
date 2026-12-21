#include "./gdk.h"

#include <engine/math/functions.h>

#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

float
gdk::math::sin(float angle)
{
  return ::sinf(angle);
}

float
gdk::math::cos(float angle)
{
  return ::cosf(angle);
}

float
gdk::math::tan(float angle)
{
  const float c = ::cosf(angle);
  if (fabsf(c) < 1e-8f) {
    return 0.0f;
  }
  return ::sinf(angle) / c;
}

float
gdk::math::aSin(float value)
{
  return asinf(value);
}

float
gdk::math::aCos(float value)
{
  return acosf(value);
}

float
gdk::math::aTan(float value)
{
  return atanf(value);
}

float
gdk::math::aTanFull(float x, float y)
{
  return atan2f(y, x);
}

float
gdk::math::sqrt(float value)
{
  return sqrtf(value);
}

float
gdk::math::abs(float value)
{
  return fabsf(value);
}

int
gdk::math::rnd(int lo, int hi)
{
  if (hi < lo) {
    const int tmp = lo;
    lo = hi;
    hi = tmp;
  }
  const int span = hi - lo + 1;
  if (span <= 1) {
    return lo;
  }
  return lo + (int)(::math::randf() * (float)span);
}

float
gdk::math::wrapValue(float angle)
{
  const float full = (float)(2.0 * M_PI);
  while (angle < 0.0f) {
    angle += full;
  }
  while (angle >= full) {
    angle -= full;
  }
  return angle;
}

float
gdk::math::newXValue(float angle, float radius, float center)
{
  return center + radius * gdk::math::cos(angle);
}

float
gdk::math::newYValue(float angle, float radius, float center)
{
  return center + radius * gdk::math::sin(angle);
}

float
gdk::math::newZValue(float angle, float radius, float center)
{
  return center + radius * gdk::math::sin(angle);
}