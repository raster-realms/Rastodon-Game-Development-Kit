# Rastodon GDK

The **GDK**, the Game Development Kit of the Rastodon engine: make games with plain functions.

One header, `gdk/gdk.h`, with functions that take and give integer handles for the things in the world.
Create an object, give it a mesh and a material, light it, move it, let physics push it. The engine
draws it with deferred lighting, shadows and a simple sky.

The GDK is inspired by projects like [Dark GDK](https://en.wikipedia.org/wiki/The_Game_Creators): a game is plain function calls on objects you refer to by integer handles, with no framework to learn first.

[Start with the manual](application-lifecycle.md) [All functions](functions.md)

## What is open

The GDK is open: its headers, this manual and this site. The Rastodon engine under it is closed
source for now and comes as built libraries; it may become open source later.

## What is in it

- **[Start](application-lifecycle.md)** A first game, the window, the frame loop and input, and what the player sees: the camera and the user interface.
- **[Scene](objects.md)** Objects, meshes, materials, textures, M3D models and animation.
- **[Rendering](render-passes.md)** Render passes, shaders, lights, rooms and portals, particles and decals.
- **[Motion](collision.md)** Collision, rigid bodies and joints, splines, path followers and nav meshes.
- **[Data](object-graphs.md)** Object graphs, links between objects, math helpers.
- **[Sound](sound.md)** Sounds and music from ogg and mp3 files: volumes, fades and pitch.
- **[Tools](tools.md)** Easily build custom editors for your game on the editor core: the window, camera, file browser, themes and material editor are ready. And a viewer for M3D models, made with it.

## Good for AI agents

The GDK works well with AI coding agents, for a few plain reasons:

- **It is small and all in one place.** The whole GDK is one header and one manual. An agent can read all of it before it writes a line, instead of guessing.
- **Objects are integer handles.** A model, a light, a texture is an `int` you get back and pass on. There are no classes to build up, no ownership and no lifetimes to get wrong.
- **The names say what they do.** `positionObject`, `setLightColor`, `loadMesh`: an agent can find the function it needs by its name, and a person can read what the agent wrote.
- **The data is text.** Asset lists, materials, render pipelines and scenes are JSON, and shaders are text files. An agent can read and change them like code.
- **It runs from the command line, and says what went wrong.** A game is built and started with ordinary commands, and a mistake ends up in [the log](log.md) in words. An agent can try its own work and fix it.

## About the manual

The GDK is a layer of plain functions over the Rastodon engine. A game includes `gdk/gdk.h`, and that is all it needs.

`gdk/gdk.h` needs nothing but the other headers in `gdk/`: nothing of the engine, and nothing of the standard library. Its vectors and rotations are the GDK's own, see [Types](types.md). Two headers are private and not for games outside this repository: `gdk/gdk_engine.h` (the engine's headers, and from a handle to the engine's object) and `gdk/gdk_internal.h` (the inside of the GDK).

**Namespaces:** Use the namespaced wrappers (for example `gdk::runGDK`, `gdk::assets::loadAssetsFile`, `gdk::object::createObject`, `gdk::mesh::loadMesh`). Core lifecycle, sync, input, camera, and scene-flow APIs live directly in `gdk::`; other modules use nested namespaces (`gdk::object::`, `gdk::mesh::`, …).


Angles are in **radians**. Object, mesh, material, and shader handles are positive integers; `0` means invalid / not found.
