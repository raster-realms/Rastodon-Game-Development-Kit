# Asset resources

Everything an [asset file](asset-file-format.md) lists is kept in one store, by its kind and its name. These functions load asset files into it, and give you handles to what is in it, to use with the other GDK functions.

## Loading asset files

| Function | Description |
|----------|-------------|
| `int gdk::assets::loadAssetsFile(const char* path)` | Loads an asset file, its path from the data folder, with all it lists. Returns `1` if it worked, `0` if not; [the log](log.md) says why. |
| `int gdk::assets::reloadAllAssetFiles(void)` | Loads again the asset files that changed on the disk since they were loaded, so you see a changed texture or material without restarting. Returns how many it loaded again. |

The config's `assetsFile` is loaded at the start; load more when you need them:

```cpp
gdk::assets::loadAssetsFile("level2_assets.json"); // a level's own assets, when it starts
```

## The kinds of resources

| Kind | What it is | Its name |
|------|------------|----------|
| `gdk::assets::STORE_MESH` | A model. | As the asset file names it: `"crate"`. A model of a bin: `"bin/model"`. |
| `gdk::assets::STORE_MATERIAL` | A material. | As the asset file names it. |
| `gdk::assets::STORE_TEXTURE` | A texture. | As the asset file names it. |
| `gdk::assets::STORE_SHADER` | A shader: what a material draws with. | As the asset file names it. |
| `gdk::assets::STORE_SHADER_PROGRAM` | A shader program, of the shader code it is made from. | As the asset file names it. |
| `gdk::assets::STORE_SHADER_CODE` | The code of one shader stage. | As the asset file names it. |
| `gdk::assets::STORE_BIN` | A bin: one file with many models, made from a scene. It is not loaded as one; its models are. | As the asset file names it. |

A model's name needs its bin only when two bins have a model of that name: `"crate"` is looked for in the asset files' own models first, then in each bin.

## Getting a handle

A handle is the `int` the rest of the GDK takes: a mesh handle for `gdk::object::createObject`, a material handle for `gdk::material::setMeshMaterial`, and so on.

| Function | Description |
|----------|-------------|
| `int gdk::assets::loadResource(int kind, const char* name)` | The handle of the resource of that kind and name. Asked again, it gives the same handle. Returns `0` if the store has no such resource, and for a bin. |
| `int gdk::assets::resourceExist(int kind, const char* name)` | `1` if the store has a resource of that kind and name. |

```cpp
const int crate = gdk::assets::loadResource(gdk::assets::STORE_MESH, "crate");
const int hero = gdk::assets::loadResource(gdk::assets::STORE_MESH, "characters/hero");
const int glow = gdk::assets::loadResource(gdk::assets::STORE_MATERIAL, "glow_mat");
gdk::material::setMeshMaterial(crate, glow);
gdk::object::createObject(1, crate);
```

## Looking through the store

To see what is loaded, for a tool, a debug view, or to find a model's name:

| Function | Description |
|----------|-------------|
| `int gdk::assets::storeResourceCount(int kind)` | How many resources of that kind the store has. |
| `const char* gdk::assets::storeResourceName(int kind, int index)` | The name of one, `index` from `0` to the count less one; the name `loadResource` takes. It lasts until asset files are loaded or loaded again. `""` if there is none. |

```cpp
// every model, with the names to load them by
for (int i = 0; i < gdk::assets::storeResourceCount(gdk::assets::STORE_MESH); ++i) {
  printf("%s\n", gdk::assets::storeResourceName(gdk::assets::STORE_MESH, i));
}
```
