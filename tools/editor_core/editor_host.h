#ifndef TOOLS_EDITOR_CORE_EDITOR_HOST_H_
#define TOOLS_EDITOR_CORE_EDITOR_HOST_H_

#include <stddef.h>

namespace gdk {
namespace ui {
class Painter;
}
} // namespace gdk

namespace editorCore {

struct EditorHostDesc
{
  const char* title = "Editor";
  const char* iniFilename = NULL;
  int width = 1280;
  int height = 720;
  bool docking = false;
  bool gpuPick = false;
  bool editorShaders = false;
  bool uiOnly = false;
};

/// The editor's code, run at set moments; give it to editorHostRun(). Override
/// what you need.
class EditorHostDelegate
{
public:
  virtual ~EditorHostDelegate() = default;

  /// The GDK is ready; the editor's interface isn't yet.
  virtual void init() {}
  /// After init: what the program was started with.
  virtual void cliArgs(int argc, char** argv) { (void)argc; (void)argv; }
  /// Before the GDK is closed.
  virtual void shutdown() {}
  /// Before each physics step; `dt` is the step's time.
  virtual void tick(float dt) { (void)dt; }
  /// The editor's windows (ImGui).
  virtual void drawUi() {}
  /// After drawUi, when it is known what the mouse is over.
  virtual void afterDraw() {}
  /// The window is being closed; false keeps it open. Asked every time it is;
  /// editorHostClose() closes it.
  virtual bool mayClose() { return true; }

  // for hosting a game inside, from the GDK's loop

  /// Every frame, also while the game is paused.
  virtual void beforeFrame() {}
  virtual void afterSceneUpdate() {}
  virtual void afterRender() {}
  /// The hosted game's own interface, at the frame's moment for it.
  virtual void drawGameUI(gdk::ui::Painter& ui) { (void)ui; }
};

/// Asks the window to close.
void editorHostClose();

/// Opens the editor's window and runs it until it is closed. The delegate has
/// to live until this returns.
int editorHostRun(int argc, char** argv, const EditorHostDesc& desc, EditorHostDelegate& delegate);

} // namespace editorCore

#endif
