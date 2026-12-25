# User interface

The user interface is what is drawn over the scene: a score, a speedometer, a menu, a message. It is drawn in one moment of each frame, after the scene. Your code draws it in its `drawUI`, with the **painter** the GDK gives it.

The painter only exists during `drawUI`. You can't make one or keep one, so UI drawing can't happen at a moment when it would be lost or come out wrong.

## Drawing it

With a function, give `runGDK` your `drawUI` next to your `update`:

```cpp
int score = 0;

void update(float dt)
{
  // the game
}

void drawUI(gdk::ui::Painter& ui)
{
  char text[32];
  snprintf(text, sizeof(text), "Score: %d", score);
  ui.setPanelColor(0.0f, 0.0f, 0.0f, 0.6f);
  ui.panel(20.0f, 20.0f, 220.0f, 44.0f);
  ui.setTextColor(1.0f, 1.0f, 1.0f, 1.0f);
  ui.text(32.0f, 28.0f, 200.0f, gdk::ui::UI_ALIGN_LEFT, 24, text);
}

gdk::runGDK(update, drawUI);
```

With a [loop delegate](loop-delegate.md), override its `drawUI`:

```cpp
class Game : public gdk::LoopDelegate
{
public:
  void update(float dt) override { /* the game */ }
  void drawUI(gdk::ui::Painter& ui) override { drawHud(ui); }
};
```

Your own drawing functions take the painter as a parameter, `void drawHud(gdk::ui::Painter& ui)`, and pass it on to the ones they call.

## The painter

| Function | Description |
|----------|-------------|
| `void Painter::setOrigin(float x, float y)` | Where `0, 0` is on the screen for what is drawn from now on: for a part of the screen with its own interface, as in split screen. Set it back to `0, 0` after. |
| `void Painter::setTextColor(float r, float g, float b, float a)` | The colour of the text drawn from now on. |
| `void Painter::setPanelColor(float r, float g, float b, float a)` | The colour of the panels drawn from now on. |
| `void Painter::panel(float x, float y, float w, float h)` | A filled rectangle, its top left corner at `x`, `y`. |
| `void Painter::text(float x, float y, float boxW, int align, int fontH, const char* text)` | Text in a box `boxW` wide, aligned in it with `UI_ALIGN_LEFT`, `UI_ALIGN_CENTER` or `UI_ALIGN_RIGHT`; `fontH` is the font's height. |
| `void Painter::line(float x, float y, float w)` | A thin line, `w` long. |
| `void Painter::image(int texture, float x, float y, float w, float h)` | A texture drawn in a rectangle, its transparency kept. Nothing is drawn for an unknown texture handle. |

The colours stay as they are set until they are set again, also in the next frames.

## Measuring

These only measure, so they can be called at any time: in `update`, for example, to find which button the mouse is over.

| Function | Description |
|----------|-------------|
| `float gdk::ui::screenWidth(void)` | The screen's width, in the units the UI is drawn in: pixels, from the left. |
| `float gdk::ui::screenHeight(void)` | The screen's height, in pixels, from the top. |
| `float gdk::ui::textLineHeight(int fontH)` | How far apart two lines of text of that font height are. |
