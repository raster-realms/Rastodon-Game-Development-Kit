#include "./gdk.h"
#include "./gdk_scenes.h"
#include "./gdk_internal.h"

#include <engine/game/game.h>
#include <engine/scene/scene.h>

namespace gdk_rt {

static bool
scene_in_slot(const runtime_state& rs, ::scene::scene* scene)
{
  if (scene == NULL) {
    return false;
  }
  for (int handle = 1; handle < MAX_GDK_SCENE_HANDLES; ++handle) {
    if (rs.scene_slots[handle].used &&
        rs.scene_slots[handle].scene == scene) {
      return true;
    }
  }
  return false;
}

static void
auto_slot_runtime_scene(runtime_state& rs)
{
  if (!rs.runtime_ready || rs.scene == NULL || scene_in_slot(rs, rs.scene)) {
    return;
  }
  const int handle = alloc_scene_handle();
  if (handle <= 0) {
    return;
  }
  rs.scene_slots[handle].used = true;
  rs.scene_slots[handle].scene = rs.scene;
}

void
detach_runtime_from_scene(runtime_state& rs, ::scene::scene* scene)
{
  if (scene == NULL || game_instance == NULL) {
    return;
  }

  destroy_sun();

  if (rs.scene == scene) {
    for (int objectId = 1; objectId < MAX_GDK_OBJECTS; ++objectId) {
      ::data::game_object* obj = rs.objects[objectId];
      if (obj != NULL) {
        scene->remove_game_object(obj);
      }
    }
    if (::scene::scene::active_scene == scene) {
      game_instance->scene_unload();
    }
    rs.scene = NULL;
    rs.runtime_ready = false;
    rs.sun_host = NULL;
  }
}

int
alloc_scene_handle()
{
  runtime_state& rs = state();
  for (int handle = 1; handle < MAX_GDK_SCENE_HANDLES; ++handle) {
    if (!rs.scene_slots[handle].used) {
      return handle;
    }
  }
  return 0;
}

::scene::scene*
scene_for_handle(int handle)
{
  if (handle <= 0 || handle >= MAX_GDK_SCENE_HANDLES) {
    return NULL;
  }
  runtime_state& rs = state();
  if (!rs.scene_slots[handle].used) {
    return NULL;
  }
  return rs.scene_slots[handle].scene;
}

void
clear_scene_slot(int handle)
{
  if (handle <= 0 || handle >= MAX_GDK_SCENE_HANDLES) {
    return;
  }
  state().scene_slots[handle].used = false;
  state().scene_slots[handle].scene = NULL;
}

void
activate_scene(::scene::scene* scene)
{
  if (scene == NULL || game_instance == NULL) {
    return;
  }

  runtime_state& rs = state();

  if (rs.runtime_ready && rs.scene != NULL && rs.scene != scene) {
    auto_slot_runtime_scene(rs);
    detach_runtime_from_scene(rs, rs.scene);
  }

  rs.scene = scene;
  game_instance->scene_load(scene);
  if (scene->state == ::scene::scene::STATE_NULL) {
    scene->init();
  }

  if (rs.sun_host == NULL) {
    create_sun();
  }

  ::scene::camera* cam = scene->active_camera;
  if (cam != NULL && cam->pos().length2() < 0.0001f) {
    cam->set_pos(::math::vec3(0.0f, -8.0f, 4.0f));
    cam->set_look_at(::math::vec3(0.0f, 0.0f, 0.0f));
  }

  rs.runtime_ready = true;
}

void
release_all_scene_slots()
{
  runtime_state& rs = state();
  for (int handle = 1; handle < MAX_GDK_SCENE_HANDLES; ++handle) {
    if (!rs.scene_slots[handle].used) {
      continue;
    }
    ::scene::scene* scene = rs.scene_slots[handle].scene;
    if (scene != NULL) {
      if (rs.scene == scene) {
        detach_runtime_from_scene(rs, scene);
      } else if (scene->state != ::scene::scene::STATE_DEACTIVATED) {
        scene->uninit();
      }
      mSAFE_DELETE(scene);
    }
    clear_scene_slot(handle);
  }
}

} // namespace gdk_rt

int
gdk::scenes::appendScene(void)
{
  if (game_instance == NULL) {
    return 0;
  }

  const int handle = gdk_rt::alloc_scene_handle();
  if (handle <= 0) {
    return 0;
  }

  ::scene::scene* scene = new ::scene::scene("__gdk_scene");
  gdk_rt::runtime_state& rs = gdk_rt::state();
  rs.scene_slots[handle].used = true;
  rs.scene_slots[handle].scene = scene;
  gdk_rt::activate_scene(scene);
  return handle;
}

void
gdk::scenes::clearScene(int handle)
{
  ::scene::scene* scene = gdk_rt::scene_for_handle(handle);
  if (scene == NULL) {
    return;
  }

  gdk_rt::runtime_state& rs = gdk_rt::state();
  const bool wasActive = rs.scene == scene;
  if (wasActive) {
    gdk_rt::detach_runtime_from_scene(rs, scene);
    rs.default_material = NULL;
    gdk_rt::clear_rooms();
    rs.active_visibility_areas.clear_size();
  } else if (scene->state != ::scene::scene::STATE_DEACTIVATED) {
    scene->uninit();
  }

  mSAFE_DELETE(scene);
  gdk_rt::clear_scene_slot(handle);
}
