# Pipeline format

A pipeline file says how each frame's picture is made. It is a `.json` file with two lists:

- **`textures`**: the pictures the passes draw into and read from, besides the screen.
- **`passes`**: the steps that make the picture, in the order they run.

The config's `pipeline` names the file. Left empty, the GDK uses the simple pipeline built into the engine. The GDK's `pipelines` folder has `simple.json` and `deferred.json` to start from.

A small but complete pipeline:

```json
{
  "textures": [
    { "name": "render_albedo", "format": "rgba8" },
    { "name": "render_position", "format": "rgba32f" },
    { "name": "render_normal", "format": "rgba16f" },
    { "name": "render_emission", "format": "rgba16f" },
    { "name": "render_depthmap", "format": "depth" },
    { "name": "default_shadow_depthmap", "format": "depth", "size": "shadow_map" },
    { "name": "screen_albedo", "format": "rgba8", "filter": "linear" },
    { "name": "screen_albedo2", "format": "rgba8", "filter": "linear" }
  ],
  "passes": [
    "gbuffer",
    {
      "name": "lights",
      "shaders": {
        "lights": "./shaders/pipelines/deferred/lights/light.frag",
        "shadow_mask": "./shaders/pipelines/deferred/shadow/shadow_mask.frag",
        "shadow_blur": "./shaders/pipelines/deferred/shadow/shadow_blur.frag"
      }
    },
    { "name": "compose", "shader": "./shaders/pipelines/deferred/screenspace/compose.frag" },
    { "name": "display", "shader": "./shaders/common/screen/screen.frag" }
  ]
}
```

## Textures

Each texture has a name and a format; the rest is optional.

| Key | What it is | Values |
|-----|------------|--------|
| `name` | The texture's name. Passes find it by this name. | Any word |
| `format` | What each pixel holds. | `rgba8` (colour), `rgba16f` and `rgba32f` (numbers beyond 0..1), `depth` (distance) |
| `filter` | How it looks when it is read between pixels. Optional. | `nearest` (sharp, the default) or `linear` (smooth) |
| `size` | How big it is. Optional. | `render` (the picture's size, the default) or `shadow_map` (the shadow map's size) |
| `debug` | `true`: made only in debug builds, for looking inside the frame. Optional. | `true` or `false` |

## Passes

A pass is either just its name, like `"gbuffer"`, or an object with more about it:

| Key | What it is |
|-----|------------|
| `name` | The pass's name: one of the engine's passes (below), or one of yours. |
| `shader` | The shader the pass draws with: a `.frag` file, its path from the data folder. |
| `shaders` | For a pass that draws with several shaders: each one by the name the pass knows it by. |
| `settings` | Values for the shader, by the name of the uniform: a number, a list of up to four numbers, or `true` / `false`. |
| `reads` | Only for your own passes: which texture goes into which uniform of the shader. |
| `writes` | Only for your own passes: the texture to draw into. Left out, the pass draws the picture itself. |

Every name, of a texture or a pass, may be there only once.

## The engine's passes

| Pass | What it does | Needs before it | Needs the textures | Draws with |
|------|--------------|-----------------|--------------------|------------|
| `shadows` | Draws the shadow map. | | `default_shadow_depthmap` | |
| `gbuffer` | Draws the scene's objects: their colour, position, normal, glow and depth. | | `render_albedo`, `render_position`, `render_normal`, `render_emission`, `render_depthmap` | |
| `gi_bake` | Bakes the [GI volumes](gi-volumes.md) that are waiting. | | | |
| `lights` | Lights the scene. | `gbuffer` | `screen_albedo`, `screen_albedo2`, `default_shadow_depthmap` | `shaders`: `lights`, `shadow_mask`, `shadow_blur` |
| `ssao_gi` | Darkens corners and creases (ambient occlusion). | `gbuffer` | `screen_albedo`, `screen_albedo2` | `shader` |
| `bloom` | Makes bright parts glow. | `gbuffer` | `screen_albedo`, `screen_albedo2`, `screen_bloom` | `shader` |
| `sky` | Draws the sky's clouds. | `gbuffer` | `render_depthmap` | `shaders`: `noise`, `clouds`, `blend` |
| `compose` | Puts it together, with exposure and gamma. | `gbuffer` | `screen_albedo`, `screen_albedo2` | `shader` |
| `antialias` | Smooths the edges. | `compose` | `screen_albedo`, `screen_albedo2` | `shader` |
| `display` | Shows the picture on the screen. Every pipeline needs it. | `compose` | `screen_albedo` | `shader` |

Leave a pass out and the picture simply goes without it: no `shadows`, no shadows.

## Your own passes

Any other name is a pass of yours. It needs a `shader`, or code of yours given with `gdk::render::addPass`.

For example, a pass that takes the colour out of the picture, for a flashback or a game over screen. In the pipeline, it goes after `compose`, so it gets the finished picture:

```json
"passes": [
  "gbuffer",
  { "name": "lights", "shaders": { ... } },
  { "name": "compose", "shader": "./shaders/pipelines/deferred/screenspace/compose.frag" },
  {
    "name": "grey",
    "shader": "./shaders/grey.frag",
    "reads": { "picture": "picture" },
    "settings": { "strength": 1.0 }
  },
  { "name": "display", "shader": "./shaders/common/screen/screen.frag" }
]
```

- `reads` gives the shader's `picture` uniform the picture so far: the texture named `picture` is always the picture as the passes before made it.
- `settings` gives its `strength` uniform a value: `1.0` all grey, `0.0` no change.
- It has no `writes`, so what it draws becomes the picture the next pass gets.

The shader, `data/shaders/grey.frag`:

```glsl
uniform sampler2D picture;
uniform float strength;

in vec2 pass_uv; // where on the picture, 0 to 1

layout(location = 0) out vec4 fragColor;

void main()
{
  vec3 colour = texture(picture, pass_uv).rgb;
  float grey = dot(colour, vec3(0.299, 0.587, 0.114));
  fragColor = vec4(mix(colour, vec3(grey), strength), 1.0);
}
```

To change `strength` while the game runs, for a slow fade to grey:

```cpp
gdk::render::setPassSetting("grey", "strength", fade); // fade from 0 to 1
```

For more than one shader over the picture, or textures of your own, give the pass code: see the [Render passes](render-passes.md) page.

## When something is wrong

The file is checked when the game starts. A mistake, such as a pass that needs a texture the file doesn't have, or a shader file that isn't there, stops the start, and [the log](log.md) says what it is and in which pass.
