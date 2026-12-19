# Lights

Scene lights use their own handle table (separate from object IDs). The **sun** is a singleton directional light with its own API — it cannot be created via `gdk::light::createLight`.

| Constant | Type |
|----------|------|
| `gdk::light::LIGHT_PROJ` | Projector |
| `gdk::light::LIGHT_PROJ_CONE` | Spot / cone projector |
| `gdk::light::LIGHT_OMNI` | Point / omni |

| Function | Description |
|----------|-------------|
| `int gdk::light::createLight(int lightType)` | Create light. Returns light handle (`>0`) or `0`. |
| `void gdk::light::deleteLight(int light)` | Remove light from scene. |
| `int gdk::light::lightExist(int light)` | Returns `1` if the light handle is valid. |
| `void gdk::light::setLightEnabled(int light, int enabled)` | Toggle light. |
| `void gdk::light::setLightCastShadows(int light, int castShadows)` | Toggle shadow casting. |
| `void gdk::light::setLightIntensity(int light, float intensity)` | Light intensity. |
| `void gdk::light::setLightRange(int light, float range)` | Attenuation range (omni/spot). |
| `void gdk::light::setLightSpotAngle(int light, float angle)` | Spot cone angle (degrees). |
| `void gdk::light::setLightArea(int light, int areaId)` | Restrict light to visibility room ID (`0` = everywhere): it shines only while the camera can see into that room. See [Visibility rooms and portals](visibility-rooms-and-portals.md), and [Rooms](og-file-format.md#rooms) for lights and rooms in an object graph file. |
| `void gdk::light::setLightColor(int light, const gdk::Vec3& color)` | RGB color. |
| `void gdk::light::positionLight(int light, const gdk::Vec3& pos)` | Set light world position. |
| `gdk::Vec3 gdk::light::lightPosition(int light)` | Get light world position. |
| `void gdk::light::pointLight(int light, const gdk::Vec3& target)` | Orient light to look at world point. |

`gdk::light::createLight` spawns a `game_object` with `light_ctl` + `transform`, parented to the scene root. Use `gdk::light::objectForLight` + `gdk::object::setObjectParent` to attach to a moving object.

### Sky and clouds

| Function | What it does |
|---|---|
| `void gdk::light::setSkyTexture(int texture)` | A panorama picture as the sky. `0`: back to the flat colour. |
| `void gdk::light::setProceduralSky(int on, const gdk::Vec3& zenith, const gdk::Vec3& horizon, const gdk::Vec3& sun, const gdk::Vec3& towardsSun, float clouds)` | A sky made of colours (as displayed, 0..1), with the sun's disk and clouds: `0` none .. `1` overcast. |
| `void gdk::light::setCloudsBaked(int baked)` | `1`: the clouds are drawn once and stand still, next to free every frame. `0` (default): they move with the wind, and the camera can fly between and over them. |
| `void gdk::light::setCloudShape(float base, float top, float softness)` | Where the layer is (m) and how it looks: `0` crisp puffs .. `1` soft banks. Default `1100, 2700, 0.3`. |
| `void gdk::light::setCloudWind(float x, float y)` | The wind that carries moving clouds, m/s. |

The clouds are drawn by the pass `sky`; a pipeline without it (`simple.json`) has only the colours. Scene objects are always in front of the clouds.

### Object-based lights

Works on any object with a `light_ctl` — GDK lights **or** lights of an object graph found via search.

| Function | Description |
|----------|-------------|
| `int gdk::light::objectForLight(int light)` | GDK light handle → object id. |
| `int gdk::light::objectHasLight(int object)` | Returns `1` if object has `light_ctl`. |
| `void gdk::light::setObjectLightEnabled(int object, int enabled)` | Toggle light. |
| `void gdk::light::setObjectLightCastShadows(int object, int castShadows)` | Toggle shadows. |
| `void gdk::light::setObjectLightColor(int object, const gdk::Vec3& color)` | RGB color. |
| `void gdk::light::setObjectLightIntensity(int object, float intensity)` | Intensity. |
| `void gdk::light::setObjectLightRange(int object, float range)` | Attenuation range. |
| `void gdk::light::setObjectLightSpotAngle(int object, float angle)` | Spot cone (degrees). |
| `void gdk::light::setObjectLightArea(int object, int areaId)` | Visibility room id (`0` = everywhere). |
| `void gdk::light::pointObjectLight(int object, const gdk::Vec3& target)` | Orient toward world point. |

```cpp
const int light = gdk::light::createLight(gdk::light::LIGHT_OMNI);
const int lightObj = gdk::light::objectForLight(light);
gdk::object::setObjectParent(lightObj, player);
gdk::object::positionObject(lightObj, gdk::Vec3(0.0f, 1.2f, 0.0f));

const int roomLight = gdk::object::findObjectByPath("room_light");
if (gdk::light::objectHasLight(roomLight)) {
  gdk::light::setObjectLightIntensity(roomLight, 2.0f);
}
```

### Sun (singleton)

One sun per scene. Created automatically on first GDK runtime init; use `gdk::light::deleteSun` to remove it.

| Function | Description |
|----------|-------------|
| `void gdk::light::createSun(void)` | Create the sun (no-op if it already exists). |
| `void gdk::light::deleteSun(void)` | Remove the sun. |
| `int gdk::light::sunExist(void)` | Returns `1` if the sun exists. |
| `void gdk::light::setSunEnabled(int enabled)` | Toggle sun. |
| `void gdk::light::setSunCastShadows(int castShadows)` | Toggle shadow casting. |
| `void gdk::light::setSunIntensity(float intensity)` | Sun intensity. |
| `void gdk::light::setSunColor(const gdk::Vec3& color)` | RGB color. |
| `void gdk::light::pointSun(const gdk::Vec3& target)` | Orient sun direction toward a world point. |
| `void gdk::light::rotateSun(const gdk::Vec3& euler)` | Set sun rotation (degrees, XYZ). |
| `gdk::Vec3 gdk::light::sunAngles(void)` | Get sun rotation (degrees, XYZ). |
