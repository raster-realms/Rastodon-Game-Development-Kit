# Visual effects

Particle emitters, trail renderers, and decal spawners are object-attached components.

### All effects

| Function | Description |
|----------|-------------|
| `void gdk::fx::setEffectsPaused(int paused)` | Freeze all effects in place (a pause menu): emitters stop, particles hold still and don't age, decals don't fade. `game_paused` alone keeps them running. |

### Particles

| Function | Description |
|----------|-------------|
| `void gdk::fx::createParticleEmitter(int object)` | Add particle emitter. |
| `void gdk::fx::deleteParticleEmitter(int object)` | Remove emitter. |
| `void gdk::fx::setParticleEmitterEnabled(int object, int enabled)` | Toggle emission. |
| `void gdk::fx::setParticleEmitterRate(int object, float rate)` | Particles per second. |
| `void gdk::fx::setParticleEmitterLifetime(int object, float lifetime)` | Particle lifetime (seconds). |
| `void gdk::fx::setParticleEmitterRadius(int object, float radius)` | Spawn radius around object. |

### Trails

| Function | Description |
|----------|-------------|
| `void gdk::fx::createTrailRenderer(int object)` | Add trail renderer. |
| `void gdk::fx::deleteTrailRenderer(int object)` | Remove trail. |
| `void gdk::fx::setTrailEnabled(int object, int enabled)` | Toggle trail. |
| `void gdk::fx::setTrailWidth(int object, float width)` | Trail width. |

### Decals

| Function | Description |
|----------|-------------|
| `void gdk::fx::createDecalSpawner(int object)` | Add decal spawner (drops decals along motion). |
| `void gdk::fx::deleteDecalSpawner(int object)` | Remove spawner. |
| `void gdk::fx::setDecalSpawnerEnabled(int object, int enabled)` | Toggle spawning. |
| `void gdk::fx::setDecalSpawnerSize(int object, float size)` | Decal size. |
| `void gdk::fx::setDecalSpawnerLifetime(int object, float lifetime)` | Decal lifetime (seconds). |
| `void gdk::fx::setDecalSpawnerInterval(int object, float interval)` | Minimum time between spawns. |
| `int gdk::fx::projectDecalBox(const gdk::fx::DecalBox& d)` | Project one decal box placed directly: position, along/down axes, width/length/depth, lifetime with optional hold-then-fade (`fadeTime`), opacity, texture tiling along the box (`vScale`, `vOffset`). Chain boxes end to end for trails such as tyre marks. Shares the 4096-decal pool. |
