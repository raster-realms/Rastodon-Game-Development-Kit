# Application lifecycle

A game's life has three parts: start the GDK, run the frames, close the GDK. All three are in your `main()`.

| Function | What it does |
|----------|--------------|
| `int gdk::initGDKConfig(const gdk::Config* config)` | Opens the window and loads what the game needs, as the [config](init-config.md) says. Returns `1` if it worked, `0` if not. |
| `int gdk::initGDK(int width, int height, const char* title)` | The same with only a window size and title; everything else takes its default. |
| `int gdk::runGDK(gdk::UpdateFunction update, gdk::DrawUIFunction drawUI = NULL)` | Runs the game, frame after frame, and calls `update` in each frame, and `drawUI` once the scene is drawn, to draw the [user interface](user-interface.md). Returns `1` when `stopGDK` ended it, `0` when the player closed the window. |
| `int gdk::runGDK(gdk::LoopDelegate* delegate)` | The same with a [loop delegate](loop-delegate.md), for code at more moments of the frame. |
| `void gdk::stopGDK(void)` | Ends `runGDK` once the frame it is in is done. |
| `void gdk::closeGDK(void)` | Closes the window and frees everything the GDK made. |

`gdk::UpdateFunction` is a function of yours that takes the frame's time, in seconds, and `gdk::DrawUIFunction` one that draws the user interface with the painter it is given:

```cpp
typedef void (*UpdateFunction)(float dt);
typedef void (*DrawUIFunction)(gdk::ui::Painter& ui);
```

A whole game:

```cpp
#include <gdk/gdk.h>

// your game's code, once a frame
void update(float dt)
{
  if (gdk::input::keyDown(gdk::input::KEY_ESCAPE)) {
    gdk::stopGDK(); // this game quits on Escape
  }
}

int main()
{
  // 1. start
  gdk::Config cfg = {};
  cfg.width = 1280;
  cfg.height = 720;
  cfg.title = "My Game";
  cfg.assetsFile = "game_assets.json";
  if (!gdk::initGDKConfig(&cfg)) {
    return -1; // the reason is in the log
  }

  // 2. run, until stopGDK or the window is closed
  gdk::runGDK(update);

  // 3. close
  gdk::closeGDK();
  return 0;
}
```

The GDK ends the game only when the player closes the window. Any other way to quit, a key or a menu item, is yours to write, with `stopGDK`. The reason is in [the log](log.md) when `initGDKConfig` returns `0`.
