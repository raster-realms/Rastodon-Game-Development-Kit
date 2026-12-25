#include "./editor_viewport.h"

#include <gdk/gdk.h>
#include <imgui_internal.h>
#include <ImGuizmo.h>

namespace editorCore {

void
editorViewportSet(EditorViewport& vp, float x, float y, float w, float h)
{
  vp.min = ImVec2(x, y);
  vp.max = ImVec2(x + w, y + h);
  vp.valid = w > 1.0f && h > 1.0f;
  if (vp.valid) {
    gdk::setGpuPickViewport(x, y, w, h);
  } else {
    gdk::clearGpuPickViewport();
  }
}

void
editorViewportClear(EditorViewport& vp)
{
  vp.valid = false;
  vp.viewGizmoValid = false;
  gdk::clearGpuPickViewport();
}

bool
editorViewportContains(const EditorViewport& vp, const ImVec2& p)
{
  if (!vp.valid) {
    return false;
  }
  return p.x >= vp.min.x && p.x <= vp.max.x && p.y >= vp.min.y && p.y <= vp.max.y;
}

bool
editorViewportDrawScene(EditorViewport& vp, bool gizmoPassthrough)
{
  const ImVec2 avail = ImGui::GetContentRegionAvail();
  const float canvasW = avail.x > 1.0f ? avail.x : 1.0f;
  const float canvasH = avail.y > 1.0f ? avail.y : 1.0f;
  ImVec2 canvasMin;
  ImVec2 canvasMax;
  if (gizmoPassthrough) {
    canvasMin = ImGui::GetCursorScreenPos();
    canvasMax = ImVec2(canvasMin.x + canvasW, canvasMin.y + canvasH);
    ImGui::ItemSize(ImVec2(canvasW, canvasH));
  } else {
    const ImGuiButtonFlags canvasButtons =
      ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight |
      ImGuiButtonFlags_MouseButtonMiddle;
    ImGui::InvisibleButton(
      "##scene_canvas", ImVec2(canvasW, canvasH), canvasButtons);
    canvasMin = ImGui::GetItemRectMin();
    canvasMax = ImGui::GetItemRectMax();
  }

  editorViewportSet(vp,
                      canvasMin.x,
                      canvasMin.y,
                      canvasMax.x - canvasMin.x,
                      canvasMax.y - canvasMin.y);

  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->AddRectFilled(canvasMin, canvasMax, IM_COL32(8, 8, 10, 255));
  const unsigned int tex = gdk::screenColorTextureId();
  if (tex != 0) {
    dl->AddImage((ImTextureID)(intptr_t)tex,
                 canvasMin,
                 canvasMax,
                 ImVec2(0.0f, 1.0f),
                 ImVec2(1.0f, 0.0f));
  }
  return vp.valid;
}

void
editorViewportSetGizmoRect(const EditorViewport& vp)
{
  if (vp.valid) {
    ImGuizmo::SetRect(vp.min.x,
                      vp.min.y,
                      vp.max.x - vp.min.x,
                      vp.max.y - vp.min.y);
    return;
  }
  const ImGuiIO& io = ImGui::GetIO();
  ImGuizmo::SetRect(0.0f, 0.0f, io.DisplaySize.x, io.DisplaySize.y);
}

} // namespace editorCore
