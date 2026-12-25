#ifndef TOOLS_EDITOR_CORE_EDITOR_ORBIT_H_
#define TOOLS_EDITOR_CORE_EDITOR_ORBIT_H_

#include <stddef.h>
#include <engine/math/vec3.h>
#include "./editor_viewport.h"

namespace scene {
class cam_ball_ctl;
class camera;
}

namespace editorCore {

struct EditorOrbit
{
  ::scene::cam_ball_ctl* ball;
  bool orbitDrag;
  bool panDrag;
  bool rmbPending;
  bool mmbPending;
  ImVec2 rmbStart;
  ImVec2 mmbStart;

  EditorOrbit()
    : ball(NULL)
    , orbitDrag(false)
    , panDrag(false)
    , rmbPending(false)
    , mmbPending(false)
    , rmbStart(0.0f, 0.0f)
    , mmbStart(0.0f, 0.0f)
  {}
};

void editorOrbitEnsure(EditorOrbit& orbit, const char* name);
void editorOrbitShutdown(EditorOrbit& orbit);
void editorOrbitSync(EditorOrbit& orbit,
                       const math::vec3& camTarget,
                       float camDistance);
void editorOrbitHandleNav(EditorOrbit& orbit,
                             const EditorViewport& vp,
                             math::vec3& camTarget,
                             float& camDistance,
                             bool inputAllowed);
void editorOrbitDrawViewGizmos(EditorOrbit& orbit,
                                   EditorViewport& vp,
                                   float camDistance);
void editorOrbitFrameAabb(EditorOrbit& orbit,
                             math::vec3& camTarget,
                             float& camDistance,
                             const math::vec3& bmin,
                             const math::vec3& bmax);
bool editorOrbitNavBlocked(const EditorViewport& vp);

} // namespace editorCore

#endif
