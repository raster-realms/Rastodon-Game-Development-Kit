# Shaders

| Constant | Value |
|----------|-------|
| `gdk::shader::SHADER_VERTEX` | `0` |
| `gdk::shader::SHADER_FRAGMENT` | `1` |

| Function | Description |
|----------|-------------|
| `int gdk::shader::loadShaderCode(const char* key, const char* filepath, int shaderType)` | Load a shader: a GLSL file, yours or made from Slang (below). The path is from the data folder. Returns code handle. |
| `int gdk::shader::createShaderProgram(const char* name, int vertCode, int fragCode)` | Link vertex + fragment code. |
| `int gdk::shader::createShader(const char* name, int renderProgram, int shadowProgram)` | Create engine shader from programs. |
| `int gdk::shader::loadShader(const char* name)` | Load prebuilt shader from assets. |
| `int gdk::shader::shaderExist(int shader)` | Returns `1` if valid. |

For now, the GDK targets GLES only.

Shaders are written in **GLSL** or in **[Slang](https://shader-slang.org)**; a game can have both.

- **GLSL**: the engine reads the file when the game starts. Leave out `#version`: the engine puts it in front. The `defines` of the asset file come before the text. A shader includes a file with `{-{ my_game/my_lib.glsl }-}`: the path is from `data/shaders`, or else from the folder of the shader.
- **Slang** needs its compiler, that does not come with the gdk: download it from [its releases](https://github.com/shader-slang/slang/releases). Only who writes shaders needs it, not who plays the game. `shader_tool <slangc> <data folder>` makes `x.frag` from `x.frag.slang` (and `x.vert` from `x.vert.slang`), for all there are in the data folder. The game loads `x.frag`.

The engine's own shaders are in Slang, and the GLSL made from them lies beside each. The libraries in the `lib` folders are `.slang` too, so only Slang shaders can include them: `#include "common/lib/transform.slang"`, from `data/shaders`.

For a shader of a material in Slang: `main` takes `MeshVaryings pin` (`common/lib/mesh_varyings.slang`) and returns `SurfaceTargets` (`pipelines/deferred/lib/surface_targets.slang`); see `pipelines/deferred/mesh/surface.frag.slang`. In GLSL, `in vec3 pass_world_pos`, `pass_world_normal`, `in vec2 pass_tex_coord`. Some rules for Slang:

- Uniforms keep their names, `setPassValue` and materials find them as in GLSL.
- What goes between the stages is in a struct; its fields have the same names in both. Parameters of `main` have names without underscores.
- A matrix stands on the right: `mul(position, viewMatrix)`.
- The defines a shader is used with are in lines at its top, `// variant: IS_INSTANCED`, a line for each set. `shader_tool` makes a file for every one.

Where shaders are, in `data/shaders`: `common` has what any pipeline can use (`mesh/mesh.vert`, the screen passes, the sky, the UI), `pipelines/<name>` what only one pipeline uses, `racing` those of a game. The files in a `lib` folder are only for including.
