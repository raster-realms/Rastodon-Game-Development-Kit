#ifndef GDK_ENGINE_TYPES_H_
#define GDK_ENGINE_TYPES_H_

// Private, not for games outside this repository: the GDK's types (gdk_types.h)
// turn into the engine's math and back, for gdk_core and our own games and
// tools. CMake names it as their GDK_USER_CONFIG.

#include <engine/math/vec2.h>
#include <engine/math/vec3.h>
#include <engine/math/vec4.h>
#include <engine/math/quat.h>
#include <engine/math/mat3.h>
#include <engine/math/basis.h>

// Besides the conversions, our own code (until it moves to the GDK's types, see
// design/tasks/gdk_c_api_plan.md) does the engine's math straight on what the
// GDK gives: the operators and functions it uses are passed on here, and from()
// gives an array of the engine's as the GDK's (the same floats in the same order).

#define GDK_VEC2_EXTRA                                                                                       \
  Vec2(const ::math::vec2& v) : x(v.x), y(v.y) {}                                                            \
  operator ::math::vec2() const { return ::math::vec2(x, y); }                                               \
  static const Vec2* from(const ::math::vec2* v) { return reinterpret_cast<const Vec2*>(v); }                \
  static Vec2* from(::math::vec2* v) { return reinterpret_cast<Vec2*>(v); }

#define GDK_VEC3_EXTRA                                                                                       \
  Vec3(const ::math::vec3& v) : x(v.x), y(v.y), z(v.z) {}                                                    \
  operator ::math::vec3() const { return ::math::vec3(x, y, z); }                                            \
  static const Vec3* from(const ::math::vec3* v) { return reinterpret_cast<const Vec3*>(v); }                \
  static Vec3* from(::math::vec3* v) { return reinterpret_cast<Vec3*>(v); }                                  \
  ::math::vec3 e() const { return ::math::vec3(x, y, z); }                                                   \
  ::math::vec3 operator+(const ::math::vec3& o) const { return e() + o; }                                    \
  ::math::vec3 operator-(const ::math::vec3& o) const { return e() - o; }                                    \
  ::math::vec3 operator-() const { return -e(); }                                                            \
  ::math::vec3 operator*(float s) const { return e() * s; }                                                  \
  ::math::vec3 operator/(float s) const { return e() / s; }                                                  \
  float length() const { return e().length(); }                                                              \
  float length2() const { return e().length2(); }                                                            \
  ::math::vec3 normal() const { return e().normal(); }                                                       \
  float dot(const ::math::vec3& o) const { return e().dot(o); }                                              \
  ::math::vec3 cross(const ::math::vec3& o) const { return e().cross(o); }

#define GDK_VEC4_EXTRA                                                                                       \
  Vec4(const ::math::vec4& v) : x(v.x), y(v.y), z(v.z), w(v.w) {}                                            \
  operator ::math::vec4() const { return ::math::vec4(x, y, z, w); }

#define GDK_QUAT_EXTRA                                                                                       \
  Quat(const ::math::quat& q) : x(q.x), y(q.y), z(q.z), w(q.w) {}                                            \
  operator ::math::quat() const { return ::math::quat(x, y, z, w); }                                         \
  ::math::quat e() const { return ::math::quat(x, y, z, w); }                                                \
  ::math::vec3 operator*(const ::math::vec3& v) const { return e() * v; }                                    \
  ::math::quat operator*(const ::math::quat& q) const { return e() * q; }

#define GDK_BASIS_EXTRA                                                                                      \
  Basis(const ::math::basis& b) : pos(b.pos()), rot(b.rot()), scale(b.scale().getScale()) {}                 \
  operator ::math::basis() const { return ::math::basis(pos, rot, ::math::mat3(::math::vec3(scale))); }

#endif
