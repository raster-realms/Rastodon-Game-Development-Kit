# Animation

A mesh with a skeleton, such as one from an `.m3d` file, can move: its file holds **clips**, each one movement such as "walk", "run" or "jump". The GDK plays a clip on an object of that mesh, frame after frame, at the clip's own speed.

Each object plays its own clip: two objects of one mesh can walk and run at the same time.

## The clips of a mesh

```cpp
struct gdk::anim::Clip
{
  const char* name; // as the file names it; "" if it has none
  int frames;       // how many frames it has
  float seconds;    // how long it takes from its first frame to its last
};
```

| Function | Description |
|----------|-------------|
| `int gdk::anim::clipCount(int mesh)` | How many clips the mesh has; `0` if it has no skeleton. Clips are numbered from `0`. |
| `int gdk::anim::findClip(int mesh, const char* name)` | The clip of that name; `-1` if the mesh has none by that name. |
| `int gdk::anim::getClip(int mesh, int clip, Clip& info)` | Fills `info`. `0` if the mesh has no such clip. |

The clip's `name` lasts until the mesh is deleted. A file that gives no clip length plays at 25 frames a second.

## Playing a clip

| Function | Description |
|----------|-------------|
| `int gdk::anim::playClip(int object, int clip, int loop, float fromFrame = 0)` | Plays the clip on the object, from `fromFrame`, at the clip's own speed. With `loop` `1` it starts again from the first frame after the last; with `0` it stops at the last. `0` if the object's mesh has no such clip. |
| `void gdk::anim::stopClip(int object)` | Stops the object where it is. |
| `int gdk::anim::setClipFrame(int object, int clip, float frame)` | Shows the object still, in that frame of the clip. `0` if the object's mesh has no such clip. |

Frames are numbered from `0` to `frames - 1`. A frame between two whole ones is a pose between them: `2.5` is halfway between frames `2` and `3`, `2.25` a quarter of the way.

`setClipFrame` is how your own code moves a clip: a door opened as far as a lever is pulled, a pose that follows the speed of a car, a clip played slower or backwards.

## What an object is doing

| Function | Description |
|----------|-------------|
| `int gdk::anim::objectClip(int object)` | The object's clip; `-1` if its mesh has none. An object starts in clip `0`, in frame `0`. |
| `float gdk::anim::objectClipFrame(int object)` | Where in its clip it is. |
| `int gdk::anim::objectClipPlaying(int object)` | `1` while its clip plays; `0` when stopped, still, or at the end of a clip played once. |
| `int gdk::anim::objectClipLooping(int object)` | `1` while its clip plays over and over. |

Playing clips move on once a frame, with the scene, after your `update`.

## Example

A character that walks while the arrow key is held, and stands otherwise:

```cpp
const int mesh = gdk::mesh::loadMeshM3d("hero.m3d");
const int walk = gdk::anim::findClip(mesh, "walk");
const int idle = gdk::anim::findClip(mesh, "idle");
gdk::object::createObject(1, mesh);
gdk::anim::playClip(1, idle, 1);

void update(float dt)
{
  const bool walking = gdk::input::keyDown(gdk::input::KEY_UP) != 0;
  const int want = walking ? walk : idle;
  if (gdk::anim::objectClip(1) != want) {
    gdk::anim::playClip(1, want, 1);
  }
}
```

Showing one moment of a clip, without playing it:

```cpp
const int jump = gdk::anim::findClip(mesh, "jump");
gdk::anim::Clip info;
if (gdk::anim::getClip(mesh, jump, info)) {
  // the highest point, halfway through the jump
  gdk::anim::setClipFrame(1, jump, (info.frames - 1) * 0.5f);
}
```
