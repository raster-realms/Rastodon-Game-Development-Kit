#ifndef TOOLS_EDITOR_CORE_EDITOR_VIEWPORT_H_
#define TOOLS_EDITOR_CORE_EDITOR_VIEWPORT_H_

#include <imgui.h>

namespace editorCore {

struct EditorViewport
{
  ImVec2 min;
  ImVec2 max;
  bool valid;
  ImVec2 viewGizmoMin;
  ImVec2 viewGizmoMax;
  bool viewGizmoValid;

  EditorViewport()
    : min(0.0f, 0.0f)
    , max(0.0f, 0.0f)
    , valid(false)
    , viewGizmoMin(0.0f, 0.0f)
    , viewGizmoMax(0.0f, 0.0f)
    , viewGizmoValid(false)
  {}
};

void editorViewportSet(EditorViewport& vp, float x, float y, float w, float h);
void editorViewportClear(EditorViewport& vp);
bool editorViewportContains(const EditorViewport& vp, const ImVec2& p);
bool editorViewportDrawScene(EditorViewport& vp, bool gizmoPassthrough);
void editorViewportSetGizmoRect(const EditorViewport& vp);

} // namespace editorCore

#endif
