#include "./imgui_overlay.h"
#include "./editor_icons.h"
#include "./editor_theme.h"

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl.h>
#include <ImGuizmo.h>

#include <GL/glew.h>
#include <SDL2/SDL.h>

namespace editorCore {
namespace imguiOverlay {

static bool sActive = false;
static CustomDrawFn sCustomDraw = NULL;

bool
init(SDL_Window* window, SDL_GLContext glContext)
{
  if (window == NULL || glContext == NULL) {
    return false;
  }

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  theme::init();
  addIconsToFont();

  if (glewGetString(GLEW_VERSION) == NULL) {
    const GLenum glewStatus = glewInit();
    if (glewStatus != GLEW_OK) {
      return false;
    }
  }

  if (!ImGui_ImplSDL2_InitForOpenGL(window, glContext)) {
    return false;
  }
  if (!ImGui_ImplOpenGL3_Init("#version 330")) {
    ImGui_ImplSDL2_Shutdown();
    return false;
  }

  sActive = true;
  return true;
}

void
shutdown()
{
  if (!sActive) {
    return;
  }
  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplSDL2_Shutdown();
  ImGui::DestroyContext();
  sActive = false;
}

bool
isActive()
{
  return sActive;
}

void
newFrame(SDL_Window* window)
{
  if (!sActive || window == NULL) {
    return;
  }
  ImGui_ImplOpenGL3_NewFrame();
  ImGui_ImplSDL2_NewFrame(window);
  ImGui::NewFrame();
  ImGuizmo::BeginFrame();
}

bool
processEvent(const SDL_Event& event)
{
  if (!sActive) {
    return false;
  }
  return ImGui_ImplSDL2_ProcessEvent(&event) != 0;
}

void
setCustomDraw(CustomDrawFn fn)
{
  sCustomDraw = fn;
}

void
drawGameOverlay()
{
  if (!sActive || sCustomDraw == NULL) {
    return;
  }
  sCustomDraw();
}

void
render()
{
  if (!sActive) {
    return;
  }
  theme::drawWindow();
  ImGui::Render();
  ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

} // namespace imguiOverlay
} // namespace editorCore
