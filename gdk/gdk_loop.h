#ifndef GDK_LOOP_H_
#define GDK_LOOP_H_

#ifdef __cplusplus

namespace gdk {

/// Your code, run at set moments of each frame; give it to gdk::loopGDK().
class LoopDelegate
{
public:
  virtual ~LoopDelegate() = default;

  /// Start of the frame; input is already read.
  virtual void beforeFrame(float dt) { (void)dt; }
  /// Before each physics step; `dt` is the step's time.
  virtual void beforeSceneUpdate(float dt) { (void)dt; }
  /// After each physics step; `dt` is the step's time.
  virtual void afterSceneUpdate(float dt) { (void)dt; }
  /// After all physics, before the scene is drawn.
  virtual void beforeRender(float dt) { (void)dt; }
  /// After the scene is drawn, before the user interface.
  virtual void afterRender(float dt) { (void)dt; }
  /// End of the frame; everything is drawn.
  virtual void afterFrame(float dt) { (void)dt; }
};

} // namespace gdk

#endif

#endif
