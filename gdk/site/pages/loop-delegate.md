# Loop delegate

## The game's loop

A game runs one frame each time it calls `gdk::loopGDK()`. A frame reads the keys and the mouse, moves the scene (the physics, the animations) and draws it. `loopGDK` returns 0 once the player closes the window, so most games are a loop around it:

```cpp
while (gdk::loopGDK()) {
  // your game's code, once a frame
}
```

## Running code inside a frame

Some code has to run in the middle of a frame instead, at a set moment: before the physics moves the objects, after it, or after the picture is drawn. That is what `gdk::LoopDelegate` (in `gdk/gdk_loop.h`) is for.

Make a class of your own from it, override the moments you need, and pass it to `loopGDK` every frame:

```cpp
class Game : public gdk::LoopDelegate
{
public:
  void beforeSceneUpdate(float dt) override { movePlayer(dt); }
  void afterSceneUpdate(float dt) override { moveCamera(dt); }
};

Game game;
while (gdk::loopGDK(&game)) {
}
```

The methods you don't override do nothing. Pass the same object every frame: it is only used during the `loopGDK` call it was given to.

## The moments of a frame

In the order they come:

| Method | When | `dt` | Good for |
|--------|------|------|----------|
| `beforeFrame` | The start of the frame. The keys and the mouse are already read. | The frame's time | Reacting to the player, changing the game's state. |
| `beforeSceneUpdate` | Before each physics step. | The step's time | Pushing, steering, setting speeds. |
| `afterSceneUpdate` | After each physics step. | The step's time | Reading where the physics put the objects, reacting to it. |
| `beforeRender` | All the physics is done; the picture is about to be drawn. | The frame's time | Placing the camera, drawing debug lines. |
| `afterRender` | The scene is drawn; the user interface is not yet. | The frame's time | Work on the drawn scene, under the user interface. |
| `afterFrame` | The end: everything is drawn. | The frame's time | Tool windows on top of the game, work that needs the finished picture. |

`dt` is always in seconds.

**Physics steps.** The physics moves in steps of a fixed length (set with `gdk::syncRate`), not once a frame. A fast frame may have no step, a slow one several. `beforeSceneUpdate` and `afterSceneUpdate` are called around each step. In a frame with no step, both are still called once, one after the other, with the frame's time.

**The user interface.** A function given to `gdk::ui::setUIDrawCallback` draws the game's own user interface (its HUD). It runs between `afterRender` and `afterFrame`.

**Your own loop.** The code in your `while` loop runs between frames, outside them: a good place to check whether to quit, and to read what happened during the frame.

## Collisions during the loop

The GDK has two kinds of collision, and they are used at different moments.

| | Physics (`gdk::physics::`) | Collision tests (`gdk::collision::`) |
|--|------------------|---------------------|
| What it does | Simulates bodies: they fall, bounce and push each other. | Only finds out what touches what, and tells you. Nothing moves by itself. |
| Good for | Crates, chains, balls, anything that should move by itself. | Objects you move yourself, triggers, "did the bullet hit something". |
| Moment | Read the results in `afterSceneUpdate`. | Ask for tests in `beforeSceneUpdate`; read the results there or in your own loop. |

How collision tests work, step by step:

1. **Ask.** Call `gdk::collision::registerCollisionTest(object)` for each object you want tested, in every physics step, usually in `beforeSceneUpdate`. The test runs at the start of the next step, against everything that stands still.
2. **Read.** Each touch found becomes an event: which object, what it hit, where, and how deep. Read them in your own loop after `loopGDK` returns (all of the frame's events), or in `beforeSceneUpdate` before you ask again (the events of the steps before).
3. **Cleared.** The events are thrown away at the start of each frame.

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
