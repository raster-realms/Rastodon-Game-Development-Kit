# The GDK's tools

    cmake -S . -B build -DRASTODON_TOOLS=ON
    cmake --build build --config Release --target m3d_viewer

They need the engine's GLES platform, on a desktop: they draw with OpenGL in an
SDL window. A game made with them beside it can still use another platform.

To build them on Windows and pack them into `dist/rastodon-tools-<version>-windows-x64.zip`,
which runs on any computer (`--engine <folder>` if the engine isn't in `rastodon/`):

    python tools/pack_windows.py

A new version: change the number in `VERSION`, write what is new on top of
`CHANGELOG.md`, commit, pack, and put the zip on a GitHub release with the tag
`v<version>`. The viewer has the version in its window's title.

## M3D viewer

Shows `.m3d` models: their materials, textures, animations, bones and size.

    m3d_viewer [model.m3d | folder]

- **One model:** *File > Open a model or a folder...*, and click it.
- **A folder of them:** go into the folder there and press *Open this folder*.
  The *Models* window lists every model in it and in the folders inside it.
  Click one to see it, or go through them with the up and down arrows. The
  field on top shows only the names with that text in them.
- **The view:** drag with the left button to turn, with the middle one to move,
  the wheel comes nearer.

## Editor core

`editor_core` is what the editors have in common, for making one of your own: a
window with the scene and [Dear ImGui](https://github.com/ocornut/imgui) over it
(`editor_host.h`), a file browser, icons, colour themes, an orbiting camera, and
editors of materials and asset lists. `m3d_viewer/main.cpp` shows how to start.

To take it in:

```cmake
set(RASTODON_TOOLS ON)
add_subdirectory(../gdk gdk)
add_executable(my_editor main.cpp)
target_link_libraries(my_editor editor_core)
rastodon_copy_runtime_dlls(my_editor)
```

Unlike a game, the editors reach past `gdk.h` into the engine's own headers.

`editor_core/3rdparty` has Dear ImGui and ImGuizmo, both under the MIT licence.
