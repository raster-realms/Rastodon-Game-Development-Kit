// Written by make_editor_icons.py, change it there.
#ifndef TOOLS_EDITOR_CORE_EDITOR_ICONS_H_
#define TOOLS_EDITOR_CORE_EDITOR_ICONS_H_

// An icon is a part of a text: ImGui::Button(ICON_SAVE " Save")
#define EDITOR_ICON_COUNT 63
#define EDITOR_ICON_CELL 13
#define EDITOR_ICON_FIRST 0xe000

#define ICON_OPEN "\xee\x80\x80"
#define ICON_SAVE "\xee\x80\x81"
#define ICON_NEW "\xee\x80\x82"
#define ICON_IMPORT "\xee\x80\x83"
#define ICON_EXPORT "\xee\x80\x84"
#define ICON_ADD "\xee\x80\x85"
#define ICON_DELETE "\xee\x80\x86"
#define ICON_DUPLICATE "\xee\x80\x87"
#define ICON_UNDO "\xee\x80\x88"
#define ICON_REDO "\xee\x80\x89"
#define ICON_REFRESH "\xee\x80\x8a"
#define ICON_CLOSE "\xee\x80\x8b"
#define ICON_UP "\xee\x80\x8c"
#define ICON_SEARCH "\xee\x80\x8d"
#define ICON_PLAY "\xee\x80\x8e"
#define ICON_PAUSE "\xee\x80\x8f"
#define ICON_STOP "\xee\x80\x90"
#define ICON_RESTART "\xee\x80\x91"
#define ICON_EYE "\xee\x80\x92"
#define ICON_EYE_OFF "\xee\x80\x93"
#define ICON_MOVE "\xee\x80\x94"
#define ICON_ROTATE "\xee\x80\x95"
#define ICON_SCALE "\xee\x80\x96"
#define ICON_WORLD "\xee\x80\x97"
#define ICON_OBJECT "\xee\x80\x98"
#define ICON_MESH "\xee\x80\x99"
#define ICON_TEXTURE "\xee\x80\x9a"
#define ICON_MATERIAL "\xee\x80\x9b"
#define ICON_CODE "\xee\x80\x9c"
#define ICON_SHADER "\xee\x80\x9d"
#define ICON_PROGRAM "\xee\x80\x9e"
#define ICON_LINK "\xee\x80\x9f"
#define ICON_UNLINK "\xee\x80\xa0"
#define ICON_TREE "\xee\x80\xa1"
#define ICON_PARENT "\xee\x80\xa2"
#define ICON_SETTINGS "\xee\x80\xa3"
#define ICON_TOOLS "\xee\x80\xa4"
#define ICON_THEME "\xee\x80\xa5"
#define ICON_LIGHT "\xee\x80\xa6"
#define ICON_CAMERA "\xee\x80\xa7"
#define ICON_FRAME "\xee\x80\xa8"
#define ICON_GRID "\xee\x80\xa9"
#define ICON_CURSOR "\xee\x80\xaa"
#define ICON_SELECT "\xee\x80\xab"
#define ICON_ANIMATION "\xee\x80\xac"
#define ICON_BONE "\xee\x80\xad"
#define ICON_PHYSICS "\xee\x80\xae"
#define ICON_DECAL "\xee\x80\xaf"
#define ICON_SPLINE "\xee\x80\xb0"
#define ICON_SOUND "\xee\x80\xb1"
#define ICON_EFFECT "\xee\x80\xb2"
#define ICON_PLAYER "\xee\x80\xb3"
#define ICON_LIST "\xee\x80\xb4"
#define ICON_COMBINE "\xee\x80\xb5"
#define ICON_INTERSECT "\xee\x80\xb6"
#define ICON_DIFFERENCE "\xee\x80\xb7"
#define ICON_XOR "\xee\x80\xb8"
#define ICON_WELD "\xee\x80\xb9"
#define ICON_NORMAL_OUT "\xee\x80\xba"
#define ICON_NORMAL_IN "\xee\x80\xbb"
#define ICON_DECIMATE "\xee\x80\xbc"
#define ICON_SMOOTH "\xee\x80\xbd"
#define ICON_INFO "\xee\x80\xbe"

namespace editorCore {

// Adds the icons to the font. After ImGui::CreateContext, before the first frame.
void addIconsToFont();

} // namespace editorCore

#endif
