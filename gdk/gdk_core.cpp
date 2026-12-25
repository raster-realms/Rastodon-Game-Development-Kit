#include "./gdk.h"
#include "./gdk_game.h"
#include "./gdk_internal.h"
#include "./gdk_loop.h"

#include <engine/engine.h>
#include <engine/game/game.h>
#include <engine/game/render_api.h>
#include <engine/input/joystick.h>
#include <engine/input/keyboard.h>
#include <engine/input/mouse.h>
#include <engine/input/touch.h>
#include <engine/math/functions.h>
#include <engine/physics/clock.h>
#include <engine/platf/display.h>
#include <engine/rend/rend_api.h>
#include <engine/scene/lights/light_culling.h>
#include <engine/scene/scene.h>
#include <engine/scene/visual/core/drawlist.h>
#include <engine/scene/visual/debug/functions.h>
#include <engine/settings.h>
#include <platforms/gles/common/framebuffer.h>
#include <platforms/gles/common/functions.h>
#include <platforms/gles/common/glstate.h>
#include <platforms/gles/common/texture.h>

#include <time.h>


static platf::display* g_display = NULL;

// the gdk's codes are the engine's
static_assert((int)gdk::input::KEY_SIZE == (int)::input::keyboard::KEY_SIZE &&
                (int)gdk::input::KEY_A == (int)::input::keyboard::KEY_A &&
                (int)gdk::input::KEY_F1 == (int)::input::keyboard::KEY_F1 &&
                (int)gdk::input::BUTTON_RIGHT ==
                  (int)::input::mouse::BUTTON_RIGHT &&
                (int)gdk::input::BUTTON_SIZE ==
                  (int)::input::mouse::BUTTON_SIZE,
              "key and mouse codes of gdk.h");
static_assert((int)gdk::input::PAD_MAX == (int)::input::joystick::PAD_MAX &&
                (int)gdk::input::PAD_AXES_MOST ==
                  (int)::input::joystick::PAD_AXES &&
                (int)gdk::input::PAD_BUTTONS_MOST ==
                  (int)::input::joystick::PAD_BUTTONS,
              "controllers of gdk.h");

static int
key_down(gdk::input::Key code)
{
  return ::input::keyboard::key_pressed[code] ? 1 : 0;
}

static ::scene::camera*
active_camera()
{
  ::scene::scene* gdkScene = gdk_rt::state().scene;
  if (gdkScene != NULL && gdkScene->active_camera != NULL) {
    return gdkScene->active_camera;
  }
  ::scene::scene* actscene = ::scene::scene::active_scene;
  return actscene != NULL ? actscene->active_camera : NULL;
}

static int
init_gdk_runtime_state()
{
  gdk_rt::runtime_state& rs = gdk_rt::state();
  rs.runtime_ready = false;
  rs.scene = NULL;
  rs.sun_host = NULL;
  rs.default_material = NULL;
  // every handle free
  rs.objects.reset();
  rs.playing.reset();
  rs.meshes.reset();
  rs.materials.reset();
  rs.shader_codes.reset();
  rs.shader_programs.reset();
  rs.shaders.reset();
  rs.textures.reset();
  rs.lights.reset();
  rs.scene_pool.reset();
  rs.og_pool.reset();
  rs.link_pool.reset();
  gdk_rt::clear_handle_maps();
  for (int i = 0; i < gdk_rt::MAX_GDK_OBJECTS; ++i) {
    rs.object_owned[i] = false;
    rs.anim_states[i] = gdk_rt::object_anim_state();
  }
  for (int i = 0; i < gdk_rt::MAX_GDK_MESHES; ++i) {
    rs.mesh_owned[i] = false;
    rs.mesh_armatures[i] = NULL;
    rs.mesh_has_m3d_meta[i] = false;
  }
  for (int i = 0; i < gdk_rt::MAX_GDK_MATERIALS; ++i) {
    rs.material_owned[i] = false;
  }
  for (int i = 0; i < gdk_rt::MAX_GDK_TEXTURES; ++i) {
    rs.texture_owned[i] = false;
    rs.texture_store_ids[i] = cNPOS;
    rs.texture_keys[i] = NULL_STR;
    rs.texture_assets[i] = NULL;
  }
  gdk_rt::clear_rooms();
  rs.active_visibility_areas.clear_size();
  rs.collision_events.clear_size();
  for (int i = 0; i < gdk_rt::MAX_GDK_OBJECTS; ++i) {
    rs.object_collision_flags[i] = false;
  }
  for (int i = 0; i < gdk_rt::MAX_GDK_SCENE_HANDLES; ++i) {
    rs.scene_slots[i] = gdk_rt::scene_slot();
  }
  for (int i = 0; i < gdk_rt::MAX_GDK_OG_HANDLES; ++i) {
    rs.og_slots[i] = gdk_rt::og_slot();
  }
  for (int i = 0; i < gdk_rt::MAX_GDK_OG_READERS; ++i) {
    rs.og_readers[i] = NULL;
  }
  for (int i = 0; i < gdk_rt::MAX_GDK_LINK_HANDLES; ++i) {
    rs.link_slots[i] = gdk_rt::link_slot();
  }
  return 1;
}

static int
init_gdk_platform(int width,
                  int height,
                  const char* title,
                  const char* data_dir)
{
  if (data_dir != NULL && data_dir[0] != '\0') {
    global_settings->data_dir = data_dir;
    const char* dir = global_settings->data_dir.cstr();
    const _size len = global_settings->data_dir.getLength();
    if (len == 0 || (dir[len - 1] != '/' && dir[len - 1] != '\\')) {
      global_settings->data_dir += "/";
    }
  } else {
    global_settings->data_dir = "./data/";
  }
  global_settings->cpu_frame_dt = 1.0 / 60.0;

  ::rend::set_shader_data_dir(global_settings->data_dir.cstr());

  const ::structs::string window_title =
    title != NULL ? ::structs::string(title) : ::structs::string("GDK");
  g_display = platf::make_display(width, height, window_title);
  g_display->init();

  ::gl::framebuffer::create_render_quad();
  ::gl::init_gl_params();

  game_instance = new gdk_app::game();
  game_instance->assets = &::data::memstore::global;
  game_instance->set_display(g_display);

  return game_instance->init() ? 1 : 0;
}

int
gdk::setLogFile(const char* path)
{
  return platf::set_log_file(path) ? 1 : 0;
}

int
gdk::initGDKConfig(const Config* config)
{
  ::math::build_angle_tables();
  ::math::rand_seed((uint32)time(NULL));

  // first, so that the log file has everything
  if (config != NULL && config->logFile != NULL && config->logFile[0] != '\0' &&
      !gdk::setLogFile(config->logFile)) {
    mLOG(platf::WARNING, "Can't make the log file %s.", config->logFile);
  }

  if (!init_gdk_runtime_state()) {
    return 0;
  }

  ::structs::string assets = NULL_STR;
  if (config != NULL && config->assetsFile != NULL &&
      config->assetsFile[0] != '\0') {
    assets = ::structs::string(config->assetsFile);
  }

  global_settings = new settings();
  gdk_rt::set_init_config(assets);
  gdk_rt::state().pipeline =
    config != NULL && config->pipeline != NULL && config->pipeline[0] != '\0'
      ? ::structs::string(config->pipeline)
      : ::structs::string("pipelines/simple.json");

  const int width = config != NULL && config->width > 0 ? config->width : 1280;
  const int height =
    config != NULL && config->height > 0 ? config->height : 720;
  const char* title =
    config != NULL && config->title != NULL ? config->title : "GDK";

  const char* dataDir = config != NULL ? config->dataDir : NULL;
  return init_gdk_platform(width, height, title, dataDir);
}

int
gdk::initGDK(int width, int height, const char* title)
{
  Config config = {};
  config.width = width;
  config.height = height;
  config.title = title;
  return gdk::initGDKConfig(&config);
}

void
gdk::closeGDK(void)
{
  gdk_rt::shutdown_sound();
  gdk_rt::shutdown_runtime();

  if (game_instance != NULL) {
    game_instance->uninit();
    mSAFE_DELETE(game_instance);
  }

  mSAFE_DELETE(global_settings);
  mSAFE_DELETE(g_display);
  g_display = NULL;
}

namespace {

gdk::LoopDelegate* g_active_delegate = NULL;
gdk::UpdateFunction g_update = NULL;
gdk::DrawUIFunction g_draw_ui = NULL;
bool g_stop = false;

void
hook_before_frame(float dt)
{
  if (g_update != NULL) {
    g_update(dt);
  }
  if (g_active_delegate != NULL) {
    g_active_delegate->update(dt);
  }
}

void
hook_before_scene_update(float dt)
{
  if (g_active_delegate != NULL) {
    g_active_delegate->beforeSceneUpdate(dt);
  }
}

void
hook_after_scene_update(float dt)
{
  if (g_active_delegate != NULL) {
    g_active_delegate->afterSceneUpdate(dt);
  }
}

void
hook_before_render(float dt)
{
  if (g_active_delegate != NULL) {
    g_active_delegate->beforeRender(dt);
  }
}

void
hook_after_render(float dt)
{
  if (g_active_delegate != NULL) {
    g_active_delegate->afterRender(dt);
  }
}

void
hook_after_frame(float dt)
{
  if (g_active_delegate != NULL) {
    g_active_delegate->afterFrame(dt);
  }
}

void
bind_loop_hooks(gdk::LoopDelegate* delegate)
{
  g_active_delegate = delegate;
  if (global_settings == NULL) {
    return;
  }
  if (delegate != NULL || g_update != NULL) {
    global_settings->loop_hooks.before_frame = hook_before_frame;
    global_settings->loop_hooks.before_scene_update = hook_before_scene_update;
    global_settings->loop_hooks.after_scene_update = hook_after_scene_update;
    global_settings->loop_hooks.before_render = hook_before_render;
    global_settings->loop_hooks.after_render = hook_after_render;
    global_settings->loop_hooks.after_frame = hook_after_frame;
  } else {
    global_settings->loop_hooks.before_frame = NULL;
    global_settings->loop_hooks.before_scene_update = NULL;
    global_settings->loop_hooks.after_scene_update = NULL;
    global_settings->loop_hooks.before_render = NULL;
    global_settings->loop_hooks.after_render = NULL;
    global_settings->loop_hooks.after_frame = NULL;
  }
}

} // namespace

gdk::LoopDelegate*
gdk_rt::active_loop_delegate()
{
  return g_active_delegate;
}

gdk::DrawUIFunction
gdk_rt::active_draw_ui()
{
  return g_draw_ui;
}

// what the frames of runGDK call
struct frame_loop
{
  gdk::UpdateFunction update = NULL;
  gdk::DrawUIFunction draw_ui = NULL;
  gdk::LoopDelegate* delegate = NULL;
  bool ended = false; // the window was closed, or the game ended by itself
};
static frame_loop g_loop;

// one frame; false after the last one
static bool
run_frame()
{
  if (g_display->isClosed()) {
    g_loop.ended = true;
    return false;
  }
  g_update = g_loop.update;
  g_draw_ui = g_loop.draw_ui;
  bind_loop_hooks(g_loop.delegate);
  const bool running = game_instance->update();
  bind_loop_hooks(NULL);
  g_update = NULL;
  g_draw_ui = NULL;
  if (!running) {
    g_loop.ended = true;
  }
  return running && !g_stop;
}

// frames, until stopGDK or the window is closed
static int
run_frames(gdk::UpdateFunction update,
           gdk::DrawUIFunction drawUI,
           gdk::LoopDelegate* delegate)
{
  if (g_display == NULL || game_instance == NULL) {
    return 0;
  }
  const frame_loop outer = g_loop; // (a loop started inside another's frame)
  g_loop.update = update;
  g_loop.draw_ui = drawUI;
  g_loop.delegate = delegate;
  g_loop.ended = false;
  g_stop = false;
  g_display->run(run_frame);
  const bool ended = g_loop.ended;
  g_loop = outer;
  if (ended) {
    return 0;
  }
  g_stop = false;
  return 1;
}

int
gdk::runGDK(gdk::UpdateFunction update, gdk::DrawUIFunction drawUI)
{
  return run_frames(update, drawUI, NULL);
}

int
gdk::runGDK(gdk::LoopDelegate* delegate)
{
  return run_frames(NULL, NULL, delegate);
}

void
gdk::stopGDK(void)
{
  g_stop = true;
}

void
gdk::setFullscreen(int fullscreen)
{
  if (g_display != NULL) {
    g_display->toggleFullscreen(fullscreen != 0);
  }
}

void
gdk::setPresentToDisplay(int enabled)
{
  if (game_instance == NULL || game_instance->graphics == NULL) {
    return;
  }
  deferred_render_ctx* rend = as_deferred_render_ctx(game_instance->graphics);
  if (rend == NULL) {
    return;
  }
  rend->present_to_display = enabled != 0;
}

unsigned int
gdk::screenColorTextureId(void)
{
  if (game_instance == NULL || game_instance->graphics == NULL) {
    return 0;
  }
  deferred_render_ctx* rend = as_deferred_render_ctx(game_instance->graphics);
  if (rend == NULL) {
    return 0;
  }
  ::gl::texture** tex = rend->texturemaps_screen["screen_color"];
  if (tex == NULL || *tex == NULL) {
    return 0;
  }
  return (unsigned int)(*tex)->id();
}

void
gdk::screenColorTextureSize(int* width, int* height)
{
  int w = 1;
  int h = 1;
  if (game_instance != NULL && game_instance->graphics != NULL) {
    deferred_render_ctx* rend = as_deferred_render_ctx(game_instance->graphics);
    if (rend != NULL) {
      ::gl::texture** tex = rend->texturemaps_screen["screen_color"];
      if (tex != NULL && *tex != NULL) {
        w = ::math::fmax(1, (int)(*tex)->getWidth());
        h = ::math::fmax(1, (int)(*tex)->getHeight());
      } else if (rend->fb_render != NULL) {
        w = ::math::fmax(1, (int)rend->fb_render->getWidth());
        h = ::math::fmax(1, (int)rend->fb_render->getHeight());
      }
    }
  }
  if (width != NULL) {
    *width = w;
  }
  if (height != NULL) {
    *height = h;
  }
}

void
gdk::positionCamera(const gdk::Vec3& pos)
{
  ::scene::camera* cam = active_camera();
  if (cam == NULL) {
    return;
  }
  cam->set_pos(pos);
}

void
gdk::pointCamera(const gdk::Vec3& target)
{
  ::scene::camera* cam = active_camera();
  if (cam == NULL) {
    return;
  }
  cam->set_look_at(target);
}

int
gdk::input::keyDown(Key key)
{
  return key_down(key);
}

static const ::input::joystick::pad_state&
pad_at(int pad)
{
  static const ::input::joystick::pad_state none = {};
  return pad >= 0 && pad < ::input::joystick::PAD_MAX
           ? ::input::joystick::pads[pad]
           : none;
}

int
gdk::input::padConnected(int pad)
{
  return pad_at(pad).connected ? 1 : 0;
}

const char*
gdk::input::padName(int pad)
{
  return pad_at(pad).name;
}

const char*
gdk::input::padId(int pad)
{
  return pad_at(pad).id;
}

int
gdk::input::padIsStandard(int pad)
{
  return pad_at(pad).standard ? 1 : 0;
}

int
gdk::input::padAxisCount(int pad)
{
  return pad_at(pad).axes;
}

int
gdk::input::padAxisKnown(int pad, int axis)
{
  const ::input::joystick::pad_state& p = pad_at(pad);
  return axis >= 0 && axis < p.axes && p.axis_known[axis] ? 1 : 0;
}

float
gdk::input::padAxis(int pad, int axis)
{
  const ::input::joystick::pad_state& p = pad_at(pad);
  return axis >= 0 && axis < p.axes ? p.axis[axis] : 0.0f;
}

int
gdk::input::padButtonCount(int pad)
{
  return pad_at(pad).buttons;
}

int
gdk::input::padButtonDown(int pad, int button)
{
  const ::input::joystick::pad_state& p = pad_at(pad);
  return button >= 0 && button < p.buttons && p.button[button] ? 1 : 0;
}

int
gdk::input::padRumble(int pad, float low, float high, float seconds)
{
  return ::input::joystick::rumble != NULL &&
             ::input::joystick::rumble(pad, low, high, (int)(seconds * 1000.0f))
           ? 1
           : 0;
}

int
gdk::input::hasTouchScreen(void)
{
  return ::input::touch::screen ? 1 : 0;
}

int
gdk::input::touchDown(int touch)
{
  return touch >= 0 && touch < TOUCH_MAX && ::input::touch::fingers[touch].down ? 1 : 0;
}

int
gdk::input::touchX(int touch)
{
  return touchDown(touch) ? ::input::touch::fingers[touch].x : 0;
}

int
gdk::input::touchY(int touch)
{
  return touchDown(touch) ? ::input::touch::fingers[touch].y : 0;
}

int
gdk::input::mouseX(void)
{
  return ::input::mouse::mx;
}

int
gdk::input::mouseY(void)
{
  return ::input::mouse::my;
}

int
gdk::input::mouseButtonDown(MouseButton button)
{
  if (button < 0 || button >= ::input::mouse::BUTTON_SIZE) {
    return 0;
  }
  return ::input::mouse::button_pressed[button] ? 1 : 0;
}

int
gdk::input::mouseWheelX(void)
{
  return ::input::mouse::wheel_x;
}

int
gdk::input::mouseWheelY(void)
{
  return ::input::mouse::wheel_y;
}

namespace {

static const int cPICK_SEARCH_RADIUS = 18;
static const float cPICK_DEPTH_SLACK = 0.003f;
static const int cPICK_READ_DIM = cPICK_SEARCH_RADIUS * 2 + 1;
static const int cWORLD_POS_READ_RADIUS = 6;
static const int cWORLD_POS_READ_DIM = cWORLD_POS_READ_RADIUS * 2 + 1;

static float s_pick_vp_min_x = 0.0f;
static float s_pick_vp_min_y = 0.0f;
static float s_pick_vp_max_x = 0.0f;
static float s_pick_vp_max_y = 0.0f;
static bool s_pick_vp_valid = false;
static bool s_pick_cache_valid = false;

static _size
decode_pick_buffer_id(const GLubyte* pixel)
{
  const _size encoded =
    ((_size)pixel[0] << 16) | ((_size)pixel[1] << 8) | (_size)pixel[2];
  if (encoded == 0) {
    return cNPOS;
  }
  return encoded - 1;
}

static void
map_screen_px_to_pick_px(const float screenX,
                         const float screenY,
                         const int pickW,
                         const int pickH,
                         int& outPx,
                         int& outPy)
{
  outPx = 0;
  outPy = 0;
  if (pickW < 1 || pickH < 1) {
    return;
  }

  if (s_pick_vp_valid) {
    const float imgW = s_pick_vp_max_x - s_pick_vp_min_x;
    const float imgH = s_pick_vp_max_y - s_pick_vp_min_y;
    if (imgW >= 1.0f && imgH >= 1.0f) {
      const float relX = screenX - s_pick_vp_min_x;
      const float relY = screenY - s_pick_vp_min_y;
      outPx = ::math::fmin(pickW - 1,
                           ::math::fmax(0, (int)(relX / imgW * (float)pickW)));
      outPy = ::math::fmin(
        pickH - 1,
        ::math::fmax(0, (int)((imgH - 1.0f - relY) / imgH * (float)pickH)));
      return;
    }
  }

  if (game_instance == NULL || game_instance->display == NULL) {
    return;
  }
  const float displayW = (float)game_instance->display->width();
  const float displayH = (float)game_instance->display->height();
  if (displayW < 1.0f || displayH < 1.0f) {
    return;
  }
  outPx = ::math::fmin(
    pickW - 1, ::math::fmax(0, (int)(screenX / displayW * (float)pickW)));
  outPy = ::math::fmin(
    pickH - 1,
    ::math::fmax(0,
                 (int)((displayH - 1.0f - screenY) / displayH * (float)pickH)));
}

static bool
screen_in_pick_viewport(const float screenX, const float screenY)
{
  if (!s_pick_vp_valid) {
    return true;
  }
  return screenX >= s_pick_vp_min_x && screenX < s_pick_vp_max_x &&
         screenY >= s_pick_vp_min_y && screenY < s_pick_vp_max_y;
}

static bool
render_gpu_pick_pass()
{
#ifdef ENV_MODE_DEBUG
  if (game_instance == NULL) {
    return false;
  }
  deferred_render_ctx* graphics =
    as_deferred_render_ctx(game_instance->graphics);
  ::scene::scene* scene = gdk_rt::state().scene;
  if (scene == NULL) {
    scene = ::scene::scene::active_scene;
  }
  if (graphics == NULL || scene == NULL || scene->active_camera == NULL) {
    return false;
  }

  ::gl::framebuffer* renderFb = graphics->fb_render;
  if (renderFb == NULL) {
    return false;
  }

  graphics->ensure_pick_fb_size((uint32)renderFb->getWidth(),
                                (uint32)renderFb->getHeight());

  ::gl::framebuffer* pickFb = graphics->fb_pick;
  if (pickFb == NULL) {
    return false;
  }

  ::scene::camera* prevCamera = scene->active_camera;

  ::gl::state_snapshot glState;
  glState.save();

  ::scene::g_gpu_pick_pass_active = true;
  pickFb->bind_id_pass();
  scene->draw(::physics::clock::global.dt,
              ::physics::clock::global.t,
              ::gl::shader_program::PROGRAM_RENDERPASS,
              NULL);
  ::scene::visual::drawlist::reset_drawing();
  if (global_settings != NULL &&
      global_settings->rendering.draw_debug_geometry) {
    ::scene::draw_lights_debug(scene);
    ::scene::visual::debug::debug_draw();
    ::scene::visual::drawlist::reset_drawing();
  }
  pickFb->unbind();
  ::scene::g_gpu_pick_pass_active = false;

  if (prevCamera != NULL) {
    scene->active_camera = prevCamera;
  }

  glState.restore();
  ::gl::finish();
  return true;
#else
  return false;
#endif
}

static ::data::game_object*
pick_object_from_buffers(::scene::scene* actScene,
                         const GLubyte* colorBuf,
                         const GLuint* depthBuf,
                         const int regionW,
                         const int regionH,
                         const int cx,
                         const int cy,
                         const int x0,
                         const int y0,
                         const int x1,
                         const int y1)
{
  _size bestId = cNPOS;
  float bestDepth = 2.0f;
  float bestRing = (float)(cPICK_SEARCH_RADIUS * cPICK_SEARCH_RADIUS + 1);

  const int centerIdx = (cy - y0) * regionW + (cx - x0);
  if (centerIdx >= 0 && centerIdx < regionW * regionH) {
    const _size centerId = decode_pick_buffer_id(colorBuf + centerIdx * 4);
    if (centerId != cNPOS && actScene->get_object_by_id(::data::g_object_id(
                               centerId, actScene)) != NULL) {
      bestId = centerId;
      bestDepth = (float)depthBuf[centerIdx] / 65535.0f;
      bestRing = 0.0f;
    }
  }

  for (int py = y0; py < y1; py++) {
    for (int px = x0; px < x1; px++) {
      const int ox = px - cx;
      const int oy = py - cy;
      const int ring = ox * ox + oy * oy;
      if (ring > cPICK_SEARCH_RADIUS * cPICK_SEARCH_RADIUS) {
        continue;
      }
      const int idx = (py - y0) * regionW + (px - x0);
      const _size pickId = decode_pick_buffer_id(colorBuf + idx * 4);
      if (pickId == cNPOS) {
        continue;
      }
      if (actScene->get_object_by_id(::data::g_object_id(pickId, actScene)) ==
          NULL) {
        continue;
      }
      const float depth = (float)depthBuf[idx] / 65535.0f;
      const float ringF = (float)ring;
      if (depth + cPICK_DEPTH_SLACK < bestDepth) {
        bestDepth = depth;
        bestRing = ringF;
        bestId = pickId;
      } else if (depth <= bestDepth + cPICK_DEPTH_SLACK && ringF < bestRing) {
        bestRing = ringF;
        bestDepth = depth;
        bestId = pickId;
      }
    }
  }

  if (bestId == cNPOS) {
    return NULL;
  }
  return actScene->get_object_by_id(::data::g_object_id(bestId, actScene));
}

} // namespace

void
gdk::setGpuPickViewport(float x, float y, float w, float h)
{
  s_pick_vp_min_x = x;
  s_pick_vp_min_y = y;
  s_pick_vp_max_x = x + w;
  s_pick_vp_max_y = y + h;
  s_pick_vp_valid = w > 1.0f && h > 1.0f;
}

void
gdk::clearGpuPickViewport(void)
{
  s_pick_vp_valid = false;
}

void
gdk::updateGpuPick(void)
{
  s_pick_cache_valid = render_gpu_pick_pass();
}

int
gdk::gpuPickObject(float screenX, float screenY)
{
#ifdef ENV_MODE_DEBUG
  if (!s_pick_cache_valid || !screen_in_pick_viewport(screenX, screenY) ||
      game_instance == NULL) {
    return 0;
  }
  deferred_render_ctx* graphics =
    as_deferred_render_ctx(game_instance->graphics);
  if (graphics == NULL || graphics->fb_pick == NULL) {
    return 0;
  }
  ::scene::scene* actScene = gdk_rt::state().scene;
  if (actScene == NULL) {
    actScene = ::scene::scene::active_scene;
  }
  if (actScene == NULL) {
    return 0;
  }

  ::gl::framebuffer* pickFb = graphics->fb_pick;
  const int pickW = (int)pickFb->getWidth();
  const int pickH = (int)pickFb->getHeight();
  if (pickW < 1 || pickH < 1) {
    return 0;
  }

  int cx = 0;
  int cy = 0;
  map_screen_px_to_pick_px(screenX, screenY, pickW, pickH, cx, cy);

  const int x0 = ::math::fmax(0, cx - cPICK_SEARCH_RADIUS);
  const int y0 = ::math::fmax(0, cy - cPICK_SEARCH_RADIUS);
  const int x1 = ::math::fmin(pickW, cx + cPICK_SEARCH_RADIUS + 1);
  const int y1 = ::math::fmin(pickH, cy + cPICK_SEARCH_RADIUS + 1);
  const int regionW = x1 - x0;
  const int regionH = y1 - y0;
  if (regionW < 1 || regionH < 1) {
    return 0;
  }

  static GLubyte colorBuf[cPICK_READ_DIM * cPICK_READ_DIM * 4];
  static GLuint depthBuf[cPICK_READ_DIM * cPICK_READ_DIM];
  pickFb->read_region_rgba_depth(x0, y0, regionW, regionH, colorBuf, depthBuf);

  ::data::game_object* obj = pick_object_from_buffers(
    actScene, colorBuf, depthBuf, regionW, regionH, cx, cy, x0, y0, x1, y1);
  if (obj == NULL || !obj->is_alive()) {
    return 0;
  }
  return gdk_rt::ensure_scene_object_id(obj);
#else
  (void)screenX;
  (void)screenY;
  return 0;
#endif
}

int
gdk::gpuPickObjectsInRect(float screenL,
                          float screenT,
                          float screenR,
                          float screenB,
                          int* outIds,
                          int maxIds)
{
#ifdef ENV_MODE_DEBUG
  if (outIds == NULL || maxIds < 1) {
    return 0;
  }
  if (!s_pick_cache_valid || game_instance == NULL) {
    return 0;
  }
  deferred_render_ctx* graphics =
    as_deferred_render_ctx(game_instance->graphics);
  if (graphics == NULL || graphics->fb_pick == NULL) {
    return 0;
  }
  ::scene::scene* actScene = gdk_rt::state().scene;
  if (actScene == NULL) {
    actScene = ::scene::scene::active_scene;
  }
  if (actScene == NULL) {
    return 0;
  }

  const float l = ::math::fmin(screenL, screenR);
  const float r = ::math::fmax(screenL, screenR);
  const float t = ::math::fmin(screenT, screenB);
  const float b = ::math::fmax(screenT, screenB);
  if (r - l < 1.0f || b - t < 1.0f) {
    return 0;
  }

  ::gl::framebuffer* pickFb = graphics->fb_pick;
  const int pickW = (int)pickFb->getWidth();
  const int pickH = (int)pickFb->getHeight();
  if (pickW < 1 || pickH < 1) {
    return 0;
  }

  int px0 = 0;
  int py0 = 0;
  int px1 = 0;
  int py1 = 0;
  map_screen_px_to_pick_px(l, t, pickW, pickH, px0, py0);
  map_screen_px_to_pick_px(r, b, pickW, pickH, px1, py1);
  int x0 = ::math::fmin(px0, px1);
  int y0 = ::math::fmin(py0, py1);
  int x1 = ::math::fmax(px0, px1) + 1;
  int y1 = ::math::fmax(py0, py1) + 1;
  x0 = ::math::fmax(0, ::math::fmin(pickW, x0));
  y0 = ::math::fmax(0, ::math::fmin(pickH, y0));
  x1 = ::math::fmax(0, ::math::fmin(pickW, x1));
  y1 = ::math::fmax(0, ::math::fmin(pickH, y1));
  if (x1 <= x0 || y1 <= y0) {
    return 0;
  }

  static const int cTILE_W = 256;
  static const int cTILE_H = 256;
  static GLubyte tileBuf[cTILE_W * cTILE_H * 4];
  static const int cMAX_SEEN = 4096;
  static _size seenIds[cMAX_SEEN];
  int seenCount = 0;
  int outCount = 0;

  for (int ty = y0; ty < y1 && outCount < maxIds; ty += cTILE_H) {
    const int tileH = ::math::fmin(cTILE_H, y1 - ty);
    for (int tx = x0; tx < x1 && outCount < maxIds; tx += cTILE_W) {
      const int tileW = ::math::fmin(cTILE_W, x1 - tx);
      pickFb->read_region_rgba(tx, ty, tileW, tileH, tileBuf);
      const int pixelCount = tileW * tileH;
      for (int idx = 0; idx < pixelCount && outCount < maxIds; ++idx) {
        const _size pickId = decode_pick_buffer_id(tileBuf + idx * 4);
        if (pickId == cNPOS) {
          continue;
        }
        bool already = false;
        for (int si = 0; si < seenCount; ++si) {
          if (seenIds[si] == pickId) {
            already = true;
            break;
          }
        }
        if (already) {
          continue;
        }
        ::data::game_object* obj =
          actScene->get_object_by_id(::data::g_object_id(pickId, actScene));
        if (obj == NULL || !obj->is_alive()) {
          continue;
        }
        if (seenCount < cMAX_SEEN) {
          seenIds[seenCount++] = pickId;
        }
        outIds[outCount++] = gdk_rt::ensure_scene_object_id(obj);
      }
    }
  }
  return outCount;
#else
  (void)screenL;
  (void)screenT;
  (void)screenR;
  (void)screenB;
  (void)outIds;
  (void)maxIds;
  return 0;
#endif
}

int
gdk::gpuPickWorldPos(float screenX, float screenY, gdk::Vec3& outPos)
{
#ifdef ENV_MODE_DEBUG
  if (!s_pick_cache_valid || !screen_in_pick_viewport(screenX, screenY) ||
      game_instance == NULL) {
    return 0;
  }
  deferred_render_ctx* graphics =
    as_deferred_render_ctx(game_instance->graphics);
  if (graphics == NULL || graphics->fb_pick == NULL) {
    return 0;
  }

  ::gl::framebuffer* pickFb = graphics->fb_pick;
  const int pickW = (int)pickFb->getWidth();
  const int pickH = (int)pickFb->getHeight();
  if (pickW < 1 || pickH < 1) {
    return 0;
  }

  int cx = 0;
  int cy = 0;
  map_screen_px_to_pick_px(screenX, screenY, pickW, pickH, cx, cy);

  const int x0 = ::math::fmax(0, cx - cWORLD_POS_READ_RADIUS);
  const int y0 = ::math::fmax(0, cy - cWORLD_POS_READ_RADIUS);
  const int x1 = ::math::fmin(pickW, cx + cWORLD_POS_READ_RADIUS + 1);
  const int y1 = ::math::fmin(pickH, cy + cWORLD_POS_READ_RADIUS + 1);
  const int regionW = x1 - x0;
  const int regionH = y1 - y0;
  if (regionW < 1 || regionH < 1) {
    return 0;
  }

  static float posBuf[cWORLD_POS_READ_DIM * cWORLD_POS_READ_DIM * 4];
  pickFb->read_region_attachment_rgba_float(
    1, x0, y0, regionW, regionH, posBuf);

  bool found = false;
  int bestRing = cWORLD_POS_READ_RADIUS * cWORLD_POS_READ_RADIUS + 1;
  ::math::vec3 bestPos(0.0f);
  for (int py = y0; py < y1; py++) {
    for (int px = x0; px < x1; px++) {
      const int idx = (py - y0) * regionW + (px - x0);
      const float* texel = posBuf + idx * 4;
      if (texel[3] < 0.5f) {
        continue;
      }
      const int ox = px - cx;
      const int oy = py - cy;
      const int ring = ox * ox + oy * oy;
      if (ring < bestRing) {
        bestRing = ring;
        bestPos = ::math::vec3(texel[0], texel[1], texel[2]);
        found = true;
      }
    }
  }

  if (!found) {
    return 0;
  }
  outPos = bestPos;
  return 1;
#else
  (void)screenX;
  (void)screenY;
  (void)outPos;
  return 0;
#endif
}
