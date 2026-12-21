# Cube example

A whole game in one file: a window, a red cube turning in the sunlight, and Escape to end it.

```cpp
#include <gdk/gdk.h>

static int cube = 0;
static float seconds = 0.0f;

void update(float dt)
{
  seconds += dt;
  gdk::object::rotateObject(cube, gdk::Vec3(0.0f, seconds, seconds * 0.5f));
  if (gdk::input::keyDown(gdk::input::KEY_ESCAPE)) {
    gdk::stopGDK();
  }
}

int main()
{
  if (!gdk::initGDK(1280, 720, "My Game")) {
    return -1;
  }
  const int mesh = gdk::mesh::createMeshCube(1.0f);
  const int red = gdk::material::createMaterial("red");
  gdk::material::setMaterialColor(red, gdk::Vec4(0.9f, 0.2f, 0.2f, 1.0f));
  gdk::material::setMeshMaterial(mesh, red);
  cube = gdk::object::allocObjectId();
  gdk::object::createObject(cube, mesh);
  gdk::light::createSun();
  gdk::light::setSunDirection(gdk::Vec3(-0.4f, -1.0f, -0.6f));
  gdk::positionCamera(gdk::Vec3(0.0f, 1.5f, 4.0f));
  gdk::pointCamera(gdk::Vec3(0.0f, 0.0f, 0.0f));
  gdk::runGDK(update);
  gdk::closeGDK();
  return 0;
}
```

What each part does:

| Lines | What they do |
|-------|--------------|
| `gdk::initGDK(1280, 720, "My Game")` | Opens the window. With only a size and a title, everything else takes its default, see [Init config](init-config.md). |
| `gdk::mesh::createMeshCube(1.0f)` | Makes a cube, one unit on each side, as a mesh: a shape that objects can use. See [Meshes](meshes.md). |
| `createMaterial`, `setMaterialColor`, `setMeshMaterial` | A material says how a surface looks; this one is red, and the cube's mesh uses it. See [Materials](materials.md). |
| `allocObjectId`, `createObject` | An object is a thing in the world. It gets a handle, a number, and the mesh it is drawn with. See [Objects](objects.md). |
| `createSun`, `setSunDirection` | Sunlight, falling down and away from the camera. See [Lights](lights.md). |
| `positionCamera`, `pointCamera` | Where the camera stands and what it looks at. See [Camera](camera.md). |
| `gdk::runGDK(update)` | Runs the frames, calling `update` in each one, until `stopGDK`. See [Application lifecycle](application-lifecycle.md). |
| `rotateObject` in `update` | Turns the cube a bit more each frame, by the time that has passed: angles are in radians. |
| `keyDown(gdk::input::KEY_ESCAPE)` | Ends the game on Escape. See [Input](input.md). |

## Building it

Get the GDK, with the engine in its `rastodon` folder:

```
git clone https://github.com/raster-realms/Rastodon-Game-Development-Kit gdk
git clone https://github.com/raster-realms/Rastodon-Game-Engine gdk/rastodon
```

Beside `gdk`, make a folder for the game with `main.cpp` and this `CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.16)
project(my_game CXX)
add_subdirectory(../gdk gdk)
add_executable(my_game main.cpp)
target_link_libraries(my_game gdk)
rastodon_copy_runtime_dlls(my_game)
```

Then, in that folder:

```
cmake -S . -B build
cmake --build build --config Release
build\Release\my_game.exe
```

Everything the engine needs to draw is built into it, so this game needs no data folder. Your own models, textures and sounds go in one, see [Init config](init-config.md).
