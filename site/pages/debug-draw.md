# Debug draw

Lines, points and wire shapes drawn into the scene for one frame, to see what your code is doing: where a ray goes, how big a collider is, which way an object faces.

Call the draw functions every frame you want to see the shape: in `update`, or in another [loop delegate](loop-delegate.md) moment up to `beforeRender`. A shape drawn once shows for one frame only. Shapes drawn later in a frame, in `afterRender`, `drawUI` or `afterFrame`, come after the scene is drawn and are thrown away with the frame.

To hide them all, in a finished game for example, call `gdk::debug::debugDrawOff()`; the draw calls can stay in the code.

## Turning it on and off

| Function | Description |
|----------|-------------|
| `void gdk::debug::debugDrawOn(void)` | Shows the debug shapes. |
| `void gdk::debug::debugDrawOff(void)` | Hides them; the draw functions then do nothing. |
| `int gdk::debug::debugDrawEnabled(void)` | `1` if they are shown. |

## What every draw function takes

Each draw function ends with the same optional values:

```cpp
float size = 2.0f;                   // the thickness of the lines, or the size of a point, in pixels
int xray = 0;                        // 1: seen through other objects; 0: hidden behind them
const gdk::Vec4& color = white;      // red, green, blue and opacity, each 0 to 1
```

## Lines and points

| Function | Description |
|----------|-------------|
| `void gdk::debug::drawPoint(const gdk::Vec3& pos, float size, int xray, const gdk::Vec4& color)` | A point. |
| `void gdk::debug::drawLine(const gdk::Vec3& v1, const gdk::Vec3& v2, float size, int xray, const gdk::Vec4& color, unsigned int drawFlags)` | A line from `v1` to `v2`. |
| `void gdk::debug::drawLines(const gdk::Vec3* segments, int lineCount, float size, int xray, const gdk::Vec4& color)` | Many lines at once, faster than one by one: `segments` holds two points for each line, `lineCount * 2` in all. |
| `void gdk::debug::drawVec(const gdk::Vec3& from, const gdk::Vec3& to, float size, int xray, const gdk::Vec4& color)` | An arrow from `from` to `to`: its last tenth is thicker. |
| `void gdk::debug::drawLineBasis(const gdk::Basis& bas, const gdk::Vec3& v1, const gdk::Vec3& v2, float size, int xray, const gdk::Vec4& color, unsigned int drawFlags)` | A line whose ends are given relative to `bas`: moved, turned and scaled with it. |
| `void gdk::debug::drawTriangle(const gdk::Vec3& v1, const gdk::Vec3& v2, const gdk::Vec3& v3, const gdk::Basis& bas, float size, int xray, const gdk::Vec4& color)` | A triangle's outline, its corners relative to `bas`. |

## Shapes

Most shapes are placed with a `gdk::Basis`: the shape is drawn at its position, turned by its rotation and stretched by its scale.

| Function | Description |
|----------|-------------|
| `void gdk::debug::drawBox(const gdk::Basis& bas, float size, int xray, const gdk::Vec4& color)` | A box 2 by 2 by 2 around `bas`'s position, stretched by its scale: a scale of `(1, 2, 0.5)` makes it 2 by 4 by 1. |
| `void gdk::debug::drawBoxExtents(const gdk::Vec3& vmin, const gdk::Vec3& vmax, float size, int xray, const gdk::Vec4& color)` | A box with sides along the axes, from its lowest corner `vmin` to its highest `vmax`. |
| `void gdk::debug::drawBasis(const gdk::Basis& bas, float size, int xray)` | The three axes of `bas`, 1 long: X red, Y green, Z blue. |
| `void gdk::debug::drawCircle(const gdk::Basis& bas, float radius, int segments, float size, int xray, const gdk::Vec4& color)` | A circle around `bas`, flat in its X and Y, made of `segments` straight pieces. |
| `void gdk::debug::drawSphere(const gdk::Basis& bas, float radius, int segments, float size, int xray, const gdk::Vec4& color)` | A sphere around `bas`, as three circles across each other. |
| `void gdk::debug::drawSphereAt(const gdk::Vec3& pos, float radius, int segments, float size, int xray, const gdk::Vec4& color)` | The same, at a position. |
| `void gdk::debug::drawCone(const gdk::Basis& bas, float radius, float height, int segments, float size, int xray, const gdk::Vec4& color)` | A cone: its round base around `bas`, flat in its X and Y, its tip `height` up its Z. |
| `void gdk::debug::drawCylinder(const gdk::Basis& bas, float radius, float height, int segments, float size, int xray, const gdk::Vec4& color)` | A cylinder: its bottom around `bas`, flat in its X and Y, `height` up its Z. |
| `void gdk::debug::drawFrustrum(const gdk::Basis& bas, float fovDeg, float znear, float zfar, float size, int xray, const gdk::Vec4& color)` | What a camera at `bas` sees: from `znear` to `zfar` ahead of it, `fovDeg` degrees wide and high. |
| `void gdk::debug::drawOrthoFrustrum(const gdk::Basis& bas, float halfWidth, float halfHeight, float znear, float zfar, float size, int xray, const gdk::Vec4& color)` | The same for a camera without perspective: a box `halfWidth` and `halfHeight` from its middle. |

## Line flags

`drawLine` and `drawLineBasis` take `drawFlags` last, for lines that are part of a tool's look rather than the game. Join them with `|`:

| Flag | What it does |
|------|--------------|
| `gdk::debug::DEBUG_DRAW_NONE` | Nothing: a usual line (the default). |
| `gdk::debug::DEBUG_DRAW_NO_SELECTION_TINT` | The line keeps its colour when its object is selected. |
| `gdk::debug::DEBUG_DRAW_NO_GPU_PICK` | The mouse can't pick the line. |
| `gdk::debug::DEBUG_DRAW_GRID_BACKGROUND` | Drawn as a background grid, behind the scene. |
| `gdk::debug::DEBUG_DRAW_DECORATIVE` | Both of the first two. |
| `gdk::debug::DEBUG_DRAW_GRID` | All three. |

## Measuring a frame

To find what makes your game slow, the GDK can measure how long each part of a frame takes. Measuring costs a little time each frame, so it is off until you switch it on.

| Function | Description |
|----------|-------------|
| `void gdk::debug::statsOn(void)` | Starts measuring each frame. |
| `void gdk::debug::statsOff(void)` | Stops it. |
| `int gdk::debug::statsEnabled(void)` | `1` if it is measuring. |
| `int gdk::debug::getStats(gdk::debug::Stats& stats)` | Fills `stats` with the last whole frame's times. Returns `0`, and leaves `stats` as it is, when there is none yet: when measuring is off, in the frame you switched it on, and in web builds, which can't measure. |

The times are in milliseconds of CPU time: the time your game's code and the engine take to do the work and hand it to the graphics card. The graphics card's own time, and waiting for the screen, are not in them.

```cpp
struct Stats
{
  float frameMs;      // the whole frame, without waiting for the screen
  float objectsMs;    // the objects' own updates, before and after physics, in all the frame's steps
  float collisionMs;  // finding what touches what, in all the frame's steps
  float physicsMs;    // moving the physics bodies, in all the frame's steps
  float renderMs;     // drawing the scene: all the passes below, and afterRender
  float uiMs;         // drawing the user interface, with drawUI

  // the render passes, by name; 0 for a pass that did not run, or is not in the pipeline
  float shadowsMs;
  float gbufferMs;
  float giBakeMs;
  float lightsMs;
  float ssaoGiMs;
  float bloomMs;
  float skyMs;
  float composeMs;
  float antialiasMs;
  float displayMs;
  float gamePassesMs; // all your own passes together
};
```

What is left of `frameMs` after the rest is your own code: `update` and your other loop delegate moments.

One frame's times jump about, so add them up over many frames and show the average:

```cpp
float sum = 0.0f;
int frames = 0;

void update(float dt)
{
  gdk::debug::Stats stats;
  if (gdk::debug::getStats(stats)) {
    sum += stats.shadowsMs;
    if (++frames == 100) {
      printf("shadows: %.2f ms a frame\n", sum / frames);
      sum = 0.0f;
      frames = 0;
    }
  }
}

gdk::debug::statsOn();
gdk::runGDK(update);
```

## Example

```cpp
const gdk::Vec4 green(0.0f, 1.0f, 0.0f, 1.0f);
gdk::debug::drawLine(gdk::Vec3(0, 0, 0), gdk::Vec3(0, 0, 5), 2.0f, 0, green); // a 5 m pole up from the origin
gdk::debug::drawSphereAt(gdk::object::objectPosition(enemy), 1.5f, 16);      // the enemy's reach
gdk::debug::drawBoxExtents(gdk::Vec3(-1, -1, 0), gdk::Vec3(1, 1, 2), 2.0f, 1); // a 2 m box, seen through walls
```
