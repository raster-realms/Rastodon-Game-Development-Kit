# Init config

`gdk::Config` holds the settings the GDK starts with. Fill in what you need and give it to `gdk::initGDKConfig`. Anything you leave empty (0 or `NULL`) takes its default.

```cpp
gdk::Config cfg = {};             // everything empty: all defaults
cfg.width = 1280;
cfg.height = 720;
cfg.title = "My Game";
cfg.dataDir = "./data/";
cfg.assetsFile = "game_assets.json";
gdk::initGDKConfig(&cfg);
```

| Field | What it is | If left empty |
|-------|------------|---------------|
| `width`, `height` | The window's size in pixels. | 1280 x 720 |
| `title` | The window's title. | "GDK" |
| `dataDir` | The folder your game's files are in, from the folder the game is started in. Every other path (asset files, textures, models) is relative to it. | `./data/` |
| `assetsFile` | Your game's asset list, a `.json` file in the data folder (see below). | None: nothing is loaded |
| `pipeline` | How the picture is made: a `.json` file in the data folder listing the render passes (see below). | The simple pipeline built into the engine |
| `logFile` | A file the [log](log.md) is also written into, from the folder the game is started in. | None: the console only |

## What is loaded, and when

### During `gdk::initGDKConfig`

In this order:

1. **The window opens**, with the size and title from the config.
2. **The engine loads its own files**: its shaders and its font. They are built into the engine's library, so your game doesn't ship them.
3. **Your asset list is loaded**: `assetsFile`, from the data folder, if you gave one. If the file isn't there, or it has a mistake, the start fails and [the log](log.md) says why.
4. **The render pipeline is loaded**: `pipeline`, or the built-in simple one if you gave none. A mistake in it is named in [the log](log.md), and the start fails.

When `initGDKConfig` returns, everything on your asset list is ready to use.

### The two pipelines

The GDK comes with two pipeline files, in its `pipelines` folder:

| File | What it draws |
|------|---------------|
| `simple.json` | Lit objects, with no shadows. It is cheap, and it is built into the engine: it is what you get when `pipeline` is left empty. |
| `deferred.json` | Everything: shadows, global illumination, ambient occlusion, bloom, the sky's clouds and smoothed edges. It costs more. |

To use `deferred.json`, copy it into your data folder's `pipelines` folder and name it in the config:

```cpp
cfg.pipeline = "pipelines/deferred.json";
```

You can also start from either file and make a pipeline of your own; what such a file can hold is on the [Pipeline format](pipeline-format.md) page.

### What an asset list is

An asset list is a `.json` file that names the things your game uses: textures, models, materials, fonts and shaders. What it can hold is on the [Asset file format](asset-file-format.md) page.

### Later, while the game runs

Nothing has to be on the asset list. You can also load things when you need them:

- `gdk::assets::loadAssetsFile("level2_assets.json")` loads another asset list.
- `gdk::mesh::loadMesh("models/car.obj")` loads one model, `gdk::texture::loadTexture("textures/road.png")` one picture.

Loading during the game takes time in that frame, so a big load is best done between levels.
