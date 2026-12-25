#include "./editor_theme.h"
#include "./editor_icons.h"

#include <SDL2/SDL.h>
#include <imgui.h>
#include <stdio.h>
#include <string.h>
#include <string>

namespace editorCore {
namespace theme {

enum
{
  BACKGROUND,
  CONTROLS,
  HIGHLIGHT,
  TEXT,
  COLOR_COUNT
};

static const char* const NAMES[COLOR_COUNT] = { "background", "controls", "highlight", "text" };

struct Theme
{
  const char* name;
  unsigned int colors[COLOR_COUNT];
};
static const Theme THEMES[] = { // the first is the one an editor starts with
  { "Rastodon", { 0x1d1e1e, 0x353837, 0x3f8f60, 0xe2e5e3 } },
  { "Forest", { 0x17211c, 0x2a3d33, 0x4a9d68, 0xe0eae2 } },
  { "Ocean", { 0x1b1f25, 0x323a45, 0x3d7fc0, 0xe1e6ec } },
  { "Ember", { 0x201d1b, 0x3b3530, 0xbc7430, 0xebe5de } },
};

static ImVec4 s_colors[COLOR_COUNT];
static bool s_window = false;

static ImVec4
rgb(unsigned int hex)
{
  return ImVec4(((hex >> 16) & 255) / 255.0f, ((hex >> 8) & 255) / 255.0f, (hex & 255) / 255.0f, 1.0f);
}

static ImVec4
mix(const ImVec4& a, const ImVec4& b, float t)
{
  return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, 1.0f);
}

static ImVec4
fade(const ImVec4& c, float alpha)
{
  return ImVec4(c.x, c.y, c.z, alpha);
}

// beside the program, wherever it was started from
static std::string
colorFile()
{
  char* dir = SDL_GetBasePath();
  const std::string path = std::string(dir != NULL ? dir : "") + "editor_colors.txt";
  SDL_free(dir);
  return path;
}

static void
takeTheme(const Theme& theme)
{
  for (int i = 0; i < COLOR_COUNT; ++i) {
    s_colors[i] = rgb(theme.colors[i]);
  }
}

static void
readColors()
{
  takeTheme(THEMES[0]);
  FILE* file = fopen(colorFile().c_str(), "r");
  if (file == NULL) {
    return;
  }
  char name[32];
  unsigned int hex = 0;
  while (fscanf(file, "%31s %x", name, &hex) == 2) {
    for (int i = 0; i < COLOR_COUNT; ++i) {
      if (strcmp(name, NAMES[i]) == 0) {
        s_colors[i] = rgb(hex);
      }
    }
  }
  fclose(file);
}

static void
writeColors()
{
  FILE* file = fopen(colorFile().c_str(), "w");
  if (file == NULL) {
    return;
  }
  for (int i = 0; i < COLOR_COUNT; ++i) {
    const ImVec4& c = s_colors[i];
    fprintf(file, "%s %02x%02x%02x\n", NAMES[i], (int)(c.x * 255.0f + 0.5f), (int)(c.y * 255.0f + 0.5f),
            (int)(c.z * 255.0f + 0.5f));
  }
  fclose(file);
}

// every colour of the style, out of the four
static void
applyColors()
{
  const ImVec4 black(0.0f, 0.0f, 0.0f, 1.0f), white(1.0f, 1.0f, 1.0f, 1.0f);
  const ImVec4& back = s_colors[BACKGROUND];
  const ImVec4& button = s_colors[CONTROLS];
  const ImVec4& green = s_colors[HIGHLIGHT];
  const ImVec4& text = s_colors[TEXT];
  // the surfaces, from the back to the front
  const ImVec4 night = mix(back, black, 0.27f);
  const ImVec4 raised = mix(back, button, 0.25f);
  const ImVec4 field = mix(back, button, 0.50f);
  const ImVec4 fieldHover = mix(back, button, 0.92f);
  const ImVec4 buttonHover = mix(button, text, 0.08f);
  const ImVec4 edge = mix(button, text, 0.02f);
  // only what is on, selected or being touched has the highlight colour
  const ImVec4 moss = mix(green, black, 0.25f);
  const ImVec4 leaf = mix(green, white, 0.30f);
  const ImVec4 amber = rgb(0xf2b544);

  ImVec4* c = ImGui::GetStyle().Colors;
  c[ImGuiCol_Text] = text;
  c[ImGuiCol_TextDisabled] = mix(text, back, 0.45f);
  c[ImGuiCol_TextSelectedBg] = fade(green, 0.45f);

  c[ImGuiCol_WindowBg] = fade(back, 0.97f);
  c[ImGuiCol_ChildBg] = fade(night, 0.0f);
  c[ImGuiCol_PopupBg] = fade(night, 0.98f);
  c[ImGuiCol_MenuBarBg] = night;
  c[ImGuiCol_Border] = edge;
  c[ImGuiCol_BorderShadow] = fade(night, 0.0f);
  c[ImGuiCol_TitleBg] = night;
  c[ImGuiCol_TitleBgActive] = raised;
  c[ImGuiCol_TitleBgCollapsed] = fade(night, 0.75f);
  c[ImGuiCol_ModalWindowDimBg] = fade(black, 0.60f);
  c[ImGuiCol_NavWindowingDimBg] = fade(black, 0.40f);

  c[ImGuiCol_FrameBg] = field;
  c[ImGuiCol_FrameBgHovered] = fieldHover;
  c[ImGuiCol_FrameBgActive] = button;

  c[ImGuiCol_Button] = button;
  c[ImGuiCol_ButtonHovered] = buttonHover;
  c[ImGuiCol_ButtonActive] = moss;

  // lists, tree nodes, menus
  c[ImGuiCol_Header] = fade(moss, 0.75f);
  c[ImGuiCol_HeaderHovered] = buttonHover;
  c[ImGuiCol_HeaderActive] = moss;

  c[ImGuiCol_CheckMark] = leaf;
  c[ImGuiCol_SliderGrab] = green;
  c[ImGuiCol_SliderGrabActive] = leaf;

  c[ImGuiCol_ScrollbarBg] = fade(night, 0.60f);
  c[ImGuiCol_ScrollbarGrab] = button;
  c[ImGuiCol_ScrollbarGrabHovered] = buttonHover;
  c[ImGuiCol_ScrollbarGrabActive] = green;

  c[ImGuiCol_Separator] = edge;
  c[ImGuiCol_SeparatorHovered] = fade(green, 0.80f);
  c[ImGuiCol_SeparatorActive] = leaf;
  c[ImGuiCol_ResizeGrip] = fade(buttonHover, 0.50f);
  c[ImGuiCol_ResizeGripHovered] = fade(green, 0.70f);
  c[ImGuiCol_ResizeGripActive] = leaf;

  c[ImGuiCol_Tab] = raised;
  c[ImGuiCol_TabHovered] = green;
  c[ImGuiCol_TabActive] = moss;
  c[ImGuiCol_TabUnfocused] = mix(back, button, 0.10f);
  c[ImGuiCol_TabUnfocusedActive] = fieldHover;

  c[ImGuiCol_TableHeaderBg] = field;
  c[ImGuiCol_TableBorderStrong] = edge;
  c[ImGuiCol_TableBorderLight] = field;
  c[ImGuiCol_TableRowBg] = fade(night, 0.0f);
  c[ImGuiCol_TableRowBgAlt] = fade(white, 0.025f);

  c[ImGuiCol_PlotLines] = leaf;
  c[ImGuiCol_PlotLinesHovered] = amber;
  c[ImGuiCol_PlotHistogram] = green;
  c[ImGuiCol_PlotHistogramHovered] = amber;

  c[ImGuiCol_DragDropTarget] = amber;
  c[ImGuiCol_NavHighlight] = leaf;
  c[ImGuiCol_NavWindowingHighlight] = fade(text, 0.70f);
}

void
init()
{
  ImGui::StyleColorsDark();
  ImGuiStyle& style = ImGui::GetStyle();

  style.WindowRounding = 6.0f;
  style.ChildRounding = 4.0f;
  style.FrameRounding = 4.0f;
  style.PopupRounding = 4.0f;
  style.ScrollbarRounding = 6.0f;
  style.GrabRounding = 3.0f;
  style.TabRounding = 4.0f;
  style.WindowBorderSize = 1.0f;
  style.FrameBorderSize = 0.0f;

  readColors();
  applyColors();
}

void
menuItem()
{
  if (ImGui::MenuItem(ICON_THEME " Theme", NULL, s_window)) {
    s_window = !s_window;
  }
}

void
drawWindow()
{
  if (!s_window) {
    return;
  }
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos(ImVec2(screen.x * 0.5f, screen.y * 0.4f), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
  if (ImGui::Begin("Theme", &s_window, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoDocking)) {
    bool changed = false, done = false;
    ImGui::TextDisabled("Themes");
    for (int i = 0; i < IM_ARRAYSIZE(THEMES); ++i) {
      if (i > 0) {
        ImGui::SameLine();
      }
      if (ImGui::Button(THEMES[i].name, ImVec2(80.0f, 0.0f))) {
        takeTheme(THEMES[i]);
        changed = done = true;
      }
    }
    ImGui::Separator();
    ImGui::TextDisabled("Colors");
    static const char* const LABELS[COLOR_COUNT] = { "Background", "Controls", "Highlight", "Text" };
    for (int i = 0; i < COLOR_COUNT; ++i) {
      changed |= ImGui::ColorEdit3(LABELS[i], &s_colors[i].x, ImGuiColorEditFlags_DisplayHex);
      done |= ImGui::IsItemDeactivatedAfterEdit();
    }
    if (changed) {
      applyColors();
    }
    if (done) { // (not on every step of a drag)
      writeColors();
    }
  }
  ImGui::End();
}

void
pushOnButton()
{
  ImGui::PushStyleColor(ImGuiCol_Button, mix(s_colors[HIGHLIGHT], ImVec4(0.0f, 0.0f, 0.0f, 1.0f), 0.25f));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, s_colors[HIGHLIGHT]);
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, s_colors[HIGHLIGHT]);
}

void
popOnButton()
{
  ImGui::PopStyleColor(3);
}

void
sameLineIfFits(const char* label)
{
  const float width = ImGui::CalcTextSize(label, NULL, true).x +
                      ImGui::GetStyle().FramePadding.x * 2.0f;
  const float right =
    ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;
  if (ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + width <=
      right) {
    ImGui::SameLine();
  }
}

bool
wrappedButton(const char* label)
{
  sameLineIfFits(label);
  return ImGui::Button(label);
}

} // namespace theme
} // namespace editorCore
