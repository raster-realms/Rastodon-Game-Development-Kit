<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="art/rastodon_gdk_dark.svg">
    <img src="art/rastodon_gdk.svg" alt="Rastodon GDK" width="560">
  </picture>
</p>

# Rastodon GDK

The **Rastodon GDK** (Game Development Kit) is the open source kit for making games, small game prototypes, or other rasterized graphical applications. It runs on Rastodon, a feature rich, simple and robust game engine for desktop, web and mobile, by [Raster Realms](https://raster-realms.com/).

The GDK is inspired by projects like [Dark GDK](https://moddb.fandom.com/wiki/Dark_GDK): a game is plain function calls on objects you refer to by integer handles, with no framework to learn first.

The GDK is what a game is written against. The Rastodon engine under it is closed source for now and comes as a built library; it may become open source too at some point. We need to break it down into components first, and have each component be delivered separately.

Feedback and support are appreciated. Tell us what you make with it, what is missing and what gets in your way, in the [issues](https://github.com/raster-realms/Rastodon-Game-Development-Kit/issues). And if you like the work, you can support it:

[![ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/O5V42B9WB4)

If you wish to contribute as a developer, write to [team@raster-realms.com](mailto:team@raster-realms.com).


**[Read the manual](https://raster-realms.github.io/Rastodon-Game-Development-Kit/)**: every part of the GDK, with examples.

## Platforms

| Platform             | Draws with  | Built with                           |
| -------------------- | ----------- | ------------------------------------ |
| 🪟 Windows            | OpenGL      | Visual Studio 2019 or newer          |
| 🐧 Linux              | OpenGL      | GCC or Clang                         |
| 🌐 The browser        | WebGL 2     | [Emscripten](https://emscripten.org) |
| 🤖 Android 8 or newer | OpenGL ES 3 | the Android NDK                      |

A game's code is the same on all of them. How to build for the browser and Android is in the [engine's repository](https://github.com/raster-realms/Rastodon-Game-Engine/blob/main/platforms/README.md).

## How it fits together

- **The engine** (closed, a static library for each platform): rendering, physics, animation, sound, assets. Everything it offers is a plain C interface, so it does not care how a game is built, and other languages can use it too.
- **The GDK** (open, `gdk/`): the friendly layer over the engine, in namespaces such as `gdk::object`, `gdk::mesh`, `gdk::physics`. There is no GDK library: a game builds its sources however it likes, into the game itself or a library of its own.
- **Its types** (`gdk/gdk_types.h`): `gdk::Vec2`, `Vec3`, `Vec4`, `Quat` and `Basis`, plain floats with nothing included, so a game can keep the math it likes beside them.
- **The manual** (`site/pages/`, [read it online](https://raster-realms.github.io/Rastodon-Game-Development-Kit/)): a page per part of the GDK, in markdown, made into a website on every push.


## Good for AI agents or learning how to code

Back in the day, we used DarkGDK to learn how a game works - the loop, inputs, objects, etc. We try to bring that fun and joy of learning back. Start easily and go with your own pace. Experiment on a small scale, with no complicated setups. We think, it is great for beginner game programming, as we started that way back in the day. The GDK works well with AI coding agents too. You can learn with the agent too, as the code is simple and easy to read. This will make the experimentation process even more fun for some people. Here are a few benefits of using the Rastodon GDK, with AI:
- **It is small and all in one place.** The whole GDK is one header and one manual. An agent can read all of it before it writes a line, instead of guessing.
- **Objects are integer handles.** A model, a light, a texture is an `int` you get back and pass on. There are no classes to build up, ownership is simple and explicit.
- **The data is text.** Asset lists, materials, render pipelines and scenes are JSON, and shaders are text files. An agent can read and change them like code.
- **It runs from the command line, and says what went wrong.** A game is built and started with ordinary commands, and a mistake ends up in the log in words. An agent can try its own work and fix it.

## Features

- 🎬 **Scenes and objects**: make, find, move, turn and scale objects; group them into scenes saved as files, and link them to each other.
- 🧊 **Models**: load `.m3d` models, or make your own from triangles; change their vertices while the game runs.
- 🏃 **Animation**: skeletal animation of models, with clips to play, loop and blend.
- 🎨 **Materials, textures and shaders**: materials from JSON, your own shaders in GLSL or Slang.
- 💡 **Lighting**: point, spot and sun lights with shadows.
- 🌊 **Sky and water**: a sky picture or a procedural sky with a sun; a water plane that reflects it.
- 🖼️ **The picture**: render pipelines in JSON (comes with a differed one, and a simple one). You can define your own passes and create custom pipelines.
- ✨ **Effects**: particles, trails, billboards and decals.
- 🧲 **Physics**: rigid bodies, forces and joints.
- 💥 **Collision**: colliders, collision events, ray casts and queries for what is inside a sphere or a box.
- 🧭 **Movement**: splines, objects that follow paths, and navigation meshes to find a way across a level.
- 🚪 **Visibility**: rooms and portals, so only what can be seen is drawn.
- 🎮 **Input**: keyboard, mouse, game pads and touch.
- 🧰 **Your own editors, easily**: build custom tools for your game with the editor core, such as a level, track or particle editor. The window, camera, file browser, themes and material editor are ready; you write only what is special in yours. See [Tools](#tools).
- 🛠️ **Tools for making it**: debug lines and shapes, and picking objects with the mouse.
- 🔘 **Your own user interface**: draw it in a function of yours each frame.

## Your first GDK game

On Windows you need Visual Studio (2019 or newer) and CMake; the engine brings SDL2 and GLEW with it. On Linux, SDL2, GLEW and PulseAudio come from the system's packages.

**1. Get the GDK, and the engine inside it, in `rastodon/`:**

```
git clone https://github.com/raster-realms/Rastodon-Game-Development-Kit gdk
git clone https://github.com/raster-realms/Rastodon-Game-Engine gdk/rastodon
```

**2. Make a folder for your game beside `gdk`, with two files.**

`CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.16)
project(my_game CXX)
add_subdirectory(../gdk gdk)
add_executable(my_game main.cpp)
target_link_libraries(my_game gdk)
rastodon_copy_runtime_dlls(my_game)
```

`main.cpp`:

```cpp
#include <gdk/gdk.h>

using namespace gdk;

static int cube = 0;
static float seconds = 0.0f;

void update(float dt)
{
  seconds += dt;
  object::rotateObject(cube, Vec3(0.0f, seconds, seconds * 0.5f));
  if (input::keyDown(input::KEY_ESCAPE)) {
    stopGDK();
  }
}

int main()
{
  if (!initGDK(1280, 720, "My Game")) {
    return -1;
  }
  const int cubeMesh = mesh::createMeshCube(1.0f);
  const int red = material::createMaterial("red");
  material::setMaterialColor(red, Vec4(0.9f, 0.2f, 0.2f, 1.0f));
  material::setMeshMaterial(cubeMesh, red);
  cube = object::allocObjectId();
  object::createObject(cube, cubeMesh);
  light::createSun();
  light::setSunDirection(Vec3(-0.4f, -1.0f, -0.6f));
  positionCamera(Vec3(0.0f, 1.5f, 4.0f));
  pointCamera(Vec3(0.0f, 0.0f, 0.0f));
  runGDK(update);
  closeGDK();
  return 0;
}
```

**3. Build it and start it:**

```
cmake -S . -B build
cmake --build build --config Release
build\Release\my_game.exe
```

A red cube turns in the sunlight; Escape ends it. Everything the engine needs to draw is built into it, so there is no data folder to copy yet. Your own models, textures and sounds go in one, see [Init config](https://raster-realms.github.io/Rastodon-Game-Development-Kit/init-config.html). The [manual](https://raster-realms.github.io/Rastodon-Game-Development-Kit/) goes on from here, starting with the [Application lifecycle](https://raster-realms.github.io/Rastodon-Game-Development-Kit/application-lifecycle.html).

## Tools

### Easily build your own tools

**Every game needs its own editor, and with the editor core you can have one running in under 25 lines**: a level editor, a track editor, a particle editor, whatever your game needs. It brings what every editor has to have, so you write only what is special in yours:

- a window with your game's scene, and [Dear ImGui](https://github.com/ocornut/imgui) over it for the panels
- an orbiting camera, a file browser, icons and colour themes
- ready editors for materials and asset lists

An editor is one class with the moments it needs:

```cpp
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
```

The whole example, with its `CMakeLists.txt`, is in the manual: [Tools](https://raster-realms.github.io/Rastodon-Game-Development-Kit/tools.html#build-your-own-editor).

### M3D viewer

Made with the editor core, and an example of what it can do. It shows `.m3d` models, one or a whole folder of them: their materials, textures, animations, bones and size. [How to build and use it](https://raster-realms.github.io/Rastodon-Game-Development-Kit/tools.html).

![The M3D viewer: a folder of models, and the one chosen](site/pages/img/m3d_viewer.png)

![The M3D viewer: a model's material](site/pages/img/m3d_viewer_materials.png)

## Your own math

Conversions to your math can be added inside the GDK's types, with no cost at run time. Put them in a header of your own and name it with the compile definition `GDK_USER_CONFIG`, so that a newer GDK does not overwrite them. For glm:

```cpp
// my_gdk_config.h
#include <glm/glm.hpp>
#define GDK_VEC3_EXTRA                                     \
  Vec3(const glm::vec3& v) : x(v.x), y(v.y), z(v.z) {}      \
  operator glm::vec3() const { return glm::vec3(x, y, z); }
```

```cmake
target_compile_definitions(my_game PRIVATE GDK_USER_CONFIG="my_gdk_config.h")
```

Then `gdk::object::positionObject(ship, glm::vec3(1, 2, 3))` works, and `glm::vec3 p = gdk::object::objectPosition(ship);` too. `GDK_VEC2_EXTRA`, `GDK_VEC4_EXTRA`, `GDK_QUAT_EXTRA` and `GDK_BASIS_EXTRA` do the same for the other types.

## Style

Types are `ClassName`, functions and fields `methodName`, namespaces lowercase, constants `UPPER_CASE`.

## Licence

The GDK is under the [MIT licence](LICENSE): use it, change it and sell games made with it, open or closed, as long as the licence text stays with the GDK's source. The Rastodon engine itself is not covered by it; it comes with a licence of its own.
