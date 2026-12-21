# Materials

A material says how a surface looks. It is three things together:

- a **shader**, the program the graphics card runs to draw the surface: see [Shaders](shaders.md);
- its **values**, numbers and colours the shader reads by name, such as `Kd`, the surface's colour;
- its **textures**, pictures the shader reads by name, such as `texture0`, the surface's colour picture.

A mesh draws each of its parts with a material. Many meshes, and every object that uses them, can share one material: change the material and all of them change at once. To make one object look different, give it a material of its own.

Each material is known by a **handle**, a number above `0`.

### Where materials come from

- **An asset file** lists them by name, with their shader, values and textures: see [Asset file format](asset-file-format.md#materials). Get one with `loadMaterial`.
- **An `.m3d` model** brings its own materials, made when the model loads. Read what they hold with the [M3D functions](m3d-loading-notes.md).
- **Your code** makes one with `createMaterial`, and gives it a shader, values and textures.

### The engine's own shaders

| Shader | What it draws | Values | Textures |
|--------|---------------|--------|----------|
| the default | A plain surface: its picture times its colour. New materials start with it. | `Kd`: the colour, RGBA, `1` each for white | `texture0`: the picture |
| `m3d` | The surfaces of `.m3d` models, with shine, glow and bumps. Get it with `gdk::shader::loadShader("m3d")`. | `Kd` the colour; `d` how opaque, `0` to `1`; `Ke` the glow; `Km` the bump's strength; `Pr` how rough, `0` mirror to `1` matt; `Pm` how metal, `0` to `1` | `texture0` the colour picture, `map_D` the opacity, `map_Ke` the glow, `map_N` the bumps (a normal map), `map_Km` the bump's strength, `map_Pr` the roughness, `map_Pm` the metalness |

Both multiply the colour picture by `Kd`. A material that has a colour but no picture still needs a picture to multiply: give it the engine's white one, `__white_tex`, and the colour shows as it is:

```cpp
gdk::texture::setMaterialTexture(mat, "texture0", gdk::texture::findTexture("__white_tex"), 0);
gdk::material::setMaterialVec4(mat, "Kd", gdk::Vec4(0.8f, 0.1f, 0.1f, 1.0f)); // red
```

Without it, `texture0` is empty and the surface comes out black.

A shader of your own reads the values and textures you name in it: see [Shaders](shaders.md).

### Getting materials

| Function | Description |
|----------|-------------|
| `int gdk::material::loadMaterial(const char* name)` | A handle for the material with this name from an [asset file](asset-file-format.md#materials) that is loaded. Returns `0`, and [the log](log.md) says so, when there is none. The material is the asset file's own, shared by everything that uses it: what you change on it, they all show. Each call gives a new handle to the same material, so get it once and keep the handle. |
| `int gdk::material::createMaterial(const char* name)` | Make a new material, yours alone, with the default shader and no values or textures yet: give it at least `texture0` and `Kd` (see above). `name` is only for you to know it by, and a number is added to it to keep each material's name its own. Returns its handle. |
| `void gdk::material::deleteMaterial(int material)` | For a material made with `createMaterial`: delete it. For one from `loadMaterial`: only drop the handle, as the asset file's material stays. Don't delete a material that a mesh still draws with: give the mesh another one first. |
| `int gdk::material::materialExist(int material)` | `1` if the handle is a material, `0` if not, or not any more. |
| `const char* gdk::material::materialName(int material)` | The material's name: as the asset file has it, or with the number `createMaterial` added. `""` for a handle that isn't a material. |
| `int gdk::material::materialCount(void)` | How many material handles there are: the materials you made or loaded, not every material the asset files hold. |
| `int gdk::material::materialAt(int index)` | The handle at `index`, from `0` to `materialCount() - 1`, to go through them all. `index` is a position, not a handle: handles never change, but deleting one can move another to a different position. |

### The shader and its values

The names you give are the shader's own: they have to be written as the shader has them, `Kd` and not `kd`. A value the shader doesn't have is kept, but nothing reads it. Values stay until you set them again, and show from the next frame.

| Function | Description |
|----------|-------------|
| `void gdk::material::setMaterialShader(int material, int shader)` | Draw the material with another shader, a handle from `gdk::shader::loadShader` or `createShader`. Its values and textures stay. For the `m3d` shader, the values the material doesn't have yet get their defaults, so it draws right at once. |
| `void gdk::material::setMaterialFloat(int material, const char* uniform, float value)` | Set a value of one number, such as `Pr`, the roughness, or `d`, the opacity. |
| `void gdk::material::setMaterialVec3(int material, const char* uniform, const gdk::Vec3& vec)` | Set a value of three numbers, such as a direction, or a colour without alpha. |
| `void gdk::material::setMaterialVec4(int material, const char* uniform, const gdk::Vec4& vec)` | Set a value of four numbers, such as `Kd` and `Ke`, colours as red, green, blue and alpha, each `0` to `1`. |
| `void gdk::material::setMaterialColor(int material, const gdk::Vec4& color)` | Set the value named `color`. Only a shader of your own that has a `color` reads it: the engine's shaders take their colour from `Kd`, so for them use `setMaterialVec4(material, "Kd", color)`. |
| `void gdk::texture::setMaterialTexture(int material, const char* uniform, int texture, int unit)` | Give the shader a texture by name: see [Textures](textures.md). |

### How it is drawn

| Function | Description |
|----------|-------------|
| `void gdk::material::setMaterialTranslucent(int material, int translucent)` | Mark the material as see-through (`1`) or not (`0`). In this version the mark is kept but changes nothing by itself: what is see-through comes from the shader and its values, such as the `m3d` shader's `d`, and drawing see-through surfaces after the others is up to `setMaterialPriority`. |
| `void gdk::material::setMaterialPriority(int material, float priority)` | When the material is drawn, among the others: lower numbers come earlier, higher later, so give glass, water and other see-through surfaces a high one, to have what is behind them drawn first. In this version the order is not exact: a material can come before one with a lower number. Set it before anything that uses the material is in the scene: what is there already keeps its place. |
| `void gdk::material::setMaterialShadowCutout(int material, int cutout)` | `1` to cut the material's shadow by its picture's alpha too: leaves drawn on a flat card then cast the shadows of the leaves, not of the card. It costs a little more for each shadow, so it is off (`0`) until you set it. |

### Which material a mesh draws with

A mesh has one material for each of its parts. An `.m3d` model has them in the order of `gdk::m3d::getMaterial`, and one more at the end when some of its faces have no material. A mesh made in code has one.

These change the mesh, so every object that draws that mesh changes. To change one object only, give it a mesh or a material of its own.

| Function | Description |
|----------|-------------|
| `void gdk::material::setMeshMaterial(int mesh, int material)` | Draw every part of the mesh with this material. |
| `int gdk::material::meshMaterialCount(int mesh)` | How many parts, each with its material, the mesh has. |
| `void gdk::material::setMeshMaterialAt(int mesh, int index, int material)` | Draw one part, `0` to `meshMaterialCount(mesh) - 1`, with this material. The others stay. |

### Examples

A plain red material for a mesh made in code:

```cpp
const int red = gdk::material::createMaterial("red");
gdk::texture::setMaterialTexture(red, "texture0", gdk::texture::findTexture("__white_tex"), 0);
gdk::material::setMaterialVec4(red, "Kd", gdk::Vec4(0.8f, 0.1f, 0.1f, 1.0f));
gdk::material::setMeshMaterial(boxMesh, red);
```

A shiny metal with a picture, on the `m3d` shader:

```cpp
const int steel = gdk::material::createMaterial("steel");
gdk::material::setMaterialShader(steel, gdk::shader::loadShader("m3d")); // fills in the defaults
gdk::texture::setMaterialTexture(steel, "texture0", gdk::texture::loadTexture("textures/steel.png"), 0);
gdk::material::setMaterialFloat(steel, "Pm", 1.0f);  // all metal
gdk::material::setMaterialFloat(steel, "Pr", 0.25f); // quite smooth
```

A car's paint, the second part of its model, changed to the player's colour. Each car gets its own material, so the other cars keep theirs:

```cpp
const int paint = gdk::material::createMaterial("player paint");
gdk::material::setMaterialShader(paint, gdk::shader::loadShader("m3d"));
gdk::texture::setMaterialTexture(paint, "texture0", gdk::texture::findTexture("__white_tex"), 0);
gdk::material::setMaterialVec4(paint, "Kd", playerColor);
gdk::material::setMeshMaterialAt(playerCarMesh, 1, paint);
```

A glow that pulses, set each frame:

```cpp
const float glow = 0.5f + 0.5f * sinf(time * 3.0f);
gdk::material::setMaterialVec4(lamp, "Ke", gdk::Vec4(glow, glow * 0.8f, 0.2f, 1.0f));
```
