#ifndef GDK_INTERNAL_H_
#define GDK_INTERNAL_H_

#include "./gdk_engine.h"

#include <engine/structs/map.h>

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

// Which handles of a kind are in use, and which are free, kept so that nothing
// has to be searched. A handle is its place and never moves. The handles in
// use are kept packed in a list (a freed one's entry gets the last one's), to
// count them and walk them; the freed ones are kept on a stack, to hand one out
// again. Handles are handed out from 1 up, and the og objects' from the last
// one down (away from the numbers a game picks); each kind goes back to its
// own stack when freed.
template <int N>
class handle_pool
{
public:
  // all free (walks only the handles in use and on the stacks); a pool is
  // reset before it hands out its first handle
  void reset()
  {
    m_ready = true;
    for (int i = 0; i < m_count; ++i) {
      m_pos[m_live[i]] = 0;
    }
    m_count = 0;
    for (int i = 0; i < m_free_count; ++i) {
      m_on_stack[m_free[i]] = false;
    }
    m_free_count = 0;
    for (int i = 0; i < m_top_free_count; ++i) {
      m_on_stack[m_top_free[i]] = false;
    }
    m_top_free_count = 0;
    m_next = 1;
    m_next_top = N - 1;
  }

  bool used(int handle) const { return handle > 0 && handle < N && m_pos[handle] != 0; }
  // how many are in use, and the index-th of them (0 .. count - 1; the order
  // changes when one is freed)
  int count() const { return m_count; }
  int at(int index) const { return m_live[index]; }

  void take(int handle)
  {
    if (handle <= 0 || handle >= N || m_pos[handle] != 0) {
      return;
    }
    m_live[m_count] = handle;
    m_pos[handle] = ++m_count; // (its index + 1; 0: free)
  }

  void release(int handle)
  {
    if (!used(handle)) {
      return;
    }
    const int index = m_pos[handle] - 1;
    const int last = m_live[--m_count];
    m_live[index] = last;
    m_pos[last] = index + 1;
    m_pos[handle] = 0;
    if (!m_on_stack[handle]) {
      m_on_stack[handle] = true;
      if (handle > m_next_top) {
        m_top_free[m_top_free_count++] = handle;
      } else {
        m_free[m_free_count++] = handle;
      }
    }
  }

  // a free handle, not taken yet (0: none). A handle a game took itself may
  // still be on a stack or at a counter: it is passed by then.
  int free_handle()
  {
    if (!m_ready) {
      reset();
    }
    while (m_free_count > 0) {
      const int handle = m_free[m_free_count - 1];
      if (m_pos[handle] == 0) {
        return handle;
      }
      m_on_stack[handle] = false;
      --m_free_count;
    }
    while (m_next < N && m_pos[m_next] != 0) {
      ++m_next;
    }
    return m_next < N ? m_next : free_handle_from_top_stack();
  }

  int free_handle_from_top()
  {
    if (!m_ready) {
      reset();
    }
    const int handle = free_handle_from_top_stack();
    if (handle > 0) {
      return handle;
    }
    while (m_next_top > 0 && m_pos[m_next_top] != 0) {
      --m_next_top;
    }
    return m_next_top > 0 ? m_next_top : 0;
  }

private:
  int free_handle_from_top_stack()
  {
    while (m_top_free_count > 0) {
      const int handle = m_top_free[m_top_free_count - 1];
      if (m_pos[handle] == 0) {
        return handle;
      }
      m_on_stack[handle] = false;
      --m_top_free_count;
    }
    return 0;
  }

  int m_pos[N]; // in m_live, + 1; 0: free
  int m_live[N];
  int m_count;
  int m_free[N];
  int m_free_count;
  int m_top_free[N];
  int m_top_free_count;
  bool m_on_stack[N];
  int m_next;     // from it up, no handle was handed out yet
  int m_next_top; // from it down, the same for the og objects
  bool m_ready;
};

// the engine's items of one kind of handle, by handle, with their pool and
// a map back from the item to its handle; set() puts an item in its place,
// or NULL to free it. (The map's entries of freed items are left in it, as a
// removal moves all the entries after it: a lookup checks its answer against
// the table, and the map is made again from the handles in use when it holds
// twice as many entries as there are places.)
template <typename T, int N>
class handle_table
{
public:
  handle_table()
    : m_handles(N, hash_item)
  {}

  void reset()
  {
    for (int i = 0; i < m_pool.count(); ++i) {
      m_items[m_pool.at(i)] = NULL;
    }
    m_pool.reset();
    m_handles.clear();
  }

  T* operator[](int handle) const { return m_items[handle]; }

  void set(int handle, T* item)
  {
    m_items[handle] = item;
    if (item != NULL) {
      m_pool.take(handle);
      if (m_handles.size() >= 2 * N) {
        rebuild_handles();
      }
      m_handles.set(item, handle);
    } else {
      m_pool.release(handle);
    }
  }

  // the item's handle; 0: it has none
  int handle_of(const T* item) const
  {
    const int* handle = m_handles.get(item);
    return handle != NULL && m_items[*handle] == item ? *handle : 0;
  }

  int count() const { return m_pool.count(); }
  int at(int index) const { return m_pool.at(index); }
  int free_handle() { return m_pool.free_handle(); }
  int free_handle_from_top() { return m_pool.free_handle_from_top(); }

private:
  static _size hash_item(const T* const& item) { return (_size)((size_t)item >> 4); }

  void rebuild_handles()
  {
    m_handles.clear();
    for (int i = 0; i < m_pool.count(); ++i) {
      m_handles.set(m_items[m_pool.at(i)], m_pool.at(i));
    }
  }

  T* m_items[N];
  handle_pool<N> m_pool;
  structs::hashmap<const T*, int> m_handles;
};

struct runtime_state
{
  bool runtime_ready;

  ::scene::scene* scene;
  data::game_object* sun_host;
  ::scene::visual::material* default_material;

  handle_table<data::game_object, MAX_GDK_OBJECTS> objects;
  bool object_owned[MAX_GDK_OBJECTS];
  object_anim_state anim_states[MAX_GDK_OBJECTS];
  handle_pool<MAX_GDK_OBJECTS> playing; // (the objects whose clip plays)

  handle_table<::scene::visual::mesh, MAX_GDK_MESHES> meshes;
  bool mesh_owned[MAX_GDK_MESHES];
  ::scene::armature_ctl* mesh_armatures[MAX_GDK_MESHES];
  structs::list<::scene::animation*> mesh_animations[MAX_GDK_MESHES];
  data::m3d_loader::mesh_metadata mesh_m3d_meta[MAX_GDK_MESHES];
  bool mesh_has_m3d_meta[MAX_GDK_MESHES];

  handle_table<::scene::visual::material, MAX_GDK_MATERIALS> materials;
  bool material_owned[MAX_GDK_MATERIALS];

  handle_table<gl::texture, MAX_GDK_TEXTURES> textures;
  bool texture_owned[MAX_GDK_TEXTURES];
  _size texture_store_ids[MAX_GDK_TEXTURES];
  structs::string texture_keys[MAX_GDK_TEXTURES]; // (set with set_texture_key)
  data::asset<gl::texture>* texture_assets[MAX_GDK_TEXTURES];

  handle_table<gl::shader_code, MAX_GDK_SHADER_CODES> shader_codes;
  handle_table<gl::shader_program, MAX_GDK_SHADER_PROGRAMS> shader_programs;
  handle_table<gl::shader, MAX_GDK_SHADERS> shaders;

  handle_table<data::game_object, MAX_GDK_LIGHTS> lights;

  structs::list<_size> active_visibility_areas;

  structs::list<collision_event> collision_events;
  bool object_collision_flags[MAX_GDK_OBJECTS];

  structs::string assets_file;
  structs::string pipeline; // (of the config; empty: the engine's own choice)

  scene_slot scene_slots[MAX_GDK_SCENE_HANDLES];
  og_slot og_slots[MAX_GDK_OG_HANDLES];
  ::data::og_reader* og_readers[MAX_GDK_OG_READERS];
  link_slot link_slots[MAX_GDK_LINK_HANDLES];

  // (the slots' .used and these are set together)
  handle_pool<MAX_GDK_SCENE_HANDLES> scene_pool;
  handle_pool<MAX_GDK_OG_HANDLES> og_pool;
  handle_pool<MAX_GDK_LINK_HANDLES> link_pool;
};

runtime_state& state();
// a texture's name in the assets, kept so findTexture needn't search
void set_texture_key(int textureId, const structs::string& key);
int texture_by_key(const char* key);
// the texture keys forgotten (all handles are freed)
void clear_handle_maps();

object_anim_state* anim_state_for(int objectId);
// its clip plays, or stops (kept in the list update_animations goes through)
void set_clip_playing(int objectId, bool playing);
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
// a mesh's clips are worked out again when next asked for (it was set or changed)
void forget_mesh_clips(int mesh);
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
// the physics materials deleted, and the joints forgotten (their world
// deletes them)
void shutdown_physics();
data::game_object* spawn_light(::scene::light::light_type type);
void destroy_light_slot(int lightId);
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
