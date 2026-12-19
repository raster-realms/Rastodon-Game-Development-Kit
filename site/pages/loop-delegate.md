# Loop delegate

## The game's loop

`gdk::runGDK` runs the game, one frame after another. A frame reads the keys and the mouse, runs your game's code, moves the scene (the physics, the animations) and draws it. The simplest game gives `runGDK` one function, called once a frame:

```cpp
void update(float dt)
{
  // your game's code, once a frame
}

int main()
{
  gdk::Config cfg = {};
  cfg.width = 1280;
  cfg.height = 720;
  cfg.title = "My Game";
  if (!gdk::initGDKConfig(&cfg)) {
    return -1;
  }

  gdk::runGDK(update);

  gdk::closeGDK();
  return 0;
}
```

`runGDK` returns when your code calls `gdk::stopGDK()`, or when the player closes the window. See [Application lifecycle](application-lifecycle.md).

## Running code at other moments

Some code has to run at another moment of the frame: before the physics moves the objects, after it, or after the picture is drawn. That is what `gdk::LoopDelegate` (in `gdk/gdk_loop.h`) is for.

Make a class of your own from it, override the moments you need, and give it to `runGDK`:

```cpp
class Game : public gdk::LoopDelegate
{
public:
  void update(float dt) override { readKeys(); }
  void beforeSceneUpdate(float dt) override { movePlayer(dt); }
  void afterSceneUpdate(float dt) override { moveCamera(dt); }
  void drawUI(gdk::ui::Painter& ui) override { drawScore(ui); }
};

int main()
{
  gdk::Config cfg = {};
  cfg.width = 1280;
  cfg.height = 720;
  cfg.title = "My Game";
  if (!gdk::initGDKConfig(&cfg)) {
    return -1;
  }

  Game game;
  gdk::runGDK(&game);

  gdk::closeGDK();
  return 0;
}
```

The methods you don't override do nothing. `update` is the same moment as the function given to `runGDK(update)`.

## The moments of a frame

In the order they come:

| Method | When | `dt` | Good for |
|--------|------|------|----------|
| `update` | The start of the frame. The keys and the mouse are just read. | The frame's time | Your game's code: reacting to the player, changing the game's state. |
| `beforeSceneUpdate` | Before each physics step. | The step's time | Pushing, steering, setting speeds. |
| `afterSceneUpdate` | After each physics step. | The step's time | Reading where the physics put the objects, reacting to it. |
| `beforeRender` | All the physics is done; the picture is about to be drawn. | The frame's time | Placing the camera, drawing debug lines. |
| `afterRender` | The scene is drawn; the user interface is not yet. | The frame's time | Work on the drawn scene, under the user interface. |
| `drawUI(ui)` | The user interface is drawn, over the scene. | (none) | Drawing your HUD and menus with the painter `ui`, the only moment it can be. |
| `afterFrame` | The end: everything is drawn, and is about to be shown. | The frame's time | Tool windows on top of the game, work that needs the finished picture. |

`dt` is always in seconds.

What you change in `update`, an object's position, the camera, a debug line, is used by the same frame: moved by its physics and drawn in it.

**Physics steps.** The physics moves in steps of a fixed length, 1/60 of a second, not once a frame. A fast frame may have no step, a slow one several. `beforeSceneUpdate` and `afterSceneUpdate` are called around each step. In a frame with no step, both are still called once, one after the other, with the frame's time.

**The user interface.** Draw it in `drawUI`, with the painter it is given; see [User interface](user-interface.md). A game with several screens, a menu and a race for example, decides in `drawUI` which one to draw.

## Collisions during the loop

The GDK has two kinds of collision, and they are used at different moments.

| | Physics (`gdk::physics::`) | Collision tests (`gdk::collision::`) |
|--|------------------|---------------------|
| What it does | Simulates bodies: they fall, bounce and push each other. | Only finds out what touches what, and tells you. Nothing moves by itself. |
| Good for | Crates, chains, balls, anything that should move by itself. | Objects you move yourself, triggers, "did the bullet hit something". |
| Moment | Read the results in `afterSceneUpdate`. | Ask for tests in `beforeSceneUpdate`; read the results there, in `afterFrame`, or in the next frame's `update`. |

How collision tests work, step by step:

1. **Ask.** Call `gdk::collision::registerCollisionTest(object)` for each object you want tested, in every physics step, usually in `beforeSceneUpdate`. The test runs at the start of the next step, against everything that stands still.
2. **Read.** Each touch found becomes an event: which object, what it hit, where, and how deep. Read them in `afterFrame` or in the next frame's `update` (all of the frame's events), or in `beforeSceneUpdate` before you ask again (the events of the steps before).
3. **Cleared.** The events are thrown away each frame, right after `update`.

```cpp
void beforeSceneUpdate(float dt) override
{
  // what the steps before found
  for (int i = 0; i < gdk::collision::collisionEventCount(); ++i) {
    gdk::collision::Event ev;
    if (gdk::collision::getCollisionEvent(i, ev)) {
      // ev.object hit ev.hitObject at ev.position
    }
  }
  // test the player again in this step
  gdk::collision::registerCollisionTest(player);
}
```

To only know whether an object touched anything, `gdk::collision::objectHadCollision(object)` is enough.

Ray casts and the queries for what is inside a sphere or a box (`rayCast`, `queryObjectsSphere`, `queryObjectsBox`) answer straight away, at any moment. See [Collision](collision.md).
