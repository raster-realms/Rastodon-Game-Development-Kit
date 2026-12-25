#ifndef TOOLS_EDITOR_CORE_EDITOR_GIZMO_H_
#define TOOLS_EDITOR_CORE_EDITOR_GIZMO_H_

#include <engine/math/basis.h>
#include <engine/math/mat3.h>
#include <engine/math/mat4.h>
#include <ImGuizmo.h>

namespace editorCore {

struct EditorGizmoScale
{
  bool usingScale;
  math::basis saved;

  EditorGizmoScale()
    : usingScale(false)
  {}
};

inline void
editorGizmoPrepareMatrix(math::mat4& localtrans,
                            ImGuizmo::OPERATION op,
                            ImGuizmo::MODE mode,
                            const math::basis& world,
                            bool single)
{
  localtrans.identity();
  if (single && (mode == ImGuizmo::LOCAL || op == ImGuizmo::SCALE)) {
    localtrans.setRot(world.rot());
  }
  localtrans.setPos(world.pos());
}

inline void
editorGizmoApplyMotion(math::basis& world,
                          ImGuizmo::OPERATION op,
                          ImGuizmo::MODE mode,
                          const math::mat4& localtrans,
                          const math::mat4& deltamat,
                          bool single)
{
  if (op == ImGuizmo::TRANSLATE) {
    world.translate(deltamat.getPos());
    return;
  }
  if (op != ImGuizmo::ROTATE) {
    return;
  }
  if (single && mode == ImGuizmo::LOCAL) {
    world.set_rot(localtrans.getRot());
    return;
  }
  world.set_rot(localtrans.getRot() * world.rot());
  if (!single) {
    const math::vec3 pivot = localtrans.getPos();
    const math::vec3 rel = world.pos() - pivot;
    world.set_pos(localtrans.getRot() * rel + pivot);
  }
}

inline math::basis
editorGizmoGroupScaleSpace(const math::mat4& localtrans,
                               const math::vec3& meanPos)
{
  const math::vec3 newscal = localtrans.getScale();
  math::mat4 scalMat;
  scalMat.identity();
  scalMat.right() *= newscal.x;
  scalMat.dir() *= newscal.y;
  scalMat.up() *= newscal.z;
  math::basis w;
  w.identity();
  w.set_scale(scalMat.mat3());
  w.set_pos(meanPos);
  return w;
}

inline void
editorGizmoApplyGroupScale(math::basis& world,
                               const math::basis& savedWorld,
                               const math::basis& scaleSpace)
{
  math::basis ortac = savedWorld;
  ortac.set_pos(ortac.pos() - scaleSpace.pos());
  ortac = scaleSpace * ortac;
  world.set_pos(ortac.pos());
  world.set_scale(ortac.scale());
}

inline void
editorGizmoApplyScale(math::basis& world,
                         const math::mat4& localtrans,
                         EditorGizmoScale& st)
{
  if (!st.usingScale) {
    st.saved = world;
    st.usingScale = true;
  }
  math::mat4 invrot;
  invrot.identity();
  invrot.setRot(st.saved.invrot());
  const math::vec3 newscal = (invrot * localtrans).getScale();
  math::mat3 scal = st.saved.scale();
  scal.right() *= newscal.x;
  scal.dir() *= newscal.z;
  scal.up() *= newscal.y;
  world = st.saved;
  world.set_scale(scal);
}

inline void
editorGizmoScaleTick(EditorGizmoScale& st)
{
  if (!ImGuizmo::IsUsing()) {
    st.usingScale = false;
  }
}

} // namespace editorCore

#endif
