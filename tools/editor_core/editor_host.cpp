#include "./editor_host.h"
#include "./imgui_overlay.h"

#include <engine/conf.h>
#include <engine/engine.h>
#include <engine/game/game.h>
#include <platforms/gles/desktop/sdldisplay.h>
#include <engine/settings.h>
#include <engine/physics.h>
#include <engine/platf.h>
#include <gdk/gdk.h>
#include <engine/rend/rend_api.h>

#include <GL/glew.h>
#include <imgui.h>
#include <SDL2/SDL.h>

#include <stdio.h>

namespace editorCore {
namespace {

static EditorHostDesc sDesc;
static EditorHostDelegate* sDelegate = NULL;

class EditorHostLoop : public gdk::LoopDelegate
{
public:
  void
  update(float) override
  {
    sDelegate->beforeFrame();
  }

  void
  beforeSceneUpdate(float dt) override
  {
    sDelegate->tick(dt);
  }

  void
  afterSceneUpdate(float) override
  {
    sDelegate->afterSceneUpdate();
  }

  void
  afterRender(float) override
  {
    sDelegate->afterRender();
  }

  void
  drawUI(gdk::ui::Painter& ui) override
  {
    sDelegate->drawGameUI(ui);
  }

  void
  afterFrame(float) override
  {
    if (sDesc.gpuPick) {
      gdk::updateGpuPick();
    }

    sdl_display* display =
      game_instance != NULL ? (sdl_display*)game_instance->display : NULL;
    if (display == NULL || !imguiOverlay::isActive()) {
      return;
    }
    if (display->isClosed() && !sDelegate->mayClose()) {
      display->keepOpen();
    }

    imguiOverlay::newFrame(display->m_window);
    imguiOverlay::drawGameOverlay();
    sDelegate->afterDraw();
    imguiOverlay::render();
  }
};

static EditorHostLoop sLoop;

static void
drawUi()
{
  sDelegate->drawUi();
}

static void
forwardSdlEvent(const void* event)
{
  if (event != NULL) {
    imguiOverlay::processEvent(*(const SDL_Event*)event);
  }
}

static bool
initImgui()
{
  if (game_instance == NULL || game_instance->display == NULL) {
    return false;
  }

  sdl_display* display = (sdl_display*)game_instance->display;
  if (!imguiOverlay::init(display->m_window, SDL_GL_GetCurrentContext())) {
    return false;
  }

  imguiOverlay::setCustomDraw(drawUi);
  if (global_settings != NULL) {
    global_settings->process_sdl_event = forwardSdlEvent;
  }

  ImGuiIO& io = ImGui::GetIO();
  if (sDesc.docking) {
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
  }
  if (sDesc.iniFilename != NULL) {
    io.IniFilename = sDesc.iniFilename;
  }
  return true;
}

// data/ is next to a packaged program, and above the folder a built one is in
static const char*
findDataDir()
{
  static const char* DIRS[] = { "data/", "../../data/", "../data/" };
  for (int i = 0; i < 3; ++i) {
    char path[64];
    snprintf(path, sizeof(path), "%sengine_bootstrap_assets.json", DIRS[i]);
    if (platf::fileExists(path)) {
      return DIRS[i];
    }
  }
  return DIRS[1];
}

} // namespace

void
editorHostClose()
{
  if (game_instance != NULL && game_instance->display != NULL) {
    game_instance->display->close();
  }
}

int
editorHostRun(int argc, char** argv, const EditorHostDesc& desc, EditorHostDelegate& delegate)
{
  sDesc = desc;
  sDelegate = &delegate;

  if (sDesc.editorShaders) {
    rend::set_editor_shader_defines(true);
  }

  gdk::Config cfg = {};
  cfg.width = sDesc.width > 0 ? sDesc.width : 1280;
  cfg.height = sDesc.height > 0 ? sDesc.height : 720;
  cfg.title = sDesc.title != NULL ? sDesc.title : "Editor";
  cfg.dataDir = findDataDir();
  cfg.assetsFile = "";
  cfg.pipeline = "pipelines/deferred.json";

  if (!gdk::initGDKConfig(&cfg)) {
    return -1;
  }

  sDelegate->init();

  if (!initImgui()) {
    sDelegate->shutdown();
    gdk::closeGDK();
    return -1;
  }

  if (global_settings != NULL && sDesc.uiOnly) {
    global_settings->rendering.skip_scene_render = true;
    global_settings->rendering.render_game_ui = false;
  }

  sDelegate->cliArgs(argc, argv);

  gdk::runGDK(&sLoop);

  imguiOverlay::shutdown();
  if (global_settings != NULL) {
    global_settings->process_sdl_event = NULL;
  }
  sDelegate->shutdown();
  gdk::closeGDK();
  return 0;
}

} // namespace editorCore
