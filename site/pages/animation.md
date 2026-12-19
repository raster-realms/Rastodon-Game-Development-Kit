# Animation

A mesh can move by **clips**, each one movement such as "walk", "run", "jump" or "open". The GDK plays a clip on an object of that mesh, frame after frame, at the clip's own speed.

A mesh gets its clips in two ways:

- **From its skeleton.** A mesh with a skeleton, such as one from an `.m3d` file, has a clip for each movement of its skeleton. The mesh bends: a character walks, an arm waves.
- **From the keys of its own object.** A mesh from a bin whose object was moved in the scene it was made in (a door turned on its hinges, a lift going up) has one more clip: that move. The whole object moves; it doesn't bend.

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
| `int gdk::anim::clipCount(int mesh)` | How many clips the mesh has; `0` if it has none. Clips are numbered from `0`: the skeleton's first, then the one from the object's own keys. |
| `int gdk::anim::findClip(int mesh, const char* name)` | The clip of that name; `-1` if the mesh has none by that name. |
| `int gdk::anim::getClip(int mesh, int clip, Clip& info)` | Fills `info`. `0` if the mesh has no such clip. |

The clip's `name` lasts until the mesh is deleted. A file that gives no clip length plays at 25 frames a second.

## A moment of a clip

A moment of a clip is the clip and a frame in it:

```cpp
struct gdk::anim::ClipFrame
{
  int clip;    // the clip, from 0
  float frame; // where in it: 2.5 is halfway between frames 2 and 3
};
```

Frames are numbered from `0` to `frames - 1`. A frame between two whole ones is a pose between them: `2.5` is halfway between frames `2` and `3`, `2.25` a quarter of the way. A moment is written in braces where it is given: `{ walk, 0.0f }` is the first frame of `walk`.

## Playing a clip

| Function | Description |
|----------|-------------|
| `int gdk::anim::playClip(int object, ClipFrame from, int loop)` | Plays a clip on the object, from that moment, at the clip's own speed. With `loop` `1` it starts again from the first frame after the last; with `0` it stops at the last. `0` if the object's mesh has no such clip. |
| `void gdk::anim::stopClip(int object)` | Stops the object where it is. |
| `int gdk::anim::setClipFrame(int object, ClipFrame at)` | Shows the object still, at that moment of a clip. `0` if the object's mesh has no such clip. |
| `int gdk::anim::blendClipFrames(int object, ClipFrame a, ClipFrame b, float t)` | Shows the object still, in a pose between two moments: `t` `0` is `a`, `1` is `b`, `0.5` halfway. The moments can be of one clip or of two. `0` if the object's mesh has no such clip, or if one is a skeleton clip and the other the object's own keys. |

`setClipFrame` is how your own code moves a clip: a door opened as far as a lever is pulled, a pose that follows the speed of a car, a clip played slower or backwards.

`blendClipFrames` mixes clips: a character between walking and running as it speeds up, or going smoothly from one clip to the next, with `t` going from `0` to `1` over a few frames. A blended pose stays still until you blend again, or play or set a clip.

## A clip of the object's own keys

A clip from the object's own keys moves the object **from where it stands**: its first frame is the place you put the object, and the clip moves it from there as it moved in the scene it was made in. A door placed anywhere opens on its own hinges there.

The object's position and turn follow the clip, so `objectPosition` and `objectAngles` give where the clip has put it. You can still move the object while its clip plays: the clip goes on from the new place.

## What an object is doing

| Function | Description |
|----------|-------------|
| `ClipFrame gdk::anim::objectClipFrame(int object)` | The object's clip and where in it the object is; clip `-1` if its mesh has none. An object starts in clip `0`, in frame `0`. While blended, the moment `a` it is blended from. |
| `int gdk::anim::objectClipPlaying(int object)` | `1` while its clip plays; `0` when stopped, still, or at the end of a clip played once. |
| `int gdk::anim::objectClipLooping(int object)` | `1` while its clip plays over and over. |

Playing clips move on once a frame, with the scene, after your `update`.

## Examples

A character that walks while the arrow key is held, and stands otherwise:

```cpp
const int mesh = gdk::mesh::loadMeshM3d("hero.m3d");
const int walk = gdk::anim::findClip(mesh, "walk");
const int idle = gdk::anim::findClip(mesh, "idle");
gdk::object::createObject(1, mesh);
gdk::anim::playClip(1, { idle, 0.0f }, 1);

void update(float dt)
{
  const bool walking = gdk::input::keyDown(gdk::input::KEY_UP) != 0;
  const int want = walking ? walk : idle;
  if (gdk::anim::objectClipFrame(1).clip != want) {
    gdk::anim::playClip(1, { want, 0.0f }, 1);
  }
}
```

Showing one moment of a clip, without playing it:

```cpp
const int jump = gdk::anim::findClip(mesh, "jump");
gdk::anim::Clip info;
if (gdk::anim::getClip(mesh, jump, info)) {
  // the highest point, halfway through the jump
  gdk::anim::setClipFrame(1, { jump, (info.frames - 1) * 0.5f });
}
```

Between walking and running, by speed: both clips step on together, and the pose is mixed by how fast the character goes:

```cpp
float step = 0.0f; // from 0 to 1, through a stride

void update(float dt)
{
  const float speed = playerSpeed(); // 0 standing, 1 walking, 2 running
  step += dt * (0.8f + 0.6f * speed);
  if (step > 1.0f) {
    step -= 1.0f;
  }
  gdk::anim::Clip walkInfo, runInfo;
  gdk::anim::getClip(mesh, walk, walkInfo);
  gdk::anim::getClip(mesh, run, runInfo);
  const gdk::anim::ClipFrame a = { walk, step * (walkInfo.frames - 1) };
  const gdk::anim::ClipFrame b = { run, step * (runInfo.frames - 1) };
  const float t = speed <= 1.0f ? 0.0f : speed - 1.0f;
  gdk::anim::blendClipFrames(1, a, b, t);
}
```

A door from a bin, opened as far as a lever is pulled:

```cpp
const int door = gdk::assets::loadResource(gdk::assets::STORE_MESH, "doors/hatch_door_l_mesh");
gdk::object::createObject(5, door);
gdk::object::positionObject(5, gdk::Vec3(12.0f, 0.0f, 4.0f));
const int open = gdk::anim::clipCount(door) - 1; // the door's own keys come last
gdk::anim::Clip info;
gdk::anim::getClip(door, open, info);

void update(float dt)
{
  // lever from 0 (closed) to 1 (open)
  gdk::anim::setClipFrame(5, { open, lever * (info.frames - 1) });
}
```
