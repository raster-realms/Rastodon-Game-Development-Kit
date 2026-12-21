#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/data/memstore/memstore.h>
#include <engine/data/memstore/memstore_resource.h>
#include <engine/game/game.h>
#include <engine/scene/visual/core/material.h>
#include <engine/scene/visual/meshes/mesh.h>
#include <platforms/gles/common/shaders/shader.h>
#include <string.h>

static int
register_asset_mesh(::scene::visual::mesh* mesh)
{
  if (mesh == NULL) {
    return 0;
  }

  const int meshHandle = gdk_rt::alloc_mesh_handle();
  if (meshHandle == 0) {
    return 0;
  }

  gdk_rt::runtime_state& rs = gdk_rt::state();
  rs.meshes[meshHandle] = mesh;
  rs.mesh_owned[meshHandle] = false;
  rs.mesh_armatures[meshHandle] = NULL;
  rs.mesh_animations[meshHandle].clear_size();
  rs.mesh_has_m3d_meta[meshHandle] = false;
  return meshHandle;
}

static int
register_asset_material(::scene::visual::material* mat)
{
  if (mat == NULL) {
    return 0;
  }

  const int materialHandle = gdk_rt::alloc_material_handle();
  if (materialHandle == 0) {
    return 0;
  }

  gdk_rt::runtime_state& rs = gdk_rt::state();
  rs.materials[materialHandle] = mat;
  rs.material_owned[materialHandle] = false;
  return materialHandle;
}

static int
register_asset_shader(::gl::shader* shader)
{
  if (shader == NULL) {
    return 0;
  }

  const int shaderHandle = gdk_rt::alloc_shader_handle();
  if (shaderHandle == 0) {
    return 0;
  }

  gdk_rt::runtime_state& rs = gdk_rt::state();
  rs.shaders[shaderHandle] = shader;
  return shaderHandle;
}

static int
register_asset_texture(::gl::texture* texture)
{
  if (texture == NULL) {
    return 0;
  }

  const int textureHandle = gdk_rt::alloc_texture_handle();
  if (textureHandle == 0) {
    return 0;
  }

  gdk_rt::runtime_state& rs = gdk_rt::state();
  rs.textures[textureHandle] = texture;
  rs.texture_owned[textureHandle] = false;
  rs.texture_store_ids[textureHandle] = cNPOS;
  rs.texture_keys[textureHandle] = NULL_STR;
  rs.texture_assets[textureHandle] = NULL;
  return textureHandle;
}

static const char*
empty_name(void)
{
  return "";
}

static ::data::memstore*
game_store(void)
{
  gdk_rt::ensure_runtime();
  if (game_instance == NULL) {
    return NULL;
  }
  return game_instance->assets;
}

// the bin the asset files' own meshes are kept in: their names need no bin
static const char* const OWN_MESH_BIN = "mesh";

// the names of the meshes and the bins, made from the store when it changes
// (the store keeps meshes by bin), so the names given out stay put
struct store_name_lists
{
  ::structs::list<::structs::string> meshes;
  ::structs::list<::structs::string> bins;
  int stamp;
};

static store_name_lists&
name_lists(::data::memstore* store)
{
  static store_name_lists lists;
  static bool made = false;
  int stamp = (int)store->bins.size();
  for (_size bi = 0; bi < store->bins.size(); ++bi) {
    const ::data::bin* bin = store->bins.values()[bi];
    stamp = stamp * 31 + (bin != NULL ? (int)bin->meshes.size() : 0);
  }
  if (made && stamp == lists.stamp) {
    return lists;
  }
  made = true;
  lists.stamp = stamp;
  lists.meshes.clear_size();
  lists.bins.clear_size();
  for (_size bi = 0; bi < store->bins.size(); ++bi) {
    const ::structs::string& binId = store->bins.keys()[bi];
    const ::data::bin* bin = store->bins.values()[bi];
    if (bin == NULL) {
      continue;
    }
    const bool own = binId == ::structs::string(OWN_MESH_BIN);
    if (!own) {
      lists.bins.push_back(binId);
    }
    for (_size mi = 0; mi < bin->meshes.size(); ++mi) {
      const ::structs::string& meshName = bin->meshes.keys()[mi];
      lists.meshes.push_back(own ? meshName : binId + "/" + meshName);
    }
  }
  return lists;
}

// a mesh by its name: "bin/mesh", or a mesh of the asset files, or else the
// first mesh of that name in any bin
static ::scene::visual::mesh*
find_store_mesh(::data::memstore* store, const char* name)
{
  const char* slash = strchr(name, '/');
  if (slash != NULL) {
    ::structs::string binId(name);
    binId = binId.substr(0, (_size)(slash - name));
    return store->mesh_in_bin(binId, ::structs::string(slash + 1));
  }
  const ::structs::string meshName(name);
  ::scene::visual::mesh* mesh = store->mesh_in_bin(::structs::string(OWN_MESH_BIN), meshName);
  for (_size bi = 0; mesh == NULL && bi < store->bins.size(); ++bi) {
    mesh = store->mesh_in_bin(store->bins.keys()[bi], meshName);
  }
  return mesh;
}

template <typename T>
static T*
stored(::structs::hashmap<::structs::string, ::data::stored_resource<T>*>& map, const char* name)
{
  ::data::stored_resource<T>** res = map[::structs::string(name)];
  return res != NULL && *res != NULL ? (*res)->get() : NULL;
}

// the handle the GDK has for it already; 0: none yet
template <typename T>
static int
handle_of(T* const* handles, int count, const T* thing)
{
  for (int i = 1; i < count; ++i) {
    if (handles[i] == thing) {
      return i;
    }
  }
  return 0;
}

// what the store has by that name; NULL: nothing
static void*
find_stored(::data::memstore* store, int kind, const char* name)
{
  switch (kind) {
    case gdk::assets::STORE_MATERIAL: {
      ::scene::visual::material** mat = store->materials_map[::structs::string(name)];
      return mat != NULL ? *mat : NULL;
    }
    case gdk::assets::STORE_SHADER:
      return stored(store->shaders, name);
    case gdk::assets::STORE_SHADER_PROGRAM:
      return stored(store->shader_programs, name);
    case gdk::assets::STORE_SHADER_CODE:
      return stored(store->shader_codes, name);
    case gdk::assets::STORE_TEXTURE: {
      return store
        ->get_resource_ref(NULL_STR, ::structs::string(name), ::data::res_type::RESTYPE_TEXTURE)
        .as_texture();
    }
    case gdk::assets::STORE_MESH:
      return find_store_mesh(store, name);
    case gdk::assets::STORE_BIN:
      return store->bin(::structs::string(name));
    default:
      return NULL;
  }
}

int
gdk::assets::resourceExist(int kind, const char* name)
{
  ::data::memstore* store = game_store();
  return store != NULL && name != NULL && find_stored(store, kind, name) != NULL ? 1 : 0;
}

int
gdk::assets::loadResource(int kind, const char* name)
{
  ::data::memstore* store = game_store();
  void* thing = store != NULL && name != NULL ? find_stored(store, kind, name) : NULL;
  if (thing == NULL) {
    return 0;
  }

  gdk_rt::runtime_state& rs = gdk_rt::state();
  switch (kind) {
    case gdk::assets::STORE_MATERIAL: {
      ::scene::visual::material* mat = (::scene::visual::material*)thing;
      const int known = handle_of(rs.materials, gdk_rt::MAX_GDK_MATERIALS, mat);
      return known != 0 ? known : register_asset_material(mat);
    }
    case gdk::assets::STORE_SHADER: {
      ::gl::shader* shader = (::gl::shader*)thing;
      const int known = handle_of(rs.shaders, gdk_rt::MAX_GDK_SHADERS, shader);
      return known != 0 ? known : register_asset_shader(shader);
    }
    case gdk::assets::STORE_SHADER_PROGRAM: {
      ::gl::shader_program* program = (::gl::shader_program*)thing;
      int handle = handle_of(rs.shader_programs, gdk_rt::MAX_GDK_SHADER_PROGRAMS, program);
      if (handle == 0 && (handle = gdk_rt::alloc_shader_program_handle()) != 0) {
        rs.shader_programs[handle] = program;
      }
      return handle;
    }
    case gdk::assets::STORE_SHADER_CODE: {
      ::gl::shader_code* code = (::gl::shader_code*)thing;
      int handle = handle_of(rs.shader_codes, gdk_rt::MAX_GDK_SHADER_CODES, code);
      if (handle == 0 && (handle = gdk_rt::alloc_shader_code_handle()) != 0) {
        rs.shader_codes[handle] = code;
      }
      return handle;
    }
    case gdk::assets::STORE_TEXTURE: {
      ::gl::texture* texture = (::gl::texture*)thing;
      const int known = handle_of(rs.textures, gdk_rt::MAX_GDK_TEXTURES, texture);
      return known != 0 ? known : register_asset_texture(texture);
    }
    case gdk::assets::STORE_MESH: {
      ::scene::visual::mesh* mesh = (::scene::visual::mesh*)thing;
      const int known = gdk_rt::mesh_handle_of(mesh);
      return known != 0 ? known : register_asset_mesh(mesh);
    }
    default:
      return 0; // (a bin is not loaded as one; its meshes are)
  }
}

int
gdk::assets::storeResourceCount(int kind)
{
  ::data::memstore* store = game_store();
  if (store == NULL) {
    return 0;
  }
  switch (kind) {
    case gdk::assets::STORE_MATERIAL:
      return (int)store->materials_map.size();
    case gdk::assets::STORE_SHADER:
      return (int)store->shaders.size();
    case gdk::assets::STORE_SHADER_PROGRAM:
      return (int)store->shader_programs.size();
    case gdk::assets::STORE_SHADER_CODE:
      return (int)store->shader_codes.size();
    case gdk::assets::STORE_TEXTURE:
      return (int)store->textures.size();
    case gdk::assets::STORE_MESH:
      return (int)name_lists(store).meshes.size();
    case gdk::assets::STORE_BIN:
      return (int)name_lists(store).bins.size();
    default:
      return 0;
  }
}

const char*
gdk::assets::storeResourceName(int kind, int index)
{
  ::data::memstore* store = game_store();
  if (store == NULL || index < 0) {
    return empty_name();
  }
  const ::structs::list<::structs::string>* keys = NULL;
  switch (kind) {
    case gdk::assets::STORE_MATERIAL:
      keys = &store->materials_map.keys();
      break;
    case gdk::assets::STORE_SHADER:
      keys = &store->shaders.keys();
      break;
    case gdk::assets::STORE_SHADER_PROGRAM:
      keys = &store->shader_programs.keys();
      break;
    case gdk::assets::STORE_SHADER_CODE:
      keys = &store->shader_codes.keys();
      break;
    case gdk::assets::STORE_TEXTURE:
      keys = &store->textures.keys();
      break;
    case gdk::assets::STORE_MESH:
      keys = &name_lists(store).meshes;
      break;
    case gdk::assets::STORE_BIN:
      keys = &name_lists(store).bins;
      break;
    default:
      return empty_name();
  }
  if (keys == NULL || index >= keys->size()) {
    return empty_name();
  }
  const char* name = (*keys)[index].cstr();
  return name != NULL ? name : empty_name();
}

int
gdk::assets::reloadAllAssetFiles(void)
{
  ::data::memstore* store = game_store();
  if (store == NULL) {
    return 0;
  }
  gdk_rt::forget_object_keys();
  return store->reload_all_asset_files();
}
