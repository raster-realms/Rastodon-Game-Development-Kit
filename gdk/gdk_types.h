#ifndef GDK_TYPES_H_
#define GDK_TYPES_H_

// Conversions to your own math: see GDK_USER_CONFIG on the manual's Types page.

#ifdef __cplusplus

#ifdef GDK_USER_CONFIG
#include GDK_USER_CONFIG
#endif

#ifndef GDK_VEC2_EXTRA
#define GDK_VEC2_EXTRA
#endif
#ifndef GDK_VEC3_EXTRA
#define GDK_VEC3_EXTRA
#endif
#ifndef GDK_VEC4_EXTRA
#define GDK_VEC4_EXTRA
#endif
#ifndef GDK_QUAT_EXTRA
#define GDK_QUAT_EXTRA
#endif
#ifndef GDK_BASIS_EXTRA
#define GDK_BASIS_EXTRA
#endif

namespace gdk {

/// Two floats: a point on the screen, a texture coordinate.
struct Vec2
{
  float x, y;

  Vec2() : x(0.0f), y(0.0f) {}
  Vec2(float x_, float y_) : x(x_), y(y_) {}
  GDK_VEC2_EXTRA
};

/// Three floats: a position, direction or size in the world.
struct Vec3
{
  float x, y, z;

  Vec3() : x(0.0f), y(0.0f), z(0.0f) {}
  Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
  GDK_VEC3_EXTRA
};

/// Four floats; a colour is red, green, blue, alpha.
struct Vec4
{
  float x, y, z, w;

  Vec4() : x(0.0f), y(0.0f), z(0.0f), w(0.0f) {}
  Vec4(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
  GDK_VEC4_EXTRA
};

/// A rotation; 0, 0, 0, 1 is none.
struct Quat
{
  float x, y, z, w;

  Quat() : x(0.0f), y(0.0f), z(0.0f), w(1.0f) {}
  Quat(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
  GDK_QUAT_EXTRA
};

/// A position, rotation and scale together.
struct Basis
{
  Vec3 pos;
  Quat rot;
  Vec3 scale;

  Basis() : scale(1.0f, 1.0f, 1.0f) {}
  Basis(const Vec3& pos_, const Quat& rot_ = Quat(), const Vec3& scale_ = Vec3(1.0f, 1.0f, 1.0f))
    : pos(pos_), rot(rot_), scale(scale_)
  {
  }
  GDK_BASIS_EXTRA
};

} // namespace gdk

#endif

#endif
