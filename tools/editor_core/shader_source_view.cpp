#include "./shader_source_view.h"

#include <imgui.h>

#include <ctype.h>
#include <stdio.h>
#include <string.h>

namespace editorCore {
namespace {

struct HighlightState {
  bool inBlockComment;
};

struct LineMetrics {
  int lineCount;
  float contentWidth;
};

static bool
isIdentChar(char c)
{
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
         (c >= '0' && c <= '9') || c == '_';
}

static bool
isGlslKeyword(const char* s, int len)
{
  static const char* kKeywords[] = {
    "attribute", "bool", "break", "bvec2", "bvec3", "bvec4", "case",
    "const",     "continue", "default", "discard", "do", "double", "else",
    "false",     "float", "for", "highp", "if", "in", "inout", "int",
    "invariant", "ivec2", "ivec3", "ivec4", "layout", "lowp", "mat2",
    "mat3",      "mat4", "mediump", "out", "precision", "return", "sampler2D",
    "sampler2DShadow", "sampler3D", "samplerCube", "struct", "switch",
    "true",      "uint", "uniform", "uvec2", "uvec3", "uvec4", "varying",
    "vec2",      "vec3", "vec4", "void", "while",
  };
  if (len <= 0) {
    return false;
  }
  for (int i = 0; i < (int)(sizeof(kKeywords) / sizeof(kKeywords[0])); ++i) {
    const char* kw = kKeywords[i];
    int kwLen = (int)strlen(kw);
    if (kwLen == len && strncmp(s, kw, (size_t)len) == 0) {
      return true;
    }
  }
  return false;
}

static ImU32
colorU32(float r, float g, float b, float a)
{
  return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, a));
}

static const char*
lineStartAt(const char* text, int lineIndex)
{
  const char* p = text;
  for (int i = 0; i < lineIndex && p != NULL && *p != '\0'; ++i) {
    p = strchr(p, '\n');
    if (p != NULL) {
      ++p;
    }
  }
  return p;
}

static const char*
trimLineEnd(const char* lineStart, const char* lineEnd)
{
  while (lineEnd > lineStart && lineEnd[-1] == '\r') {
    --lineEnd;
  }
  return lineEnd;
}

static LineMetrics
measureText(const char* text)
{
  LineMetrics metrics;
  metrics.lineCount = 0;
  metrics.contentWidth = 0.0f;
  if (text == NULL || text[0] == '\0') {
    return metrics;
  }

  metrics.lineCount = 1;
  for (const char* p = text; *p != '\0'; ++p) {
    if (*p == '\n') {
      ++metrics.lineCount;
    }
  }

  for (int i = 0; i < metrics.lineCount; ++i) {
    const char* ls = lineStartAt(text, i);
    if (ls == NULL) {
      break;
    }
    const char* le = strchr(ls, '\n');
    if (le == NULL) {
      le = ls + strlen(ls);
    }
    le = trimLineEnd(ls, le);
    const float w = ImGui::CalcTextSize(ls, le).x;
    if (w > metrics.contentWidth) {
      metrics.contentWidth = w;
    }
  }
  return metrics;
}

static void
advanceBlockCommentState(const char* lineStart,
                         const char* lineEnd,
                         HighlightState& state)
{
  const char* p = lineStart;
  if (state.inBlockComment) {
    const char* close = strstr(p, "*/");
    if (close != NULL && close < lineEnd) {
      state.inBlockComment = false;
      p = close + 2;
    } else {
      return;
    }
  }
  while (p < lineEnd) {
    if (p + 1 < lineEnd && p[0] == '/' && p[1] == '/') {
      return;
    }
    if (p + 1 < lineEnd && p[0] == '/' && p[1] == '*') {
      const char* close = strstr(p + 2, "*/");
      if (close != NULL && close < lineEnd) {
        p = close + 2;
        continue;
      }
      state.inBlockComment = true;
      return;
    }
    if (p[0] == '"') {
      const char* end = p + 1;
      while (end < lineEnd && *end != '"') {
        if (*end == '\\' && end + 1 < lineEnd) {
          end += 2;
        } else {
          ++end;
        }
      }
      if (end < lineEnd && *end == '"') {
        ++end;
      }
      p = end;
      continue;
    }
    ++p;
  }
}

static void
drawColoredText(const char* start, const char* end, ImU32 color, bool sameLine)
{
  if (start == NULL || end == NULL || start >= end) {
    return;
  }
  if (sameLine) {
    ImGui::SameLine(0.0f, 0.0f);
  }
  ImGui::PushStyleColor(ImGuiCol_Text, color);
  ImGui::TextUnformatted(start, end);
  ImGui::PopStyleColor();
}

static void
drawHighlightedLine(const char* lineStart,
                    const char* lineEnd,
                    HighlightState& state)
{
  const ImU32 colDefault = ImGui::GetColorU32(ImGuiCol_Text);
  const ImU32 colComment = colorU32(0.45f, 0.50f, 0.55f, 1.0f);
  const ImU32 colKeyword = colorU32(0.55f, 0.75f, 1.0f, 1.0f);
  const ImU32 colPreproc = colorU32(1.0f, 0.65f, 0.35f, 1.0f);
  const ImU32 colNumber = colorU32(0.75f, 0.90f, 0.70f, 1.0f);
  const ImU32 colString = colorU32(0.65f, 0.90f, 0.65f, 1.0f);

  const char* p = lineStart;
  bool sameLine = false;

  if (state.inBlockComment) {
    const char* end = lineEnd;
    const char* close = strstr(p, "*/");
    if (close != NULL && close < lineEnd) {
      end = close + 2;
      state.inBlockComment = false;
    }
    drawColoredText(p, end, colComment, sameLine);
    sameLine = true;
    p = end;
  }

  while (p < lineEnd) {
    if (p + 1 < lineEnd && p[0] == '/' && p[1] == '/') {
      drawColoredText(p, lineEnd, colComment, sameLine);
      break;
    }
    if (p + 1 < lineEnd && p[0] == '/' && p[1] == '*') {
      const char* close = strstr(p + 2, "*/");
      if (close != NULL && close < lineEnd) {
        drawColoredText(p, close + 2, colComment, sameLine);
        sameLine = true;
        p = close + 2;
        continue;
      }
      drawColoredText(p, lineEnd, colComment, sameLine);
      state.inBlockComment = true;
      break;
    }
    if (p[0] == '"') {
      const char* end = p + 1;
      while (end < lineEnd && *end != '"') {
        if (*end == '\\' && end + 1 < lineEnd) {
          end += 2;
        } else {
          ++end;
        }
      }
      if (end < lineEnd && *end == '"') {
        ++end;
      }
      drawColoredText(p, end, colString, sameLine);
      sameLine = true;
      p = end;
      continue;
    }
    if (p[0] == '#') {
      drawColoredText(p, lineEnd, colPreproc, sameLine);
      break;
    }
    if (isdigit((unsigned char)p[0]) ||
        (p[0] == '.' && p + 1 < lineEnd && isdigit((unsigned char)p[1]))) {
      const char* end = p + 1;
      while (end < lineEnd && (isdigit((unsigned char)*end) || *end == '.' ||
                                *end == 'x' || *end == 'X' ||
                                (*end >= 'a' && *end <= 'f') ||
                                (*end >= 'A' && *end <= 'F'))) {
        ++end;
      }
      drawColoredText(p, end, colNumber, sameLine);
      sameLine = true;
      p = end;
      continue;
    }
    if (isIdentChar(p[0])) {
      const char* end = p + 1;
      while (end < lineEnd && isIdentChar(*end)) {
        ++end;
      }
      const ImU32 col =
        isGlslKeyword(p, (int)(end - p)) ? colKeyword : colDefault;
      drawColoredText(p, end, col, sameLine);
      sameLine = true;
      p = end;
      continue;
    }

    const char* end = p + 1;
    drawColoredText(p, end, colDefault, sameLine);
    sameLine = true;
    p = end;
  }
}

} // namespace

void
normalizeShaderPreviewText(structs::string& text)
{
  if (text.getLength() == 0) {
    return;
  }

  const char* src = text.cstr();
  structs::string out(text.getLength() + 1);
  char* dst = out.cstr();
  int write = 0;
  for (int i = 0; src[i] != '\0'; ++i) {
    if (src[i] == '\r') {
      if (src[i + 1] == '\n') {
        continue;
      }
      dst[write++] = '\n';
      continue;
    }
    dst[write++] = src[i];
  }
  dst[write] = '\0';
  text = out;
}

void
drawShaderSourceView(const char* text, const char* childId, float height)
{
  if (height < 80.0f) {
    height = 80.0f;
  }
  ImGui::BeginChild(childId,
                    ImVec2(0.0f, height),
                    true,
                    ImGuiWindowFlags_HorizontalScrollbar);
  if (text == NULL || text[0] == '\0') {
    ImGui::EndChild();
    return;
  }

  const LineMetrics metrics = measureText(text);
  ImGui::AlignTextToFramePadding();
  const float lineHeight = ImGui::GetTextLineHeightWithSpacing();
  const float gutterWidth = ImGui::CalcTextSize("99999 ").x + 8.0f;
  const float totalWidth = gutterWidth + metrics.contentWidth + 8.0f;
  const float totalHeight = (float)metrics.lineCount * lineHeight;

  ImGui::Dummy(ImVec2(totalWidth, totalHeight));

  const float scrollY = ImGui::GetScrollY();
  int firstLine = (int)(scrollY / lineHeight);
  if (firstLine < 0) {
    firstLine = 0;
  }
  if (firstLine >= metrics.lineCount) {
    firstLine = metrics.lineCount - 1;
  }
  if (firstLine < 0) {
    firstLine = 0;
  }

  const int visibleLines = (int)(height / lineHeight) + 2;
  int lastLine = firstLine + visibleLines;
  if (lastLine > metrics.lineCount) {
    lastLine = metrics.lineCount;
  }

  HighlightState state;
  state.inBlockComment = false;
  for (int i = 0; i < firstLine; ++i) {
    const char* ls = lineStartAt(text, i);
    if (ls == NULL) {
      break;
    }
    const char* le = strchr(ls, '\n');
    if (le == NULL) {
      le = ls + strlen(ls);
    }
    le = trimLineEnd(ls, le);
    advanceBlockCommentState(ls, le, state);
  }

  for (int lineNo = firstLine; lineNo < lastLine; ++lineNo) {
    const char* lineStart = lineStartAt(text, lineNo);
    if (lineStart == NULL) {
      break;
    }
    const char* lineEnd = strchr(lineStart, '\n');
    if (lineEnd == NULL) {
      lineEnd = lineStart + strlen(lineStart);
    }
    lineEnd = trimLineEnd(lineStart, lineEnd);

    ImGui::SetCursorPos(ImVec2(0.0f, (float)lineNo * lineHeight));
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%5d", lineNo + 1);
    ImGui::SameLine(0.0f, 8.0f);

    HighlightState lineState = state;
    drawHighlightedLine(lineStart, lineEnd, lineState);
    state = lineState;
  }

  ImGui::EndChild();
}

} // namespace editorCore
