#include "./gdk_game.h"
#include "./gdk_internal.h"

#include <engine/data/memstore/assets.h>
#include <engine/physics/clock.h>
#include <engine/scene/visual/core/material.h>
#include <engine/scene/visual/meshes/box.h>
#include <engine/scene/visual/meshes/uvsphere.h>

namespace gdk_app {

game::game()
  : ::game()
{
  if (gdk_rt::state().pipeline != NULL_STR) {
    set_pipeline(gdk_rt::state().pipeline);
  }
}

game::~game()
{
}

static void
init_light_meshes()
{
  if (game_instance == NULL || game_instance->assets == NULL) {
    return;
  }

  ::scene::visual::material* lightProjMaterial =
    game_instance->assets->get_resource<::scene::visual::material>(
      "__light_proj_mat");
  if (lightProjMaterial != NULL) {
    const ::math::vec3 bsize = ::math::vec3(1.0f);
    ::scene::light::light_mesh_box = new ::scene::visual::box_mesh(
      "__lights_box_mesh", bsize, lightProjMaterial);
    ::scene::light::light_mesh_sphere = new ::scene::visual::uv_sphere_mesh(
      "__lights_sphere_mesh", lightProjMaterial, 8, 8, 1.0f);
  }
}

bool
game::on_game_init()
{
  if (!::game::on_game_init()) {
    return false;
  }

  if (!gdk_rt::load_configured_assets()) {
    return false;
  }

  init_light_meshes();

  gdk_rt::ensure_runtime();
  return true;
}

bool
game::on_game_uninit()
{
  gdk_rt::release_all_scene_slots();
  gdk_rt::shutdown_runtime();
  return ::game::on_game_uninit();
}

bool
game::update_game()
{
  gdk_rt::clear_collision_events();
  // (once per frame, so the time of the frame, not that of a physics step)
  const float dt = (float)::physics::clock::global.dt_frame;
  gdk_rt::update_animations(dt);
  gdk_rt::update_visibility();
  return true;
}

bool
game::update_ui_state()
{
  gdk_rt::draw_ui_frame();
  return true;
}

} // namespace gdk_app
