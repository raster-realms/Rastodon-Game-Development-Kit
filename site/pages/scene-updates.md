# Scene updates

**Updates:** The engine walks the scene graph every frame and updates transforms, animators, lights, particles, physics, and other components automatically. GDK does not require a separate “register for update” call.

GDK runs additional per-frame logic for:

- Your update code, given to `gdk::runGDK` or in your [loop delegate](loop-delegate.md)
- Path followers (`gdk::path::createPathFollower`)
- Nav meshes (`gdk::nav::createNavMesh`)
- Visibility rooms (game scene)
- Collision event collection

**Assets:** Game content is loaded at init from the config's asset list (`assetsFile`) and found by name, see [Asset resources](asset-resources.md).

**Components on objects:** Lights, particle emitters, trails, and decals belong to the objects they are on. Parent with `gdk::object::setObjectParent` so children inherit motion. GDK-created lights expose both a light handle and an object id via `gdk::light::objectForLight`.
