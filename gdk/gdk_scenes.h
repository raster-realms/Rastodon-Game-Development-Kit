#ifndef GDK_SCENES_H_
#define GDK_SCENES_H_

// Scenes of their own: not in the public GDK until they are worked out. Used by
// the samples.
#include "./gdk.h"

namespace gdk {
/// Scenes of their own, beside the one the GDK opens with.
namespace scenes {
int appendScene(void);
void clearScene(int handle);
} // namespace scenes
} // namespace gdk

#endif
