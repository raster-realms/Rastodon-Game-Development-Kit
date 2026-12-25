#pragma once

#include <engine/structs/string.h>

namespace editorCore {

void normalizeShaderPreviewText(structs::string& text);
void drawShaderSourceView(const char* text, const char* childId, float height);

} // namespace editorCore
