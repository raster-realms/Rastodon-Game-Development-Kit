#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/data/memstore/assets.h>
#include <engine/data/memstore/memstore_resource.h>
#include <engine/game/game.h>
#include <engine/settings.h>
#include <stdio.h>
#include <string.h>

static bool
path_has_extension(const char* path, const char* ext)
{
  if (path == NULL || ext == NULL) {
    return false;
  }
  const char* dot = strrchr(path, '.');
  if (dot == NULL) {
    return false;
  }
  for (int i = 0; ext[i] != '\0'; ++i) {
    char a = dot[i];
    char b = ext[i];
    if (a >= 'A' && a <= 'Z') {
      a = (char)(a - 'A' + 'a');
    }
    if (b >= 'A' && b <= 'Z') {
      b = (char)(b - 'A' + 'a');
    }
    if (a != b) {
      return false;
    }
  }
  return true;
}

static ::structs::string
resolve_data_path(const char* path)
{
  if (path == NULL || path[0] == '\0') {
    return NULL_STR;
  }
  if (path[0] == '/' || path[0] == '\\' ||
      (path[1] == ':' && ((path[0] >= 'A' && path[0] <= 'Z') ||
                          (path[0] >= 'a' && path[0] <= 'z')))) {
    return ::structs::string(path);
  }
  if (global_settings == NULL) {
    return ::structs::string(path);
  }
  return global_settings->data_dir + path;
}

static bool
load_asset_path(const ::structs::string& path, ::data::memstore* store)
{
  if (path == NULL_STR || store == NULL) {
    return true;
  }

  ::data::asset_load_args args;
  args.store = store;

  if (path_has_extension(path.cstr(), ".json")) {
    return ::data::load_assets_file(path, args);
  }

  const ::structs::string jsonPath = path + ".json";
  if (::platf::fileExists(jsonPath.cstr())) {
    return ::data::load_assets_file(jsonPath, args);
  }
  return ::data::load_assets_file(path, args);
}

static bool
load_asset_path(const ::structs::string& path)
{
  if (game_instance == NULL || game_instance->assets == NULL) {
    return false;
  }
  return load_asset_path(path, game_instance->assets);
}

void
gdk_rt::set_init_config(const ::structs::string& assets)
{
  runtime_state& rs = state();
  rs.assets_file = assets;
}

bool
gdk_rt::load_configured_assets()
{
  runtime_state& rs = state();
  if (game_instance == NULL || game_instance->assets == NULL) {
    return false;
  }

  if (rs.assets_file == NULL_STR) {
    return true;
  }

  const ::structs::string assetsPath = resolve_data_path(rs.assets_file.cstr());
  if (!::platf::fileExists(assetsPath.cstr())) {
    mLOG(::platf::log_type::FATAL,
         "GDK: asset file \"%s\" not found.",
         assetsPath.cstr());
    return false;
  }

  if (!load_asset_path(assetsPath)) {
    mLOG(::platf::log_type::FATAL,
         "GDK: failed to load assets from \"%s\".",
         assetsPath.cstr());
    return false;
  }

  return true;
}


int
gdk::assets::loadAssetsFile(const char* path)
{
  if (path == NULL || path[0] == '\0' || game_instance == NULL ||
      game_instance->assets == NULL) {
    return 0;
  }
  const ::structs::string resolved = resolve_data_path(path);
  return load_asset_path(resolved, game_instance->assets) ? 1 : 0;
}
