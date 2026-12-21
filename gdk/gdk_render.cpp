#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/game/game.h>

// Makes a pass of the gdk one of the engine.
class gdk_render_pass : public render_pass_ifc
{
public:
  explicit gdk_render_pass(gdk::render::Pass* pass)
    : m_pass(pass)
  {}

  void init(deferred_render_ctx* ctx) override { m_pass->begin(); }
  void uninit() override { m_pass->end(); }
  bool run(render_frame_state& frame) override { return m_pass->run(frame.dt); }
  void bind(gl::shader* shader, int free_unit) override
  {
    bound = shader;
    unit = free_unit;
    m_pass->bind();
    bound = NULL;
  }

  // while a pass is in bind(): its shader and the next texture unit
  static ::gl::shader* bound;
  static int unit;

private:
  gdk::render::Pass* m_pass;
};

::gl::shader* gdk_render_pass::bound = NULL;
int gdk_render_pass::unit = 0;

void
gdk::render::addPass(const char* name, Pass* pass)
{
  if (name != NULL && pass != NULL) {
    deferred_render_ctx::add_pass(name, new gdk_render_pass(pass)); // (as long as the program)
  }
}

int
gdk::render::setPassSetting(const char* pass, const char* name, const float* values, int count)
{
  deferred_render_ctx* ctx = game_instance != NULL ? as_deferred_render_ctx(game_instance->graphics) : NULL;
  return ctx != NULL && values != NULL && ctx->set_setting(pass, name, values, count) ? 1 : 0;
}

int
gdk::render::setPassSetting(const char* pass, const char* name, float value)
{
  return setPassSetting(pass, name, &value, 1);
}

void
gdk::render::setPassValue(const char* uniform, int value)
{
  if (gdk_render_pass::bound != NULL) {
    gdk_render_pass::bound->uniform1i(gdk_render_pass::bound->get_uniform_locat(uniform), value);
  }
}

void
gdk::render::setPassValue(const char* uniform, float value)
{
  if (gdk_render_pass::bound != NULL) {
    gdk_render_pass::bound->uniform1f(gdk_render_pass::bound->get_uniform_locat(uniform), value);
  }
}

void
gdk::render::setPassValue(const char* uniform, const gdk::Vec3& value)
{
  if (gdk_render_pass::bound != NULL) {
    gdk_render_pass::bound->uniform3f(gdk_render_pass::bound->get_uniform_locat(uniform), value);
  }
}

void
gdk::render::setPassValue(const char* uniform, const gdk::Vec4& value)
{
  if (gdk_render_pass::bound != NULL) {
    gdk_render_pass::bound->uniform4f(gdk_render_pass::bound->get_uniform_locat(uniform), value);
  }
}

void
gdk::render::setPassTexture(const char* uniform, int texture)
{
  ::gl::texture* tex = gdk_rt::texture_for(texture);
  if (gdk_render_pass::bound != NULL && tex != NULL) {
    tex->bind(gdk_render_pass::unit);
    gdk_render_pass::bound->texsampler(gdk_render_pass::bound->get_uniform_locat(uniform), gdk_render_pass::unit);
    ++gdk_render_pass::unit;
  }
}
