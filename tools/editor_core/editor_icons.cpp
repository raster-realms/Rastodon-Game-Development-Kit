#include "./editor_icons.h"
#include "./editor_icons_sheet.h"

#include <engine/3rdparty/stb/stb_image.h>

#include <imgui.h>
#include <stdio.h>

namespace editorCore {

void
addIconsToFont()
{
  ImFontAtlas* atlas = ImGui::GetIO().Fonts;
  ImFont* font = atlas->AddFontDefault();

  const int cell = EDITOR_ICON_CELL;
  int width = 0, height = 0, channels = 0;
  unsigned char* sheet = stbi_load_from_memory(EDITOR_ICONS_PNG, (int)sizeof(EDITOR_ICONS_PNG), &width, &height, &channels, 4);
  if (sheet != NULL && (width != cell * EDITOR_ICON_COUNT || height != cell)) {
    stbi_image_free(sheet);
    sheet = NULL;
  }
  if (sheet == NULL) { // (the texts work without them)
    printf("editor_icons_sheet.h is not the one editor_icons.h was made with\n");
    return;
  }

  int rects[EDITOR_ICON_COUNT];
  for (int i = 0; i < EDITOR_ICON_COUNT; ++i) {
    rects[i] = atlas->AddCustomRectFontGlyph(font, (ImWchar)(EDITOR_ICON_FIRST + i), cell, cell, (float)cell + 1.0f);
  }
  unsigned char* pixels = NULL;
  int atlasWidth = 0, atlasHeight = 0;
  atlas->GetTexDataAsRGBA32(&pixels, &atlasWidth, &atlasHeight); // (builds it)
  for (int i = 0; i < EDITOR_ICON_COUNT; ++i) {
    const ImFontAtlasCustomRect* rect = atlas->GetCustomRectByIndex(rects[i]);
    for (int y = 0; y < cell; ++y) {
      for (int x = 0; x < cell; ++x) {
        unsigned char* to = pixels + ((rect->Y + y) * atlasWidth + rect->X + x) * 4;
        to[0] = to[1] = to[2] = 255;
        to[3] = sheet[(y * width + i * cell + x) * 4 + 3];
      }
    }
  }
  stbi_image_free(sheet);
}

} // namespace editorCore
