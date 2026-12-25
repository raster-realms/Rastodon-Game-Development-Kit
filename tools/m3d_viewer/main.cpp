#include "../editor_core/editor_host.h"

#include "./viewer.h"
#include "./viewer_ui.h"

#include <engine/platf.h>

#include <string.h>

namespace {

class M3dViewer : public editorCore::EditorHostDelegate
{
public:
  void init() override
  {
    m3dViewerInit(m_state);
    m3dViewerSetupScene(m_state);
  }

  void cliArgs(int argc, char** argv) override
  {
    if (argc > 1 && argv[1] != NULL && argv[1][0] != '\0') {
      strncpy(m_state.pathInput, argv[1], sizeof(m_state.pathInput) - 1);
      m_state.pathInput[sizeof(m_state.pathInput) - 1] = '\0';
      if (platf::is_folder(argv[1])) {
        m3dViewerOpenFolder(m_state, argv[1]);
      } else {
        m3dViewerLoad(m_state, argv[1], 0);
      }
    }
  }

  void shutdown() override { m3dViewerShutdown(m_state); }
  void tick(float dt) override { m3dViewerTick(m_state, dt); }
  void drawUi() override { m3dViewerUiDraw(m_state); }
  void afterDraw() override { m3dViewerHandleCamera(m_state); }

private:
  M3dViewerState m_state;
};

} // namespace

int
main(int argc, char** argv)
{
  static M3dViewer viewer;
  editorCore::EditorHostDesc desc;
  desc.title = "M3D Viewer " TOOLS_VERSION;
  return editorCore::editorHostRun(argc, argv, desc, viewer);
}
