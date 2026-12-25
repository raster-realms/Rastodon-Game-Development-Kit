# Tools

Easily build custom editors for your game with the GDK's **editor core**, and look at your models with the **M3D viewer**, which is made with it. Both are in the repository's `tools/` folder.

## Build your own editor

**Every game needs its own editor: for its levels, its tracks, its particles.** With the editor core, in `tools/editor_core`, you have one running in under 25 lines, and write only what is special in yours. It brings what every editor has to have: a window with the scene and [Dear ImGui](https://github.com/ocornut/imgui) over it, a file browser, icons, colour themes, an orbiting camera, and editors of materials and asset lists.

An editor is a class with the moments it needs:

```cpp
#include <editor_core/editor_host.h>
#include <gdk/gdk.h>
#include <imgui.h>

class MyEditor : public editorCore::EditorHostDelegate
{
public:
  void init() override { gdk::light::createSun(); }
  void drawUi() override
  {
    ImGui::Begin("My editor");
    ImGui::TextUnformatted("Hello");
    ImGui::End();
  }
};

int main(int argc, char** argv)
{
  static MyEditor editor;
  editorCore::EditorHostDesc desc;
  desc.title = "My editor";
  return editorCore::editorHostRun(argc, argv, desc, editor);
}
```

And its `CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.16)
project(my_editor CXX)
set(RASTODON_TOOLS ON)
add_subdirectory(../gdk gdk)
add_executable(my_editor main.cpp)
target_link_libraries(my_editor editor_core)
rastodon_copy_runtime_dlls(my_editor)
```

The other moments (each physics step, before and after a frame, the window being closed) are in `editor_core/editor_host.h`, and `m3d_viewer/main.cpp` is a whole tool made this way. Unlike a game, an editor can reach past `gdk.h` into the engine's own headers.

## M3D viewer

Shows `.m3d` models: their materials, textures, animations, bones and size.

![The M3D viewer: a folder of models, and the one chosen](img/m3d_viewer.png)

Start it with a model or a folder, or with nothing and open one from the menu:

```
m3d_viewer [model.m3d | folder]
```

- **One model:** *File > Open a model or a folder...*, and click it.
- **A folder of them:** go into the folder there and press *Open this folder*. The *Models* window lists every model in it and in the folders inside it. Click one to see it, or go through them with the up and down arrows. The field on top shows only the names with that text in them.
- **The view:** drag with the left button to turn, with the middle one to move; the wheel comes nearer.

The panel on the left has a part for each thing in the model:

| Part | What it shows |
|---|---|
| Model | The file, and how many clips, materials and textures are in it |
| Textures | Each texture's name, size and channels |
| Mesh content | Vertices, triangles, bones, and the model's size |
| Scene | The objects the viewer made for it |
| Animation | The clips: choose one, play it, stop it, loop it |
| Materials | Each material's shader, textures and properties, with a preview |
| View | Lines for the bounds, normals, skeleton and light; the grid; the camera |
| Lighting | Where the light comes from, how strong it is, its shadow |

![The M3D viewer: a model's material](img/m3d_viewer_materials.png)

See [M3D loading notes](m3d-loading-notes.md) for what a game takes from a model, and [Materials](materials.md) for what the properties do.

## Building them

They are built with the GDK, on Windows or Linux:

```
cmake -S . -B build -DRASTODON_TOOLS=ON
cmake --build build --config Release --target m3d_viewer
```

They draw with OpenGL in a desktop window. The game you make with them can still run in the browser or on Android.

To build them on Windows and pack them into a zip that runs on any computer, `dist/rastodon-tools-<version>-windows-x64.zip`:

```
python tools/pack_windows.py
```
