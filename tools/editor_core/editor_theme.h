#ifndef TOOLS_EDITOR_CORE_EDITOR_THEME_H_
#define TOOLS_EDITOR_CORE_EDITOR_THEME_H_

namespace editorCore {
namespace theme {

// The Rastodon look of the editors: dark grey, the highlights in the logo's
// green. The whole style is mixed from four colours (background, controls,
// highlight, text). They are the same in all editors, kept in
// editor_colors.txt beside them.

// Reads the colours and sets the style. Once, after ImGui::CreateContext.
void init();

// The entry for an editor's top menu bar: it opens the theme window.
void menuItem();
// The window: ready themes, and the four colours to tune. The overlay draws it
// for every editor.
void drawWindow();

// A button that is switched on (a mode, a toggle). Push before the button,
// pop after it.
void pushOnButton();
void popOnButton();

// Rows that wrap in a narrow panel: the next item stays on the line if there is
// room for a button with this label, and a button placed that way.
void sameLineIfFits(const char* label);
bool wrappedButton(const char* label);

} // namespace theme
} // namespace editorCore

#endif
