# Asset file format

An asset file is a `.json` file that lists what a game uses: its textures, models, materials, fonts and shaders. Everything on it is loaded at once, and then found by its name.

The config's `assetsFile` names the one loaded at the start. More can be loaded later with `gdk::assets::loadAssetsFile`.

A small one:

```json
{
  "textures": [
    { "name": "sky", "file": "./textures/sky.jpg" }
  ],
  "meshes": [
    { "name": "crate", "file": "./models/crate.m3d" }
  ]
}
```

The crate uses the materials its own file names. A material of your own needs a shader: see [Shaders](#shaders) below.

Every part is optional. File paths are from the data folder.

## The parts, in the order they load

| Part | What it lists |
|------|---------------|
| `preloads` | Other asset files, loaded before this one's own parts. Use it to split a big game's list into several files. |
| `shadercodes` | Shader source files. |
| `shaderprograms` | Shader programs: a vertex and a fragment shader code together. |
| `shaders` | Shaders, as materials use them. |
| `meshes` | Models, from `.m3d` files. |
| `textures` | Pictures. |
| `fonts` | Fonts. |
| `materials` | How surfaces look: a shader, its textures and its values. |

Because of that order, a material can use a texture or a shader from the same file, and a model can use its materials.

## preloads

A list of other asset files, their paths from this file's folder:

```json
{ "preloads": ["./level1_assets.json", "../common_assets.json"] }
```

A preloaded file can have `preloads` of its own. Files that preload each other in a loop, `a.json` preloading `b.json` and `b.json` preloading `a.json` again, are found: the loading stops, and [the log](log.md) says "Loop detected in preloads" and in which file. Naming the same file twice in one `preloads` list stops it too.

## textures

| Key | What it is |
|-----|------------|
| `name` | The texture's name. |
| `file` | The picture: `.png`, `.jpg` and the like. |
| `filter` | How it looks between its pixels: `nearest` (sharp), `linear` (smooth) or `mipmap` (smooth, and also from far away, the default). `min_filter` and `mag_filter` set the two cases on their own. |
| `wrap` | What is outside it: `repeat` (the default), `clamp` (its edge goes on) or `mirror`. `wrap_s` and `wrap_t` set the two directions on their own. |
| `crop` | Only a part of the picture: `[x, y, width, height]`, from 0 to 1. |
| `tile` | How many times it repeats across a surface: `[across, down]`. |
| `nframes`, `ncols` | A picture of several frames, for animated textures: how many, and how many in a row. |

## fonts

| Key | What it is |
|-----|------------|
| `name` | The font's name. |
| `file` | The font file. |

## meshes

| Key | What it is |
|-----|------------|
| `name` | The model's name, to load it by: `gdk::assets::loadResource(gdk::assets::STORE_MESH, "crate")`. |
| `file` | The `.m3d` file. |
| `materials` | The material of each part of the model, in the order of its parts in the file. A part left out uses the material named in the file. |
| `fix_up_axis` | `true`: the file has Y pointing up, as most modelling tools write it; it is turned to the game's Z up. |

## materials

| Key | What it is |
|-----|------------|
| `name` | The material's name. |
| `shader` | The shader it draws with, from a `shaders` part. |
| `textures` | The textures for the shader, by the name the shader knows them by: `{ "albedo": "crate_tex" }`. `albedo` is the surface's colour. |
| `properties` | Values for the shader, by name: a number, or a list of 2, 3 or 4 numbers. |
| `translucent` | `1`: see-through; it is drawn after everything solid. |
| `priority` | The order materials are drawn in, a number below 1000; lower first. |

## Shaders

A shader is made in three steps, each one naming the one before. For the vertex part you can use the engine's own: `__default_vert`, or `__default_instanced_vert` for many copies of one model. Names that start with `__` are the engine's.

| Part | Keys |
|------|------|
| `shadercodes` | `name`; `file`, the source; `type`, `vert` or `frag`; `defines`, values set in the source before it is compiled. |
| `shaderprograms` | `name`; `vertcode`, a vertex code; `fragcode`, a fragment code, or `{ "render": ..., "shadow": ... }` for drawing and for shadows. |
| `shaders` | `name`; `renderprog`, the program it draws with; `shadowprog`, the one for its shadows. |

For example, a material that draws with a fragment shader of your own and the engine's vertex shader:

```json
{
  "shadercodes": [
    { "name": "glow_frag", "file": "./shaders/glow.frag", "type": "frag" }
  ],
  "shaderprograms": [
    { "name": "glow_prog", "vertcode": "__default_instanced_vert", "fragcode": "glow_frag" }
  ],
  "shaders": [
    { "name": "glow", "renderprog": "glow_prog" }
  ],
  "materials": [
    { "name": "glow_mat", "shader": "glow", "properties": { "glow_color": [1, 0.5, 0.2] } }
  ]
}
```

## When something is wrong

A file that isn't there, or a part that names something that doesn't exist, stops the loading, and [the log](log.md) says what and where. At the start, that stops the game from starting.
