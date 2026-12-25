#ifndef TOOLS_EDITOR_CORE_IMGUI_OVERLAY_H_
#define TOOLS_EDITOR_CORE_IMGUI_OVERLAY_H_

#include <SDL2/SDL_events.h>

struct SDL_Window;
typedef void* SDL_GLContext;

namespace editorCore {
namespace imguiOverlay {

bool init(SDL_Window* window, SDL_GLContext glContext);
void shutdown();
bool isActive();

void newFrame(SDL_Window* window);
bool processEvent(const SDL_Event& event);
typedef void (*CustomDrawFn)(void);
void setCustomDraw(CustomDrawFn fn);
void drawGameOverlay();
void render();

} // namespace imguiOverlay
} // namespace editorCore

#endif
