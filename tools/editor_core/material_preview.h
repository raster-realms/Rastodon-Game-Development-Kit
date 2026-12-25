#pragma once

namespace editorCore {

struct MaterialEditor;

enum
{
  MATERIAL_PREVIEW_SHAPE_SPHERE = 0,
  MATERIAL_PREVIEW_SHAPE_CUBE = 1,
  MATERIAL_PREVIEW_SHAPE_PLANE = 2,
  MATERIAL_PREVIEW_SHAPE_COUNT
};

void materialPreviewInit();
void materialPreviewShutdown();
void materialPreviewDraw(MaterialEditor& ed, float dt);

} // namespace editorCore
