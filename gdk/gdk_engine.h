#ifndef GDK_ENGINE_H_
#define GDK_ENGINE_H_

// Private: for our own games and tools that reach past the gdk into the engine.
// It is not given away with gdk.h, and what includes it cannot be either.

#include "./gdk.h"

#include <engine/geom/boxes/aabb.h>
#include <engine/input/keyboard.h>
#include <engine/input/mouse.h>
#include <engine/structs/list.h>
#include <engine/data/objects/enums.h>
#include <engine/data/objects/object.h>
#include <engine/geom/collisions/colliders/collider.h>
#include <engine/geom/collisions/colliders/collres.h>
#include <engine/data/m3d/m3d_loader.h>
#include <engine/data/memstore/memstore.h>
#include <engine/data/memstore/memstore_resource.h>
#include <engine/scene/visibility_graph.h>
#include <engine/scene/armature/armature_ctl_instance.h>
#include <engine/scene/animations/animation.h>
#include <engine/scene/lights/light.h>
#include <engine/scene/scene.h>
#include <engine/scene/visual/meshes/mesh.h>
#include <engine/scene/visual/meshes/meshinstance.h>
#include <engine/structs/string.h>

namespace data {
class object_link;
}

namespace gl {
class shader;
class shader_code;
class shader_program;
class texture;
}

namespace gdk_rt {

static const int MAX_GDK_OBJECTS = 20480;
static const int MAX_GDK_MESHES = 4096;
static const int MAX_GDK_MATERIALS = 1024;
static const int MAX_GDK_SHADER_CODES = 512;
static const int MAX_GDK_SHADER_PROGRAMS = 512;
static const int MAX_GDK_SHADERS = 512;
static const int MAX_GDK_TEXTURES = 1024;
static const int MAX_GDK_LIGHTS = 512;
static const int MAX_GDK_LINK_HANDLES = 1024;

// from a handle of the gdk to the engine's object; NULL: there is none
data::game_object* object_for(int objectId);
::scene::visual::mesh* mesh_for(int meshId);
::scene::visual::mesh_instance* mesh_instance_for(int objectId);
::scene::visual::material* material_for(int materialId);
gl::texture* texture_for(int textureId);
::scene::armature_ctl_instance* armature_for(int objectId);
data::game_object* light_for(int lightId);
::scene::light_ctl* light_ctl_for(int lightId);
geom::collider* collider_for(int objectId);
data::object_link* link_for_handle(int handle);
const data::m3d_loader::mesh_metadata* m3d_metadata_for(int meshId);

// and back; 0: there is none
int object_id_for(data::game_object* obj);
int ensure_scene_object_id(data::game_object* obj);
int mesh_handle_of(::scene::visual::mesh* mesh);
int mesh_handle_for_object(int objectId);

::scene::visual::material* default_material();
data::game_object* scene_root_object();
::scene::scene* active_scene();
math::mat4 object_world_transform(int objectId);
void sync_object_drawable(int objectId);
void finalize_scene_object(data::game_object* obj);
void ensure_runtime();
void push_collision_event(data::game_object* obj,
                          const geom::collision_result& collres);

} // namespace gdk_rt

#endif
