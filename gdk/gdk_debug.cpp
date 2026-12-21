#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/math/basis.h>
#include <engine/scene/visual/debug/functions.h>
#include <engine/settings.h>

void
gdk::debug::statsOn(void)
{
#ifdef ENV_HAS_PROFILING
  if (!profiling::enabled) {
    profiling::enabled = true;
    profiling::frames_measured = 0;
  }
#endif
}

void
gdk::debug::statsOff(void)
{
#ifdef ENV_HAS_PROFILING
  profiling::enabled = false;
#endif
}

int
gdk::debug::statsEnabled(void)
{
#ifdef ENV_HAS_PROFILING
  return profiling::enabled ? 1 : 0;
#else
  return 0;
#endif
}

int
gdk::debug::getStats(gdk::debug::Stats& stats)
{
#ifdef ENV_HAS_PROFILING
  if (!profiling::enabled || profiling::frames_measured < 2) {
    return 0;
  }
  const float* v = profiling::last_frame_values;
  const float ms = 1000.0f;
  stats.frameMs = v[profiling::DURATION_CPUFULL] * ms;
  stats.objectsMs = (v[profiling::DURATION_PRELOGIC] + v[profiling::DURATION_POSTLOGIC]) * ms;
  stats.collisionMs = v[profiling::DURATION_COLLISIONS] * ms;
  stats.physicsMs = v[profiling::DURATION_PHYSICS] * ms;
  stats.renderMs = v[profiling::DURATION_DRAW_RENDER] * ms;
  stats.uiMs = v[profiling::DURATION_DRAW_UI] * ms;
  stats.shadowsMs = v[profiling::DURATION_DRAW_SHADOWS] * ms;
  stats.gbufferMs = v[profiling::DURATION_DRAW_GBUFFER] * ms;
  stats.lightsMs = v[profiling::DURATION_DRAW_LIGHTS] * ms;
  stats.ssaoMs = v[profiling::DURATION_DRAW_SSAO] * ms;
  stats.bloomMs = v[profiling::DURATION_DRAW_BLOOM] * ms;
  stats.composeMs = v[profiling::DURATION_DRAW_COMPOSE] * ms;
  stats.antialiasMs = v[profiling::DURATION_DRAW_AA] * ms;
  stats.displayMs = v[profiling::DURATION_DRAW_PRESENT] * ms;
  stats.gamePassesMs = v[profiling::DURATION_DRAW_GAME_PASSES] * ms;
  return 1;
#else
  (void)stats;
  return 0;
#endif
}

void
gdk::debug::debugDrawOn(void)
{
  if (global_settings != NULL) {
    global_settings->rendering.draw_debug_geometry = true;
  }
}

void
gdk::debug::debugDrawOff(void)
{
  if (global_settings != NULL) {
    global_settings->rendering.draw_debug_geometry = false;
  }
}

int
gdk::debug::debugDrawEnabled(void)
{
  return global_settings != NULL &&
             global_settings->rendering.draw_debug_geometry
           ? 1
           : 0;
}

void
gdk::debug::drawPoint(const gdk::Vec3& pos,
            float size,
            int xray,
            const gdk::Vec4& color)
{
#ifdef ENV_MODE_DEBUG
  ::scene::visual::debug::draw_point(pos, size, xray != 0, color);
#endif
}

void
gdk::debug::drawLine(const gdk::Vec3& v1,
           const gdk::Vec3& v2,
           float size,
           int xray,
           const gdk::Vec4& color,
           uint32 drawFlags)
{
#ifdef ENV_MODE_DEBUG
  ::scene::visual::debug::draw_line(
    v1,
    v2,
    size,
    xray != 0,
    color,
    (::scene::visual::debug::debug_draw_flags)drawFlags);
#endif
}

void
gdk::debug::drawLines(const gdk::Vec3* segments,
            int lineCount,
            float size,
            int xray,
            const gdk::Vec4& color)
{
#ifdef ENV_MODE_DEBUG
  ::scene::visual::debug::draw_lines(
    gdk_rt::eng(segments), lineCount, size, xray != 0, color);
#endif
}

void
gdk::debug::drawLineBasis(const gdk::Basis& bas,
                const gdk::Vec3& v1,
                const gdk::Vec3& v2,
                float size,
                int xray,
                const gdk::Vec4& color,
                uint32 drawFlags)
{
#ifdef ENV_MODE_DEBUG
  ::scene::visual::debug::draw_line(
    bas,
    v1,
    v2,
    size,
    xray != 0,
    color,
    (::scene::visual::debug::debug_draw_flags)drawFlags);
#endif
}

void
gdk::debug::drawVec(const gdk::Vec3& from,
          const gdk::Vec3& to,
          float size,
          int xray,
          const gdk::Vec4& color)
{
#ifdef ENV_MODE_DEBUG
  ::scene::visual::debug::draw_vec(from, to, size, xray != 0, color);
#endif
}

void
gdk::debug::drawBox(const gdk::Basis& bas,
          float size,
          int xray,
          const gdk::Vec4& color)
{
#ifdef ENV_MODE_DEBUG
  ::scene::visual::debug::draw_box(bas, size, xray != 0, color);
#endif
}

void
gdk::debug::drawBoxExtents(const gdk::Vec3& vmin,
                 const gdk::Vec3& vmax,
                 float size,
                 int xray,
                 const gdk::Vec4& color)
{
#ifdef ENV_MODE_DEBUG
  ::scene::visual::debug::draw_box(vmin, vmax, size, xray != 0, color);
#endif
}

void
gdk::debug::drawBasis(const gdk::Basis& bas, float size, int xray)
{
#ifdef ENV_MODE_DEBUG
  ::scene::visual::debug::draw_basis(bas, size, xray != 0);
#endif
}

void
gdk::debug::drawTriangle(const gdk::Vec3& v1,
               const gdk::Vec3& v2,
               const gdk::Vec3& v3,
               const gdk::Basis& bas,
               float size,
               int xray,
               const gdk::Vec4& color)
{
#ifdef ENV_MODE_DEBUG
  ::scene::visual::debug::draw_triangle(v1, v2, v3, bas, size, xray != 0, color);
#endif
}

void
gdk::debug::drawCircle(const gdk::Basis& bas,
             float radius,
             int segments,
             float size,
             int xray,
             const gdk::Vec4& color)
{
#ifdef ENV_MODE_DEBUG
  ::scene::visual::debug::draw_circle(
    bas, radius, segments, size, xray != 0, color);
#endif
}

void
gdk::debug::drawSphere(const gdk::Basis& bas,
             float radius,
             int segments,
             float size,
             int xray,
             const gdk::Vec4& color)
{
#ifdef ENV_MODE_DEBUG
  ::scene::visual::debug::draw_sphere(
    bas, radius, segments, size, xray != 0, color);
#endif
}

void
gdk::debug::drawSphereAt(const gdk::Vec3& pos,
               float radius,
               int segments,
               float size,
               int xray,
               const gdk::Vec4& color)
{
#ifdef ENV_MODE_DEBUG
  const ::math::basis bas(pos);
  ::scene::visual::debug::draw_sphere(
    bas, radius, segments, size, xray != 0, color);
#endif
}

void
gdk::debug::drawCone(const gdk::Basis& bas,
           float radius,
           float height,
           int segments,
           float size,
           int xray,
           const gdk::Vec4& color)
{
#ifdef ENV_MODE_DEBUG
  ::scene::visual::debug::draw_cone(
    bas, radius, height, segments, size, xray != 0, color);
#endif
}

void
gdk::debug::drawCylinder(const gdk::Basis& bas,
               float radius,
               float height,
               int segments,
               float size,
               int xray,
               const gdk::Vec4& color)
{
#ifdef ENV_MODE_DEBUG
  ::scene::visual::debug::draw_cylinder(
    bas, radius, height, segments, size, xray != 0, color);
#endif
}

void
gdk::debug::drawFrustrum(const gdk::Basis& bas,
               float fov,
               float znear,
               float zfar,
               float size,
               int xray,
               const gdk::Vec4& color)
{
#ifdef ENV_MODE_DEBUG
  ::scene::visual::debug::draw_frustrum(
    bas, fov * cRAD2DEG, znear, zfar, size, xray != 0, color); // (the engine's is degrees)
#endif
}

void
gdk::debug::drawOrthoFrustrum(const gdk::Basis& bas,
                    float halfWidth,
                    float halfHeight,
                    float znear,
                    float zfar,
                    float size,
                    int xray,
                    const gdk::Vec4& color)
{
#ifdef ENV_MODE_DEBUG
  ::scene::visual::debug::draw_ortho_frustrum(
    bas, halfWidth, halfHeight, znear, zfar, size, xray != 0, color);
#endif
}
