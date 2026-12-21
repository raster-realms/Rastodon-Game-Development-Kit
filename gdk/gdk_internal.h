#ifndef GDK_INTERNAL_H_
#define GDK_INTERNAL_H_

#include "./gdk_engine.h"

namespace data {
class og_definition;
class og_reader;
} // namespace data

namespace gdk_rt {

// an object's clip: which one, where in it (between frames: 2.5), and whether
// it plays and loops
struct object_anim_state
{
  bool used;
  bool playing;
  bool looping;
  int clip;
  float frame;
  // a still pose between clip/frame and blendClip/blendFrame, at blendT
  bool blending;
  int blendClip;
  float blendFrame;
  float blendT;
  // a clip of the object's own keys moves it from where it stood: keysBase,
  // the place it was moved from; keysWritten, where it was put last
  bool keysPlaced;
  ::math::mat4 keysBase;
  ::math::mat4 keysWritten;
};

struct collision_event
{
  int object;
  int hit_object;
  math::vec3 position;
  math::vec3 normal;
  float penetration;
};

static const int MAX_GDK_SCENE_HANDLES = 32;
static const int MAX_GDK_OG_HANDLES = 64;
static const int MAX_GDK_OG_READERS = 16;

struct scene_slot
{
  bool used;
  ::scene::scene* scene;
};

struct og_slot
{
  bool used;
  int object_id;
};

struct link_slot
{
  bool used;
  data::object_link* link;
};

struct runtime_state
{
  bool runtime_ready;

  ::scene::scene* scene;
  data::game_object* sun_host;
  ::scene::visual::material* default_material;

  data::game_object* objects[MAX_GDK_OBJECTS];
  bool object_owned[MAX_GDK_OBJECTS];
  object_anim_state anim_states[MAX_GDK_OBJECTS];

  ::scene::visual::mesh* meshes[MAX_GDK_MESHES];
  bool mesh_owned[MAX_GDK_MESHES];
  ::scene::armature_ctl* mesh_armatures[MAX_GDK_MESHES];
  structs::list<::scene::animation*> mesh_animations[MAX_GDK_MESHES];
  data::m3d_loader::mesh_metadata mesh_m3d_meta[MAX_GDK_MESHES];
  bool mesh_has_m3d_meta[MAX_GDK_MESHES];

  ::scene::visual::material* materials[MAX_GDK_MATERIALS];
  bool material_owned[MAX_GDK_MATERIALS];

  gl::texture* textures[MAX_GDK_TEXTURES];
  bool texture_owned[MAX_GDK_TEXTURES];
  _size texture_store_ids[MAX_GDK_TEXTURES];
  structs::string texture_keys[MAX_GDK_TEXTURES];
  data::asset<gl::texture>* texture_assets[MAX_GDK_TEXTURES];

  gl::shader_code* shader_codes[MAX_GDK_SHADER_CODES];
  gl::shader_program* shader_programs[MAX_GDK_SHADER_PROGRAMS];
  gl::shader* shaders[MAX_GDK_SHADERS];

  data::game_object* lights[MAX_GDK_LIGHTS];

  structs::list<_size> active_visibility_areas;

  structs::list<collision_event> collision_events;
  bool object_collision_flags[MAX_GDK_OBJECTS];

  structs::string assets_file;
  structs::string pipeline; // (of the config; empty: the engine's own choice)

  scene_slot scene_slots[MAX_GDK_SCENE_HANDLES];
  og_slot og_slots[MAX_GDK_OG_HANDLES];
  ::data::og_reader* og_readers[MAX_GDK_OG_READERS];
  link_slot link_slots[MAX_GDK_LINK_HANDLES];
};

runtime_state& state();

object_anim_state* anim_state_for(int objectId);
object_anim_state* ensure_anim_state(int objectId);
// a mesh's clips: how many (0: none), and one's name, frames and length
int mesh_clip_count(int mesh);
// the GDK handle of the object's mesh; 0: none
int mesh_handle_for_object(int objectId);
bool mesh_clip(int mesh, int clip, const char*& name, int& frames, float& seconds);
// 1: the clip is the keys of the mesh's own node, which move the object
bool mesh_clip_is_keys(int mesh, int clip);
// the store's bins were read again: the nodes' keys are looked for again
void forget_object_keys();
// the object in its state's clip and frame (its clip put in place first, as
// the objects of one mesh share its armature)
void pose_object(int objectId);
// the object's clip changed: its skin texture for the GPU
void object_clip_changed(int objectId);

void shutdown_runtime();
// closes the audio device, when a sound opened it
void shutdown_sound();
void update_animations(float dt);
void update_visibility();
// the rooms: the scene's own, so the lights in them are culled by them too (an
// empty list without a scene)
visibility_graph& rooms();
void clear_rooms();


int alloc_mesh_handle();
int alloc_material_handle();
int alloc_shader_code_handle();
int alloc_shader_program_handle();
int alloc_shader_handle();
int alloc_texture_handle();
int alloc_light_handle();
bool mesh_in_use(::scene::visual::mesh* mesh);
void set_mesh_material(::scene::visual::mesh* mesh, ::scene::visual::material* mat);

void create_sun();
void destroy_sun();
::scene::light_ctl* sun_ctl_for();
data::game_object* sun_for();
data::game_object* spawn_mesh_object(
  int objectId,
  ::scene::visual::mesh* mesh,
  data::game_object::game_obj_type objType = data::game_object::OBJTYPE_STATIC);
void shutdown_phys_materials();
data::game_object* spawn_light(::scene::light::light_type type);
void destroy_light_slot(int lightId);
data::game_object* spawn_gi_volume_object(int objectId);
void destroy_object_slot(int objectId);

void clear_collision_events();
void attach_object_collider(int objectId, geom::collider* collider);
void remove_object_collider(int objectId);
void set_object_collision_type(int objectId,
                               data::game_object::game_obj_type type);
bool merge_tree_raycast(geom::aabb_tree& tree,
                        const geom::ray& ray,
                        geom::collider* exclude,
                        geom::raycast_res& best,
                        bool& anyHit,
                        float maxDist);
int collect_objects_in_sphere(const math::vec3& center,
                              float radius,
                              uint32 treeMask,
                              int* objectIds,
                              int maxObjects);
int collect_objects_in_aabb(const geom::aabb& box,
                            uint32 treeMask,
                            int* objectIds,
                            int maxObjects);

void set_init_config(const structs::string& assets);
bool load_configured_assets();

int alloc_scene_handle();
::scene::scene* scene_for_handle(int handle);
void clear_scene_slot(int handle);
void release_all_scene_slots();
void activate_scene(::scene::scene* scene);
void detach_runtime_from_scene(runtime_state& rs, ::scene::scene* scene);

int alloc_object_id();
int alloc_og_object_id();
int alloc_og_handle();
int alloc_link_handle();
int object_id_for_og_handle(int handle);
int ensure_link_handle(data::object_link* link);
void clear_og_slot(int handle);
void clear_link_slot(int handle);
data::game_object* spawn_og_object(int objectId, data::og_reader* reader);
void close_og_reader(int reader);
bool instance_og_on_object(int objectId, data::og_definition* definition);
bool transfer_object_slot(int fromId, int toId);

void ensure_og_object_ids(data::og_instance* inst);
void merge_og_instance_visibility_graph(data::og_instance* inst);

// the GDK's types (gdk_types.h) as the engine's math, where the conversions of
// gdk_engine_types.h do not reach: to work with a value, or an array (the same
// floats in the same order)
static_assert(sizeof(gdk::Vec2) == sizeof(::math::vec2) && sizeof(gdk::Vec3) == sizeof(::math::vec3),
              "the GDK's vectors and the engine's: the same floats");
inline ::math::vec3
eng(const gdk::Vec3& v)
{
  return v;
}
inline const ::math::vec3*
eng(const gdk::Vec3* v)
{
  return reinterpret_cast<const ::math::vec3*>(v);
}
inline const ::math::vec2*
eng(const gdk::Vec2* v)
{
  return reinterpret_cast<const ::math::vec2*>(v);
}

// the delegate given to the gdk::runGDK that is running; NULL: none
gdk::LoopDelegate* active_loop_delegate();
// the drawUI function given to the gdk::runGDK that is running; NULL: none
gdk::DrawUIFunction active_draw_ui();
// the frame's user interface: the running game's drawUI, given a painter
void draw_ui_frame();

} // namespace gdk_rt

#endif
