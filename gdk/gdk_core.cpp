#include "./gdk.h"
#include "./gdk_game.h"
#include "./gdk_internal.h"
#include "./gdk_loop.h"

#include <engine/engine.h>
#include <engine/game/game.h>
#include <engine/game/picking.h>
#include <engine/game/render_api.h>
#include <engine/input/joystick.h>
#include <engine/input/keyboard.h>
#include <engine/input/mouse.h>
#include <engine/input/touch.h>
#include <engine/math/functions.h>
#include <engine/physics/clock.h>
#include <engine/platf/display.h>
#include <engine/rend/rend_api.h>
#include <engine/scene/scene.h>
#include <engine/settings.h>
#include <platforms/gles/common/framebuffer.h>
#include <platforms/gles/common/functions.h>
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

void
gdk::setGpuPickViewport(float x, float y, float w, float h)
{
  ::picking::set_viewport(x, y, w, h);
}

void
gdk::clearGpuPickViewport(void)
{
  ::picking::clear_viewport();
}

void
gdk::updateGpuPick(void)
{
  ::picking::update(gdk_rt::state().scene);
}

int
gdk::gpuPickObject(float screenX, float screenY)
{
  ::data::game_object* obj = ::picking::object_at(gdk_rt::state().scene, screenX, screenY);
  return obj != NULL ? gdk_rt::ensure_scene_object_id(obj) : 0;
}

int
gdk::gpuPickObjectsInRect(float screenL,
                          float screenT,
                          float screenR,
                          float screenB,
                          int* outIds,
                          int maxIds)
{
  if (outIds == NULL || maxIds < 1) {
    return 0;
  }
  ::structs::list<::data::game_object*> found;
  ::picking::objects_in_rect(gdk_rt::state().scene, screenL, screenT, screenR, screenB, found, maxIds);
  for (int i = 0; i < (int)found.size(); ++i) {
    outIds[i] = gdk_rt::ensure_scene_object_id(found[i]);
  }
  return (int)found.size();
}

int
gdk::gpuPickWorldPos(float screenX, float screenY, gdk::Vec3& outPos)
{
  ::math::vec3 pos(0.0f);
  if (!::picking::world_pos_at(screenX, screenY, pos)) {
    return 0;
  }
  outPos = pos;
  return 1;
}
