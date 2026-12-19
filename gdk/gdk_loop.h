#ifndef GDK_LOOP_H_
#define GDK_LOOP_H_

#ifdef __cplusplus

namespace gdk {

namespace ui {
class Painter;
}

/// Your code, run at set moments of each frame; give it to gdk::runGDK().
class LoopDelegate
{
public:
  virtual ~LoopDelegate() = default;

  /// Your game's code for the frame: the keys and the mouse are just read; the
  /// physics and the drawing come after it.
  virtual void update(float dt) { (void)dt; }
  /// Before each physics step; `dt` is the step's time.
  virtual void beforeSceneUpdate(float dt) { (void)dt; }
  /// After each physics step; `dt` is the step's time.
  virtual void afterSceneUpdate(float dt) { (void)dt; }
  /// After all physics, before the scene is drawn.
  virtual void beforeRender(float dt) { (void)dt; }
  /// After the scene is drawn, before the user interface.
  virtual void afterRender(float dt) { (void)dt; }
  /// Draw your user interface here, with ui; it is drawn over the scene.
  virtual void drawUI(gdk::ui::Painter& ui) { (void)ui; }
  /// End of the frame; everything is drawn.
  virtual void afterFrame(float dt) { (void)dt; }
};

} // namespace gdk

#endif

#endif
