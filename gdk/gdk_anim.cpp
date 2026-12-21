#include "./gdk.h"
#include "./gdk_internal.h"

#include <string.h>

int
gdk::anim::clipCount(int mesh)
{
  return gdk_rt::mesh_clip_count(mesh);
}

int
gdk::anim::findClip(int mesh, const char* name)
{
  if (name == NULL) {
    return -1;
  }
  const int count = gdk_rt::mesh_clip_count(mesh);
  for (int clip = 0; clip < count; ++clip) {
    const char* clipName;
    int frames;
    float seconds;
    if (gdk_rt::mesh_clip(mesh, clip, clipName, frames, seconds) && strcmp(clipName, name) == 0) {
      return clip;
    }
  }
  return -1;
}

int
gdk::anim::getClip(int mesh, int clip, Clip& info)
{
  const char* name;
  int frames;
  float seconds;
  if (!gdk_rt::mesh_clip(mesh, clip, name, frames, seconds)) {
    return 0;
  }
  info.name = name;
  info.frames = frames;
  info.seconds = seconds;
  return 1;
}

static bool
mesh_has_clip(int object, int clip)
{
  return clip >= 0 && clip < gdk_rt::mesh_clip_count(gdk_rt::mesh_handle_for_object(object));
}

// the object's state, if its mesh has that clip; no longer blended
static gdk_rt::object_anim_state*
state_with_clip(int object, int clip)
{
  gdk_rt::object_anim_state* anim = gdk_rt::ensure_anim_state(object);
  if (anim == NULL || !mesh_has_clip(object, clip)) {
    return NULL;
  }
  anim->blending = false;
  if (anim->clip != clip) {
    anim->clip = clip;
    gdk_rt::object_clip_changed(object);
  }
  return anim;
}

int
gdk::anim::playClip(int object, ClipFrame from, int loop)
{
  gdk_rt::object_anim_state* anim = state_with_clip(object, from.clip);
  if (anim == NULL) {
    return 0;
  }
  gdk_rt::set_clip_playing(object, true);
  anim->looping = loop != 0;
  anim->frame = from.frame;
  gdk_rt::pose_object(object);
  return 1;
}

void
gdk::anim::stopClip(int object)
{
  gdk_rt::object_anim_state* anim = gdk_rt::anim_state_for(object);
  if (anim != NULL) {
    gdk_rt::set_clip_playing(object, false);
  }
}

int
gdk::anim::setClipFrame(int object, ClipFrame at)
{
  gdk_rt::object_anim_state* anim = state_with_clip(object, at.clip);
  if (anim == NULL) {
    return 0;
  }
  gdk_rt::set_clip_playing(object, false);
  anim->frame = at.frame;
  gdk_rt::pose_object(object);
  return 1;
}

int
gdk::anim::blendClipFrames(int object, ClipFrame a, ClipFrame b, float t)
{
  // (the node's own keys blend only with themselves)
  const int mesh = gdk_rt::mesh_handle_for_object(object);
  if (!mesh_has_clip(object, b.clip) ||
      gdk_rt::mesh_clip_is_keys(mesh, a.clip) != gdk_rt::mesh_clip_is_keys(mesh, b.clip)) {
    return 0;
  }
  gdk_rt::object_anim_state* anim = state_with_clip(object, a.clip);
  if (anim == NULL) {
    return 0;
  }
  gdk_rt::set_clip_playing(object, false);
  anim->frame = a.frame;
  anim->blending = true;
  anim->blendClip = b.clip;
  anim->blendFrame = b.frame;
  anim->blendT = t;
  gdk_rt::pose_object(object);
  return 1;
}

gdk::anim::ClipFrame
gdk::anim::objectClipFrame(int object)
{
  ClipFrame at = { -1, 0.0f };
  if (gdk_rt::mesh_clip_count(gdk_rt::mesh_handle_for_object(object)) == 0) {
    return at;
  }
  gdk_rt::object_anim_state* anim = gdk_rt::ensure_anim_state(object);
  if (anim != NULL) {
    at.clip = anim->clip;
    at.frame = anim->frame;
  }
  return at;
}

int
gdk::anim::objectClipPlaying(int object)
{
  gdk_rt::object_anim_state* anim = gdk_rt::anim_state_for(object);
  return anim != NULL && anim->playing ? 1 : 0;
}

int
gdk::anim::objectClipLooping(int object)
{
  gdk_rt::object_anim_state* anim = gdk_rt::anim_state_for(object);
  return anim != NULL && anim->playing && anim->looping ? 1 : 0;
}
