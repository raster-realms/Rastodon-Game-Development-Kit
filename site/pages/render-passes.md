# Render passes

How a frame is made is in a JSON file of `data/pipelines`, the config's `pipeline` picks one. It lists the textures the passes draw in, and the passes in their order. Each pass has what it draws with and its settings in the file:

```json
{
  "name": "ssao",
  "shader": "./shaders/pipelines/deferred/screenspace/ssao.frag",
  "settings": { "hbao_bias": 0.05, "hbao_intensity": 2.0, "hbao_contrast": 1.12 }
}
```

A setting is a uniform of the shader with that name: a number, a list of up to four, or `true` and `false` (an `int` in the shader).

A game can put in passes of its own. If a shader over the whole picture is all it takes, the file is enough, no code:

```json
{
  "name": "old_film",
  "shader": "./my_game/shaders/old_film.frag",
  "reads": { "tex": "picture", "depth": "render_depthmap" },
  "settings": { "strength": 0.4 }
}
```

- `reads`: the textures for the uniforms of the shader. `picture` is the picture so far: before `compose` the lit scene without exposure and gamma, after it the finished one.
- `writes`: a texture of the file to draw in. Left out, the result is the new picture.
- The shader gets `in vec2 pass_uv` (0 to 1 over the picture) and, if it wants them, `t`, `dt`, `viewMatrix`, `projectionMatrix`, `viewProjectionInverse`, `view_cam_pos` and `view_cam_dir`.

For more than that, give the pass some code with the same name. With a `shader` in the file the code goes first and can hand it values; without one the code does all of it.

```cpp
class OldFilm : public gdk::render::Pass
{
  void bind() override { gdk::render::setPassValue("scratches", scratches); }
};
static OldFilm oldFilm;
gdk::render::addPass("old_film", &oldFilm); // before initGDK
```

| Function | Description |
|----------|-------------|
| `void gdk::render::addPass(const char* name, Pass* pass)` | Code for the pass of that name, before `initGDK`. |
| `void gdk::render::setPassValue(const char* uniform, int value)` | In `Pass::bind`: gives the shader's uniform of that name a value. |
| `void gdk::render::setPassValue(const char* uniform, float value)` | The same for a `float`. |
| `void gdk::render::setPassValue(const char* uniform, const gdk::Vec3& value)` | The same for a `vec3`. |
| `void gdk::render::setPassValue(const char* uniform, const gdk::Vec4& value)` | The same for a `vec4`. |
| `void gdk::render::setPassTexture(const char* uniform, int texture)` | In `Pass::bind`: a texture for the shader. |
| `int gdk::render::setPassSetting(const char* pass, const char* name, float value)` | Another value for a setting of the file, of any pass. 0: the file has no such setting. Also with `const float* values, int count`. |
