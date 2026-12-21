#include "./gdk_internal.h"

#include <engine/game/game.h>
#include <engine/data/objects/og/og_definition.h>
#include <engine/data/objects/og/og_reader.h>
#include <engine/data/objects/og/og_instance.h>
#include <engine/geom/spline/path_follower.h>
#include <engine/geom/transform.h>
#include <engine/geom/collisions/colliders/collider.h>
#include <engine/geom/collisions/colliders/collres.h>
#include <engine/geom/collisions/aabbtree.h>
#include <engine/geom/ray.h>
#include <engine/geom/sphere.h>
#include <engine/scene/animations/animation.h>
#include <engine/data/bin/bin.h>
#include <engine/data/memstore/memstore.h>
#include <engine/scene/scene.h>
#include <engine/scene/lights/lightctl.h>
#include <engine/scene/visual/core/material.h>
#include <engine/scene/visual/core/drawable_instance.h>

#include <math.h>

namespace gdk_rt {

static runtime_state g_state;

static bool
valid_object_id(int objectId)
{
  return objectId > 0 && objectId < MAX_GDK_OBJECTS;
}

static void
warn_invalid_object_id(int objectId, const char* apiName)
{
  mLOG(::platf::log_type::WARNING,
       "GDK: %s: object id %d is out of range (use 1..%d).",
       apiName != NULL ? apiName : "api",
       objectId,
       MAX_GDK_OBJECTS - 1);
}

static bool
valid_mesh_id(int meshId)
{
  return meshId > 0 && meshId < MAX_GDK_MESHES;
}

static bool
valid_material_id(int materialId)
{
  return materialId > 0 && materialId < MAX_GDK_MATERIALS;
}

runtime_state&
state()
{
  return g_state;
}

::data::game_object*
object_for(int objectId)
{
  if (!valid_object_id(objectId)) {
    return NULL;
  }
  return g_state.objects[objectId];
}

::scene::visual::mesh*
mesh_for(int meshId)
{
  if (!valid_mesh_id(meshId)) {
    return NULL;
  }
  return g_state.meshes[meshId];
}

::scene::visual::material*
material_for(int materialId)
{
  if (!valid_material_id(materialId)) {
    return NULL;
  }
  return g_state.materials[materialId];
}

int
alloc_mesh_handle()
{
  return g_state.meshes.free_handle();
}

int
alloc_material_handle()
{
  return g_state.materials.free_handle();
}

int
alloc_shader_code_handle()
{
  return g_state.shader_codes.free_handle();
}

int
alloc_shader_program_handle()
{
  return g_state.shader_programs.free_handle();
}

int
alloc_shader_handle()
{
  return g_state.shaders.free_handle();
}

int
alloc_texture_handle()
{
  return g_state.textures.free_handle();
}

int
alloc_light_handle()
{
  return g_state.lights.free_handle();
}

::gl::texture*
texture_for(int textureId)
{
  if (textureId <= 0 || textureId >= MAX_GDK_TEXTURES) {
    return NULL;
  }
  return g_state.textures[textureId];
}

::data::game_object*
light_for(int lightId)
{
  if (lightId <= 0 || lightId >= MAX_GDK_LIGHTS) {
    return NULL;
  }
  return g_state.lights[lightId];
}

::scene::light_ctl*
light_ctl_for(int lightId)
{
  ::data::game_object* obj = light_for(lightId);
  if (obj == NULL) {
    return NULL;
  }
  return obj->light_ctl().ref();
}

::scene::visual::mesh_instance*
mesh_instance_for(int objectId)
{
  ::data::game_object* obj = object_for(objectId);
  if (obj == NULL) {
    return NULL;
  }
  return mDYN_CAST(::scene::visual::mesh_instance*, obj->drawable_inst().ref());
}

bool
mesh_in_use(::scene::visual::mesh* mesh)
{
  if (mesh == NULL) {
    return false;
  }
  for (int i = 0; i < g_state.objects.count(); ++i) {
    ::scene::visual::mesh_instance* minst = mesh_instance_for(g_state.objects.at(i));
    if (minst != NULL && minst->get_mesh() == mesh) {
      return true;
    }
  }
  return false;
}

void
set_mesh_material(::scene::visual::mesh* mesh, ::scene::visual::material* mat)
{
  if (mesh == NULL || mat == NULL) {
    return;
  }
  ::scene::visual::material_refs_list& refs = mesh->meshdata.default_mat_refs;
  if (refs.size() == 0) {
    refs.push_back(mat->get_reference());
    return;
  }
  for (_size i = 0; i < refs.size(); ++i) {
    refs[i] = mat->get_reference();
  }
}

::scene::armature_ctl_instance*
armature_for(int objectId)
{
  ::scene::visual::mesh_instance* minst = mesh_instance_for(objectId);
  if (minst == NULL) {
    return NULL;
  }
  return minst->armature_ctl_instance.ref();
}

object_anim_state*
anim_state_for(int objectId)
{
  if (!valid_object_id(objectId) || !g_state.anim_states[objectId].used) {
    return NULL;
  }
  return &g_state.anim_states[objectId];
}

int
mesh_handle_of(::scene::visual::mesh* mesh)
{
  return mesh != NULL ? g_state.meshes.handle_of(mesh) : 0;
}

int
mesh_handle_for_object(int objectId)
{
  ::scene::visual::mesh_instance* minst = mesh_instance_for(objectId);
  if (minst == NULL) {
    return 0;
  }
  return mesh_handle_of(minst->get_mesh());
}

object_anim_state*
ensure_anim_state(int objectId)
{
  if (!valid_object_id(objectId) || object_for(objectId) == NULL) {
    return NULL;
  }
  object_anim_state& anim = g_state.anim_states[objectId];
  if (!anim.used) {
    anim = object_anim_state();
    anim.used = true;
  }
  return &anim;
}

// the animations of a mesh's clip, one per joint; NULL: the mesh has no
// clips of its own (the armature's animations are its one clip)
static ::scene::animation* const*
clip_animations(int mesh, int clip, int numJoints)
{
  if (mesh <= 0 || mesh >= MAX_GDK_MESHES || numJoints <= 0 || clip < 0 ||
      !g_state.mesh_has_m3d_meta[mesh]) {
    return NULL;
  }
  const int clips = g_state.mesh_m3d_meta[mesh].actions.size();
  if (clip >= clips || g_state.mesh_animations[mesh].size() < numJoints * clips) {
    return NULL;
  }
  return &g_state.mesh_animations[mesh][clip * numJoints];
}

static ::scene::armature_ctl*
mesh_armature(int mesh)
{
  ::scene::visual::mesh* m = mesh_for(mesh);
  return m != NULL ? m->get_armature_ctl() : NULL;
}

// the keys of the bin nodes, by the mesh each is drawn with: found in one pass
// over the bins, again when there are more bins
static _size
hash_mesh(const ::scene::visual::mesh* const& mesh)
{
  return (_size)((size_t)mesh >> 4);
}
static ::structs::hashmap<const ::scene::visual::mesh*, ::scene::animation*>
  s_keys_by_mesh(MAX_GDK_MESHES, hash_mesh);
static _size s_keys_bins = cNPOS;

// a mesh's clips: the skeleton's, then the clip of the node's own keys;
// worked out once a mesh
struct clip_fact
{
  const char* name;
  int frames;
  float seconds;
  bool ok;
};
struct mesh_clips
{
  bool known;
  ::scene::visual::mesh* mesh;
  int skeleton; // (how many of the clips are the skeleton's)
  ::scene::animation* keys;
  ::structs::list<clip_fact> clips;
};
static mesh_clips s_mesh_clips[MAX_GDK_MESHES];

void
forget_mesh_clips(int mesh)
{
  if (mesh > 0 && mesh < MAX_GDK_MESHES) {
    s_mesh_clips[mesh].known = false;
    s_mesh_clips[mesh].clips.clear_size();
  }
}

void
forget_object_keys()
{
  s_keys_by_mesh.clear();
  s_keys_bins = cNPOS;
  for (int i = 0; i < g_state.meshes.count(); ++i) {
    forget_mesh_clips(g_state.meshes.at(i));
  }
}

static ::scene::animation*
find_object_keys(::scene::visual::mesh* mesh)
{
  if (game_instance == NULL || game_instance->assets == NULL) {
    return NULL;
  }
  ::data::memstore* store = game_instance->assets;
  if (s_keys_bins != store->bins.size()) {
    s_keys_by_mesh.clear();
    s_keys_bins = store->bins.size();
    for (_size bi = 0; bi < store->bins.size(); ++bi) {
      ::data::bin* bin = store->bins.values()[bi];
      if (bin == NULL || bin->scene == NULL) {
        continue;
      }
      const ::structs::list<::data::game_object*>& nodes = bin->scene->objects();
      for (_size ni = 0; ni < nodes.size(); ++ni) {
        ::data::game_object* node = nodes[ni];
        if (node == NULL || node->animation == NULL || node->animation->frames.size() < 2) {
          continue;
        }
        ::scene::visual::mesh_instance* inst =
          mDYN_CAST(::scene::visual::mesh_instance*, node->drawable_inst().ref());
        if (inst != NULL && s_keys_by_mesh.get(inst->get_mesh()) == NULL) {
          s_keys_by_mesh.set(inst->get_mesh(), node->animation); // (the first, as before)
        }
      }
    }
  }
  ::scene::animation* const* keys = s_keys_by_mesh.get(mesh);
  return keys != NULL ? *keys : NULL;
}

static int
skeleton_clip_count(int mesh)
{
  ::scene::armature_ctl* armature = mesh_armature(mesh);
  if (armature == NULL || armature->joints.size() == 0) {
    return 0;
  }
  if (g_state.mesh_has_m3d_meta[mesh] && g_state.mesh_m3d_meta[mesh].actions.size() > 0) {
    return clip_animations(mesh, 0, (int)armature->joints.size()) != NULL
             ? g_state.mesh_m3d_meta[mesh].actions.size()
             : 0;
  }
  // an armature with animations of its own, from no .m3d: one clip
  for (uint32 ji = 0; ji < armature->joints.size(); ++ji) {
    if (armature->joints[ji].animation != NULL &&
        armature->joints[ji].animation->num_keyframes() > 0) {
      return 1;
    }
  }
  return 0;
}

static clip_fact
skeleton_clip_fact(int mesh, int clip)
{
  clip_fact fact = {"", 0, 0.0f, false};
  ::scene::armature_ctl* armature = mesh_armature(mesh);
  const int numJoints = (int)armature->joints.size();
  ::scene::animation* const* anims = clip_animations(mesh, clip, numJoints);
  for (int ji = 0; ji < numJoints; ++ji) {
    ::scene::animation* a = anims != NULL ? anims[ji] : armature->joints[ji].animation;
    if (a != NULL) {
      fact.frames = ::math::fmax(fact.frames, (int)a->num_keyframes());
    }
  }
  if (anims != NULL) {
    const ::data::m3d_loader::action_desc& act = g_state.mesh_m3d_meta[mesh].actions[clip];
    fact.name = act.name.cstr();
    fact.seconds = (float)act.duration_msec / 1000.0f;
  }
  if (fact.seconds <= 0.0f) {
    fact.seconds = fact.frames > 1 ? (float)(fact.frames - 1) / 25.0f : 0.0f; // (none in the file: 25 a second)
  }
  fact.ok = fact.frames > 0;
  return fact;
}

static const mesh_clips*
clips_of(int mesh)
{
  ::scene::visual::mesh* m = mesh_for(mesh);
  if (m == NULL) {
    return NULL;
  }
  mesh_clips& entry = s_mesh_clips[mesh];
  if (entry.known && entry.mesh == m) {
    return &entry;
  }
  entry.known = true;
  entry.mesh = m;
  entry.clips.clear_size();
  entry.skeleton = skeleton_clip_count(mesh);
  for (int clip = 0; clip < entry.skeleton; ++clip) {
    entry.clips.push_back(skeleton_clip_fact(mesh, clip));
  }
  entry.keys = find_object_keys(m);
  if (entry.keys != NULL) {
    clip_fact fact;
    fact.name = entry.keys->id.cstr();
    fact.frames = (int)entry.keys->frames.size();
    fact.seconds = entry.keys->frames[fact.frames - 1].timestamp - entry.keys->frames[0].timestamp;
    if (fact.seconds <= 0.0f) {
      fact.seconds = (float)(fact.frames - 1) / 25.0f; // (no times in the file: 25 a second)
    }
    fact.ok = true;
    entry.clips.push_back(fact);
  }
  return &entry;
}

// the node's own keys, if its mesh has them
static ::scene::animation*
mesh_object_keys(int mesh)
{
  const mesh_clips* info = clips_of(mesh);
  return info != NULL ? info->keys : NULL;
}

int
mesh_clip_count(int mesh)
{
  const mesh_clips* info = clips_of(mesh);
  return info != NULL ? (int)info->clips.size() : 0;
}

bool
mesh_clip_is_keys(int mesh, int clip)
{
  const mesh_clips* info = clips_of(mesh);
  return info != NULL && info->keys != NULL && clip == info->skeleton;
}

bool
mesh_clip(int mesh, int clip, const char*& name, int& frames, float& seconds)
{
  const mesh_clips* info = clips_of(mesh);
  if (info == NULL || clip < 0 || clip >= (int)info->clips.size()) {
    return false;
  }
  const clip_fact& fact = info->clips[clip];
  name = fact.name;
  frames = fact.frames;
  seconds = fact.seconds;
  return fact.ok;
}

// the object's clip in the armature the objects of its mesh share
static bool
put_clip_in_place(int objectId, const object_anim_state& anim)
{
  ::scene::armature_ctl_instance* inst = armature_for(objectId);
  if (inst == NULL || inst->armature_ctl == NULL) {
    return false;
  }
  ::scene::armature_ctl* armature = inst->armature_ctl;
  const int numJoints = (int)armature->joints.size();
  ::scene::animation* const* anims =
    clip_animations(mesh_handle_for_object(objectId), anim.clip, numJoints);
  if (anims != NULL) {
    for (int ji = 0; ji < numJoints; ++ji) {
      armature->joints[ji].animation = anims[ji];
    }
  }
  return true;
}

void
object_clip_changed(int objectId)
{
  object_anim_state* anim = anim_state_for(objectId);
  ::scene::armature_ctl_instance* inst = armature_for(objectId);
  if (anim == NULL || inst == NULL ||
      mesh_clip_is_keys(mesh_handle_for_object(objectId), anim->clip) ||
      !put_clip_in_place(objectId, *anim)) {
    return;
  }
  ::scene::armature_ctl* armature = inst->armature_ctl;
  char clipKey[160];
  const char* armId = armature->id.getLength() > 0 ? armature->id.cstr()
                     : (armature->name.getLength() > 0 ? armature->name.cstr()
                                                       : "clip");
  ::platf::snprintf(clipKey, sizeof(clipKey), "%s#%d", armId, anim->clip);
  inst->ensure_skin_texture(::structs::string(clipKey), 0);
}

// the joints' local transforms at that frame of the clip
static bool
pose_joints(int objectId, ::scene::armature_ctl_instance* ctl, int clip, float frame)
{
  const char* name;
  int frames;
  float seconds;
  object_anim_state place = {};
  place.clip = clip;
  if (!mesh_clip(mesh_handle_for_object(objectId), clip, name, frames, seconds) ||
      !put_clip_in_place(objectId, place)) {
    return false;
  }
  const float last = (float)(frames - 1);
  const float at = frame < 0.0f ? 0.0f : (frame > last ? last : frame);
  const int frame0 = (int)at;
  const int frame1 = frame0 < frames - 1 ? frame0 + 1 : frame0;
  ctl->set_anim_frame((uint32)frame0, (uint32)frame1, at - (float)frame0);
  return true;
}

// between two places: positions and sizes in a straight line, turns the
// short way round (a matrix halfway between two turns would be smaller)
static ::math::basis
between_places(const ::math::basis& a, const ::math::basis& b, float t)
{
  const ::math::basis p = a.lerp(b, t);
  return ::math::basis(p.pos(), p.rot().normal(), p.scale());
}

// where the node's keys put it at that frame
static ::math::basis
keys_place(::scene::animation* keys, float frame)
{
  const float last = (float)(keys->frames.size() - 1);
  const float at = frame < 0.0f ? 0.0f : (frame > last ? last : frame);
  const uint32 frame0 = (uint32)at;
  const uint32 frame1 = frame0 < (uint32)last ? frame0 + 1 : frame0;
  return between_places(::math::basis(keys->frames[frame0].transform),
                        ::math::basis(keys->frames[frame1].transform), at - (float)frame0);
}

// a place as a matrix: its position, turn and size
static ::math::mat4
place_matrix(const ::math::basis& place)
{
  ::math::mat4 m;
  m.setRot(place.rot());
  m = m * ::math::mat4(place.scale());
  m.setPos(place.pos());
  m.e33 = 1.0f; // (a matrix made from a 3x3 one has 0 there)
  return m;
}

static bool
same_matrix(const ::math::mat4& a, const ::math::mat4& b)
{
  const float* pa = &a.e00;
  const float* pb = &b.e00;
  for (int i = 0; i < 16; ++i) {
    if (fabsf(pa[i] - pb[i]) > 1e-4f) {
      return false;
    }
  }
  return true;
}

// a clip of the object's own keys: the object is moved by them, from where it
// stood when it first played one; moved by the game meanwhile, from there
static void
pose_object_keys(int objectId, object_anim_state& anim)
{
  ::data::game_object* obj = object_for(objectId);
  ::scene::animation* keys = mesh_object_keys(mesh_handle_for_object(objectId));
  ::geom::transform* tr = obj != NULL ? obj->transform().ref() : NULL;
  if (keys == NULL || tr == NULL) {
    return;
  }
  ::math::basis place = keys_place(keys, anim.frame);
  if (anim.blending) {
    const float t = anim.blendT < 0.0f ? 0.0f : (anim.blendT > 1.0f ? 1.0f : anim.blendT);
    place = between_places(place, keys_place(keys, anim.blendFrame), t);
  }
  // (the move from the keys' first frame)
  const ::math::mat4 move =
    place_matrix(keys_place(keys, 0.0f)).inverse() * place_matrix(place);
  const ::math::mat4 now = place_matrix(tr->local());
  if (!anim.keysPlaced) {
    anim.keysBase = now;
    anim.keysPlaced = true;
  } else if (!same_matrix(now, anim.keysWritten)) {
    // (the game's own move, from where the keys had put it)
    anim.keysBase = now * anim.keysWritten.inverse() * anim.keysBase;
  }
  tr->set_local(anim.keysBase * move);
  anim.keysWritten = place_matrix(tr->local());
  sync_object_drawable(objectId);
}

void
pose_object(int objectId)
{
  object_anim_state* anim = anim_state_for(objectId);
  if (anim != NULL && mesh_clip_is_keys(mesh_handle_for_object(objectId), anim->clip)) {
    pose_object_keys(objectId, *anim);
    return;
  }
  ::scene::armature_ctl_instance* ctl = armature_for(objectId);
  if (anim == NULL || ctl == NULL) {
    return;
  }
  if (!anim->blending) {
    // one clip: drawn from the clip's baked texture where the shader has one
    ctl->set_skin_texture_used(true);
    if (pose_joints(objectId, ctl, anim->clip, anim->frame)) {
      ctl->update(0.0f, ::math::cMAT4_IDENTITY);
    }
    return;
  }
  // two moments: each joint between its two poses, drawn from the joints
  if (!pose_joints(objectId, ctl, anim->blendClip, anim->blendFrame)) {
    return;
  }
  static ::structs::list<::math::mat4> poseB;
  poseB = ctl->local_joint_transforms;
  if (!pose_joints(objectId, ctl, anim->clip, anim->frame)) {
    return;
  }
  const float t = anim->blendT < 0.0f ? 0.0f : (anim->blendT > 1.0f ? 1.0f : anim->blendT);
  for (_size ji = 0; ji < ctl->local_joint_transforms.size() && ji < poseB.size(); ++ji) {
    ctl->local_joint_transforms[ji].lerp(poseB[ji], t);
  }
  ctl->set_skin_texture_used(false);
  ctl->update(0.0f, ::math::cMAT4_IDENTITY);
}

::scene::visual::material*
default_material()
{
  if (g_state.default_material != NULL) {
    return g_state.default_material;
  }
  if (game_instance == NULL || game_instance->assets == NULL) {
    return NULL;
  }
  ::scene::visual::material** mat =
    game_instance->assets->materials_map["__default_generic"];
  if (mat != NULL) {
    g_state.default_material = *mat;
  }
  if (g_state.default_material == NULL) {
    mat = game_instance->assets->materials_map["default"];
    if (mat != NULL) {
      g_state.default_material = *mat;
    }
  }
  if (g_state.default_material == NULL) {
    mat = game_instance->assets->materials_map["__debug_mat"];
    if (mat != NULL) {
      g_state.default_material = *mat;
    }
  }
  return g_state.default_material;
}

static void
ensure_sun()
{
  gdk_rt::create_sun();
}

void
ensure_og_object_ids(::data::og_instance* inst)
{
  // (object 0 is the one that has the instance)
  for (int i = 1; i < inst->objects().size(); ++i) {
    if (inst->objects()[i] != NULL) {
      ensure_scene_object_id(inst->objects()[i]);
    }
  }
}

void
finalize_scene_object(::data::game_object* obj)
{
  if (obj == NULL || g_state.scene == NULL) {
    return;
  }

  g_state.scene->connect_object_to_scene(obj);

  ::scene::visual::drawable_instance* drawable = obj->drawable_inst().ref();
  if (drawable != NULL && obj->is_alive()) {
    drawable->set_visibility_fast(true);
  }

  if (obj->og_instance().ref() != NULL) {
    obj->og_instance()->try_finish_load();
    obj->og_instance()->sync_instance_visuals(true);
    ensure_og_object_ids(obj->og_instance().ref());
    merge_og_instance_visibility_graph(obj->og_instance().ref());
  }

  ::scene::light_ctl* lctl = obj->light_ctl().ref();
  if (lctl != NULL) {
    lctl->ensure_scene_connected();
    lctl->refresh_runtime();
  }

  obj->update(0.0f, true);
  if (obj->object_type == ::data::game_object::OBJTYPE_ANIM_MOVING) {
    obj->set_is_updated();
  }
}

void
sync_object_drawable(int objectId)
{
  ::data::game_object* obj = object_for(objectId);
  if (obj == NULL) {
    return;
  }

  ::geom::transform* tr = obj->transform().ref();
  if (tr != NULL) {
    tr->m_is_updated = true;
    tr->refresh_world();
  }

  ::scene::visual::drawable_instance* drawable = obj->drawable_inst().ref();
  if (drawable != NULL) {
    drawable->update_basis();
  }

  if (obj->og_instance().ref() != NULL) {
    obj->og_instance()->try_finish_load();
    obj->og_instance()->sync_instance_transforms();
    ensure_og_object_ids(obj->og_instance().ref());
    merge_og_instance_visibility_graph(obj->og_instance().ref());
  }
}

void
create_sun()
{
  if (g_state.scene == NULL || g_state.sun_host != NULL) {
    return;
  }

  g_state.sun_host = new ::data::game_object(::data::NULL_GOID,
                                           ::data::game_object::OBJTYPE_STATIC,
                                           "__gdk_sun");
  g_state.sun_host->set(new ::geom::transform(), true, true);
  ::scene::light_ctl* sun =
    new ::scene::light_ctl(::scene::light::LIGHT_TYPE_SUN);
  sun->enabled = true;
  sun->cast_shadows = true;
  g_state.sun_host->set(sun, true, true);

  PROPERTIES_DO_SILENT({
    g_state.scene->add_game_object(g_state.sun_host);
    g_state.scene->root_object()->add_child_node(g_state.sun_host);
    g_state.scene->connect_light_ctl(g_state.sun_host);
    g_state.sun_host->set_alive(true);
    ::geom::transform* tr = g_state.sun_host->transform().ref();
    if (tr != NULL) {
      tr->rot.set(::math::rot_xyz(::math::vec3(-45.0f, 30.0f, 0.0f)));
    }
  });

  finalize_scene_object(g_state.sun_host);
}

// deletes a light's object; the light leaves the scene with it
static void
destroy_light_object(::data::game_object* obj)
{
  const int objectId = object_id_for(obj);
  if (objectId > 0) { // (objectForLight gave it an id)
    g_state.object_owned[objectId] = true;
    destroy_object_slot(objectId);
    return;
  }
  if (obj != NULL && g_state.scene != NULL) {
    g_state.scene->remove_game_object(obj);
  }
  mSAFE_DELETE(obj);
}

void
destroy_sun()
{
  ::data::game_object* obj = g_state.sun_host;
  g_state.sun_host = NULL;
  destroy_light_object(obj);
}

::scene::light_ctl*
sun_ctl_for()
{
  ::data::game_object* sun = g_state.sun_host;
  if (sun == NULL) {
    return NULL;
  }
  return sun->light_ctl().ref();
}

::data::game_object*
sun_for()
{
  return g_state.sun_host;
}

// The children of an object that goes stay in the scene, where they are.
static void
keep_children(::data::game_object* obj)
{
  ::data::game_object* root =
    g_state.scene != NULL ? g_state.scene->root_object() : NULL;
  if (root == NULL || obj == root) {
    return;
  }
  ::structs::list<::data::game_object*> children;
  for (int i = 0; i < obj->child_objects().size(); ++i) {
    ::data::game_object* child = obj->child_objects()[i];
    // (what an og has built goes with it)
    if (child != NULL && child->is_alive() && child->id.graph == obj->id.graph) {
      children.push_back(child);
    }
  }
  for (int i = 0; i < children.size(); ++i) {
    ::geom::transform* tr = children[i]->transform().ref();
    const ::math::basis world = tr->refresh_world();
    PROPERTIES_DO_SILENT({
      children[i]->change_parent(root);
      tr->set_local(world); // (the root stands at the origin)
    });
  }
}

// An og deletes its objects: the ids they had are free.
static void
forget_og_objects(::data::og_instance* inst)
{
  for (int i = 1; i < inst->objects().size(); ++i) {
    const int objectId = object_id_for(inst->objects()[i]);
    if (objectId <= 0) {
      continue;
    }
    g_state.objects.set(objectId, NULL);
    g_state.object_owned[objectId] = false;
    g_state.anim_states[objectId] = object_anim_state();
    g_state.playing.release(objectId);
    g_state.object_collision_flags[objectId] = false;
  }
  if (::geom::spline::path_follower::count() == 0) {
    return;
  }
  // the paths of other objects' followers
  for (int i = 0; i < g_state.objects.count(); ++i) {
    ::data::game_object* obj = g_state.objects[g_state.objects.at(i)];
    ::geom::spline::path_follower* follower =
      obj != NULL ? obj->path_follower().ref() : NULL;
    if (follower != NULL && follower->path_id.graph == inst) {
      follower->set_path_object(NULL);
    }
  }
}

void
ensure_runtime()
{
  if (g_state.runtime_ready) {
    return;
  }
  if (game_instance == NULL) {
    return;
  }

  g_state.scene = new ::scene::scene("__gdk_scene");
  if (!game_instance->scene_load(g_state.scene)) {
    mLOG(::platf::log_type::FATAL, "GDK: failed to load GDK scene.");
    return;
  }

  ::data::og_instance::before_objects_deleted = forget_og_objects;
  ensure_sun();

  ::scene::camera* cam = g_state.scene->active_camera;
  if (cam != NULL) {
    cam->set_pos(::math::vec3(0.0f, -8.0f, 4.0f));
    cam->set_look_at(::math::vec3(0.0f, 0.0f, 0.0f));
  }

  g_state.runtime_ready = true;
}


::math::mat4
object_world_transform(int objectId)
{
  ::data::game_object* obj = object_for(objectId);
  if (obj != NULL) {
    ::geom::transform* tr = obj->transform().ref();
    if (tr != NULL) {
      tr->refresh_world();
      return tr->world_mat4();
    }
  }
  return ::math::cMAT4_IDENTITY;
}


void
set_clip_playing(int objectId, bool playing)
{
  if (!valid_object_id(objectId)) {
    return;
  }
  g_state.anim_states[objectId].playing = playing;
  if (playing) {
    g_state.playing.take(objectId);
  } else {
    g_state.playing.release(objectId);
  }
}

void
update_animations(float dt)
{
  // (from the last: one that stops leaves the list, and the last takes its place)
  for (int i = g_state.playing.count() - 1; i >= 0; --i) {
    const int objectId = g_state.playing.at(i);
    object_anim_state& anim = g_state.anim_states[objectId];
    if (!anim.used || !anim.playing || g_state.objects[objectId] == NULL) {
      set_clip_playing(objectId, false);
      continue;
    }
    const char* name;
    int frames;
    float seconds;
    if (!mesh_clip(mesh_handle_for_object(objectId), anim.clip, name, frames, seconds) ||
        frames < 2 || seconds <= 0.0f) {
      set_clip_playing(objectId, false);
      continue;
    }
    // from the first frame to the last in the clip's own time; a loop goes
    // from the last straight back to the first
    const float last = (float)(frames - 1);
    anim.frame += dt * last / seconds;
    if (anim.frame >= last) {
      if (anim.looping) {
        anim.frame = fmodf(anim.frame, last);
      } else {
        anim.frame = last;
        set_clip_playing(objectId, false);
      }
    }
    pose_object(objectId);
  }
}

visibility_graph&
rooms()
{
  static visibility_graph none; // (no scene: nothing is kept in it)
  if (g_state.scene == NULL) {
    none.clear();
    return none;
  }
  return g_state.scene->visibility;
}

void
clear_rooms()
{
  if (g_state.scene != NULL) {
    g_state.scene->visibility.clear();
  }
}

void
update_visibility()
{
  if (g_state.scene == NULL || g_state.scene->active_camera == NULL) {
    return;
  }
  rooms().collect_active_areas(g_state.scene->active_camera->pos(),
                                          g_state.active_visibility_areas);
}

static void
clear_og_slots_for_object(int objectId);

void
destroy_object_slot(int objectId)
{
  if (!valid_object_id(objectId)) {
    return;
  }

  ::data::game_object* obj = g_state.objects[objectId];
  bool owned = g_state.object_owned[objectId];
  if (obj != NULL) {
    keep_children(obj);
  }
  if (obj != NULL && obj->light_ctl().ref() != NULL && !owned) {
    // a light deleted as an object: its light handle goes too
    for (int i = g_state.lights.count() - 1; i >= 0; --i) {
      const int lightId = g_state.lights.at(i);
      if (g_state.lights[lightId] == obj) {
        g_state.lights.set(lightId, NULL);
        owned = true;
      }
    }
  }
  if (obj != NULL) {
    ::data::og_instance* ogInst = obj->og_instance().ref();
    if (ogInst != NULL && ogInst->ctx == obj) {
      ogInst->clear_subgraph();
    }
  }
  if (obj != NULL && g_state.scene != NULL) {
    g_state.scene->remove_game_object(obj);
  }

  g_state.objects.set(objectId, NULL);
  g_state.object_owned[objectId] = false;
  g_state.anim_states[objectId] = object_anim_state();
  g_state.playing.release(objectId);
  clear_og_slots_for_object(objectId);

  if (owned && obj != NULL) {
    mSAFE_DELETE(obj);
  }
}

bool
transfer_object_slot(int fromId, int toId)
{
  if (!valid_object_id(fromId) || !valid_object_id(toId) || fromId == toId) {
    return false;
  }
  if (object_for(fromId) == NULL || object_for(toId) != NULL) {
    return false;
  }

  g_state.objects.set(toId, g_state.objects[fromId]);
  g_state.object_owned[toId] = g_state.object_owned[fromId];
  g_state.anim_states[toId] = g_state.anim_states[fromId];
  if (g_state.anim_states[toId].playing) {
    g_state.playing.take(toId);
  }
  g_state.object_collision_flags[toId] = g_state.object_collision_flags[fromId];

  g_state.objects.set(fromId, NULL);
  g_state.object_owned[fromId] = false;
  g_state.anim_states[fromId] = object_anim_state();
  g_state.playing.release(fromId);
  g_state.object_collision_flags[fromId] = false;
  return true;
}

::data::game_object*
spawn_light(::scene::light::light_type type)
{
  ensure_runtime();
  if (g_state.scene == NULL) {
    return NULL;
  }

  char objName[64];
  static int lightSerial = 0;
  ::platf::snprintf(objName, sizeof(objName), "__gdk_light_%d", ++lightSerial);

  ::data::game_object* obj =
    new ::data::game_object(::data::NULL_GOID,
                          ::data::game_object::OBJTYPE_STATIC,
                          objName);

  PROPERTIES_DO_SILENT({
    obj->set(new ::geom::transform(), true, true);
    ::scene::light_ctl* lctl = new ::scene::light_ctl(type);
    obj->set(lctl, true, true);
    obj->set_alive(true);
    g_state.scene->add_game_object(obj);
    g_state.scene->root_object()->add_child_node(obj);
    g_state.scene->connect_light_ctl(obj);
  });

  return obj;
}

void
destroy_light_slot(int lightId)
{
  if (lightId <= 0 || lightId >= MAX_GDK_LIGHTS) {
    return;
  }

  ::data::game_object* obj = g_state.lights[lightId];
  g_state.lights.set(lightId, NULL);
  destroy_light_object(obj);
}

::data::game_object*
spawn_mesh_object(int objectId,
                  ::scene::visual::mesh* mesh,
                  ::data::game_object::game_obj_type objType)
{
  ensure_runtime();
  if (!valid_object_id(objectId)) {
    warn_invalid_object_id(objectId, "gdk::object::createObject");
    return NULL;
  }
  if (g_state.scene == NULL || mesh == NULL) {
    return NULL;
  }
  if (object_for(objectId) != NULL) {
    mLOG(::platf::log_type::WARNING,
         "GDK: object %d already exists.",
         objectId);
    return NULL;
  }

  char objName[64];
  ::platf::snprintf(objName, sizeof(objName), "__gdk_obj_%d", objectId);

  ::data::game_object* obj =
    new ::data::game_object(::data::NULL_GOID, objType, objName);

  PROPERTIES_DO_SILENT({
    obj->set(new ::geom::transform(), true, false);
    obj->unset(::data::component_type::COMP_COLLIDER);
    ::scene::visual::mesh_instance* minst =
      new ::scene::visual::mesh_instance(*mesh);
    if (mesh->get_armature_ctl() != NULL) {
      minst->armature_ctl_instance =
        new ::scene::armature_ctl_instance(mesh->get_armature_ctl());
      obj->object_type = ::data::game_object::OBJTYPE_ANIM_MOVING;
    }
    obj->set(minst, true, false);
    obj->set_alive(true);
    g_state.scene->add_game_object(obj);
    g_state.scene->root_object()->add_child_node(obj);
  });

  g_state.objects.set(objectId, obj);
  g_state.object_owned[objectId] = true;

  object_anim_state anim = {};
  anim.used = true;
  g_state.anim_states[objectId] = anim;

  finalize_scene_object(obj);

  if (obj->object_type == ::data::game_object::OBJTYPE_ANIM_MOVING) {
    obj->set_is_updated();
    sync_object_drawable(objectId);
  }

  return obj;
}

void
shutdown_runtime()
{
  for (int reader = 1; reader < MAX_GDK_OG_READERS; ++reader) {
    close_og_reader(reader);
  }
  shutdown_physics();
  destroy_sun();

  if (g_state.scene != NULL && game_instance != NULL) {
    for (int i = g_state.objects.count() - 1; i >= 0; --i) {
      const int objectId = g_state.objects.at(i);
      ::data::game_object* obj = g_state.objects[objectId];
      g_state.scene->remove_game_object(obj);
      if (g_state.object_owned[objectId]) {
        mSAFE_DELETE(obj);
        g_state.objects.set(objectId, NULL);
        g_state.object_owned[objectId] = false;
        g_state.anim_states[objectId] = object_anim_state();
        g_state.playing.release(objectId);
      }
    }
    g_state.scene->clear_drawlists();
    game_instance->scene_unload();
  }

  while (g_state.meshes.count() > 0) {
    const int meshId = g_state.meshes.at(g_state.meshes.count() - 1);
    if (g_state.mesh_owned[meshId]) {
      if (g_state.mesh_armatures[meshId] != NULL) {
        g_state.meshes[meshId]->set_armature_ctl(NULL);
        mSAFE_DELETE(g_state.mesh_armatures[meshId]);
      }
      for (int ai = 0; ai < g_state.mesh_animations[meshId].size(); ++ai) {
        mSAFE_DELETE(g_state.mesh_animations[meshId][ai]);
      }
      g_state.mesh_animations[meshId].clear_size();
      ::scene::visual::mesh* mesh = g_state.meshes[meshId];
      mSAFE_DELETE(mesh);
    }
    g_state.meshes.set(meshId, NULL);
    forget_mesh_clips(meshId);
    g_state.mesh_owned[meshId] = false;
    g_state.mesh_armatures[meshId] = NULL;
    if (g_state.mesh_has_m3d_meta[meshId]) {
      g_state.mesh_m3d_meta[meshId].clear();
      g_state.mesh_has_m3d_meta[meshId] = false;
    }
  }

  while (g_state.textures.count() > 0) {
    const int textureId = g_state.textures.at(g_state.textures.count() - 1);
    {
      if (game_instance != NULL && game_instance->assets != NULL &&
          g_state.texture_keys[textureId] != NULL_STR) {
        game_instance->assets->release_runtime_texture(
          g_state.texture_keys[textureId]);
      } else if (g_state.texture_assets[textureId] != NULL) {
        mSAFE_DELETE(g_state.texture_assets[textureId]);
      } else if (g_state.texture_owned[textureId]) {
        ::gl::texture* tex = g_state.textures[textureId];
        mSAFE_DELETE(tex);
      }
    }
    g_state.textures.set(textureId, NULL);
    g_state.texture_owned[textureId] = false;
    g_state.texture_store_ids[textureId] = cNPOS;
    set_texture_key(textureId, NULL_STR);
    g_state.texture_assets[textureId] = NULL;
  }

  g_state.lights.reset();

  while (g_state.materials.count() > 0) {
    const int materialId = g_state.materials.at(g_state.materials.count() - 1);
    if (g_state.material_owned[materialId]) {
      ::scene::visual::material* mat = g_state.materials[materialId];
      if (game_instance != NULL && game_instance->assets != NULL &&
          mat->storeref != NULL) {
        game_instance->assets->remove_material(mat->name);
      }
      mSAFE_DELETE(mat);
    }
    g_state.materials.set(materialId, NULL);
    g_state.material_owned[materialId] = false;
  }

  while (g_state.objects.count() > 0) {
    const int objectId = g_state.objects.at(g_state.objects.count() - 1);
    g_state.objects.set(objectId, NULL);
    g_state.object_owned[objectId] = false;
    g_state.anim_states[objectId] = object_anim_state();
    g_state.playing.release(objectId);
  }

  g_state.scene = NULL;
  g_state.sun_host = NULL;
  g_state.default_material = NULL;
  g_state.runtime_ready = false;
  clear_rooms();
  g_state.active_visibility_areas.clear_size();
  g_state.collision_events.clear_size();
}

// the assets' textures' handles, by key (an entry is checked against the
// texture's key on lookup: a removal from the map moves all entries after it)
static ::structs::hashmap<::structs::string, int> s_texture_handles(MAX_GDK_TEXTURES);

void
set_texture_key(int textureId, const ::structs::string& key)
{
  g_state.texture_keys[textureId] = key;
  if (key == NULL_STR) {
    return;
  }
  if (s_texture_handles.size() >= 2 * MAX_GDK_TEXTURES) {
    s_texture_handles.clear();
    for (int i = 0; i < g_state.textures.count(); ++i) {
      const int t = g_state.textures.at(i);
      if (g_state.texture_keys[t] != NULL_STR) {
        s_texture_handles.set(g_state.texture_keys[t], t);
      }
    }
  }
  s_texture_handles.set(key, textureId);
}

int
texture_by_key(const char* key)
{
  const ::structs::string name(key);
  const int* handle = s_texture_handles.get(name);
  if (handle == NULL || g_state.textures[*handle] == NULL ||
      g_state.texture_keys[*handle] != name) {
    return 0;
  }
  return *handle;
}

void
clear_handle_maps()
{
  s_texture_handles.clear();
}

int
object_id_for(::data::game_object* obj)
{
  if (obj == NULL) {
    return 0;
  }
  return g_state.objects.handle_of(obj);
}

int
ensure_scene_object_id(::data::game_object* obj)
{
  if (obj == NULL) {
    return 0;
  }
  const int existing = object_id_for(obj);
  if (existing > 0) {
    return existing;
  }
  const int objectId = alloc_og_object_id();
  if (objectId <= 0) {
    return 0;
  }
  g_state.objects.set(objectId, obj);
  g_state.object_owned[objectId] = false;
  return objectId;
}

::data::game_object*
scene_root_object()
{
  ::scene::scene* scene = active_scene();
  if (scene == NULL) {
    scene = ::scene::scene::active_scene;
  }
  if (scene == NULL) {
    return NULL;
  }
  return scene->root_object();
}

::geom::collider*
collider_for(int objectId)
{
  ::data::game_object* obj = object_for(objectId);
  if (obj == NULL) {
    return NULL;
  }
  return obj->collider().ref();
}

::scene::scene*
active_scene()
{
  return g_state.scene;
}

void
clear_collision_events()
{
  // (only the objects of the events have their flag set)
  for (int i = 0; i < g_state.collision_events.size(); ++i) {
    const collision_event& ev = g_state.collision_events[i];
    if (ev.object > 0) {
      g_state.object_collision_flags[ev.object] = false;
    }
    if (ev.hit_object > 0) {
      g_state.object_collision_flags[ev.hit_object] = false;
    }
  }
  g_state.collision_events.clear_size();
}

void
push_collision_event(::data::game_object* obj, const ::geom::collision_result& collres)
{
  if (obj == NULL) {
    return;
  }

  collision_event ev;
  ev.object = object_id_for(obj);
  ev.hit_object = collres.oth_coll != NULL && collres.oth_coll->ctx != NULL
                    ? object_id_for(collres.oth_coll->ctx)
                    : 0;
  ev.position = collres.pos;
  ev.normal = collres.normal;
  ev.penetration = collres.penetration;
  g_state.collision_events.push_back(ev);

  if (ev.object > 0) {
    g_state.object_collision_flags[ev.object] = true;
  }
  if (ev.hit_object > 0) {
    g_state.object_collision_flags[ev.hit_object] = true;
  }
}

static void
disconnect_collider_from_trees(::geom::collider* coll)
{
  if (coll == NULL || g_state.scene == NULL) {
    return;
  }
  g_state.scene->static_collider_tree.remove(coll);
  g_state.scene->animated_collider_tree.remove(coll);
  g_state.scene->dynamic_collider_tree.remove(coll);
  g_state.scene->virtuals_collider_tree.remove(coll);

  ::structs::list<::geom::collider*>& q = g_state.scene->frame_collision_test_queue;
  for (int i = 0; i < q.size();) {
    if (q[i] == coll) {
      q.removeAt((_size)i);
    } else {
      ++i;
    }
  }
}

void
remove_object_collider(int objectId)
{
  ::data::game_object* obj = object_for(objectId);
  if (obj == NULL) {
    return;
  }

  ::geom::collider* coll = obj->collider().ref();
  disconnect_collider_from_trees(coll);

  PROPERTIES_DO_SILENT({ obj->unset(::data::component_type::COMP_COLLIDER, true); });
}

void
attach_object_collider(int objectId, ::geom::collider* collider)
{
  ::data::game_object* obj = object_for(objectId);
  if (obj == NULL || collider == NULL || g_state.scene == NULL) {
    return;
  }

  remove_object_collider(objectId);

  PROPERTIES_DO_SILENT({
    if (obj->transform().ref() == NULL) {
      obj->set(new ::geom::transform(), true, false);
    }
    obj->set(collider, true, false);
    g_state.scene->connect_collider(collider);
    collider->update_collider(true);
  });
}

void
set_object_collision_type(int objectId, ::data::game_object::game_obj_type type)
{
  ::data::game_object* obj = object_for(objectId);
  if (obj == NULL) {
    return;
  }

  ::geom::collider* coll = obj->collider().ref();
  obj->object_type = type;
  if (coll != NULL && g_state.scene != NULL) {
    disconnect_collider_from_trees(coll);
    g_state.scene->connect_collider(coll);
    coll->update_collider(true);
  }
}

bool
merge_tree_raycast(::geom::aabb_tree& tree,
                   const ::geom::ray& ray,
                   ::geom::collider* exclude,
                   ::geom::raycast_res& best,
                   bool& anyHit,
                   float maxDist)
{
  ::geom::raycast_res trial;
  trial.reset();
  // no further than the ray's end or the best hit in the other trees: the
  // tree skips everything beyond
  trial.distance = best.distance < maxDist ? best.distance : maxDist;
  if (!tree.raycast(ray, exclude, trial)) {
    return anyHit;
  }
  if (trial.coll != NULL && trial.distance < best.distance) {
    best = trial;
    anyHit = true;
  }
  return anyHit;
}

static int
append_unique_object_id(int objectId, int* objectIds, int& count, int maxObjects)
{
  if (objectId <= 0 || count >= maxObjects) {
    return count;
  }
  for (int i = 0; i < count; ++i) {
    if (objectIds[i] == objectId) {
      return count;
    }
  }
  objectIds[count++] = objectId;
  return count;
}

static void
collect_tree_sphere(::geom::aabb_tree& tree,
                    const ::geom::sphere& sphere,
                    int* objectIds,
                    int& count,
                    int maxObjects)
{
  ::geom::aabb_tree::node_ref_list nodes;
  ::geom::sphere sph = sphere;
  tree.intersects(&sph, &nodes);
  for (int ni = 0; ni < nodes.size(); ++ni) {
    const ::geom::aabb_tree_node* node = nodes[ni];
    if (node == NULL) {
      continue;
    }
    ::geom::collider* coll = node->data.collider;
    if (coll == NULL || coll->ctx == NULL) {
      continue;
    }
    append_unique_object_id(
      object_id_for(coll->ctx), objectIds, count, maxObjects);
  }
}

static void
collect_tree_aabb(::geom::aabb_tree& tree,
                  ::geom::aabb* query,
                  int* objectIds,
                  int& count,
                  int maxObjects)
{
  ::geom::aabb_tree::node_ref_list nodes;
  tree.intersects(query, &nodes);
  for (int ni = 0; ni < nodes.size(); ++ni) {
    const ::geom::aabb_tree_node* node = nodes[ni];
    if (node == NULL) {
      continue;
    }
    ::geom::collider* coll = node->data.collider;
    if (coll == NULL || coll->ctx == NULL) {
      continue;
    }
    append_unique_object_id(
      object_id_for(coll->ctx), objectIds, count, maxObjects);
  }
}

int
collect_objects_in_sphere(const ::math::vec3& center,
                          float radius,
                          uint32 treeMask,
                          int* objectIds,
                          int maxObjects)
{
  if (g_state.scene == NULL || objectIds == NULL || maxObjects <= 0) {
    return 0;
  }

  ::geom::sphere sphere(::math::basis(center), radius);
  int count = 0;

  if ((treeMask & 1u) != 0) {
    collect_tree_sphere(
      g_state.scene->static_collider_tree, sphere, objectIds, count, maxObjects);
  }
  if ((treeMask & 2u) != 0) {
    collect_tree_sphere(g_state.scene->animated_collider_tree,
                        sphere,
                        objectIds,
                        count,
                        maxObjects);
  }
  if ((treeMask & 4u) != 0) {
    collect_tree_sphere(
      g_state.scene->dynamic_collider_tree, sphere, objectIds, count, maxObjects);
  }

  return count;
}

int
collect_objects_in_aabb(const ::geom::aabb& box,
                        uint32 treeMask,
                        int* objectIds,
                        int maxObjects)
{
  if (g_state.scene == NULL || objectIds == NULL || maxObjects <= 0) {
    return 0;
  }

  ::geom::aabb query(box);
  int count = 0;

  if ((treeMask & 1u) != 0) {
    collect_tree_aabb(
      g_state.scene->static_collider_tree, &query, objectIds, count, maxObjects);
  }
  if ((treeMask & 2u) != 0) {
    collect_tree_aabb(g_state.scene->animated_collider_tree,
                      &query,
                      objectIds,
                      count,
                      maxObjects);
  }
  if ((treeMask & 4u) != 0) {
    collect_tree_aabb(
      g_state.scene->dynamic_collider_tree, &query, objectIds, count, maxObjects);
  }

  return count;
}

int
alloc_object_id()
{
  return g_state.objects.free_handle();
}

// Games number their own objects from 1 up, so what an og brings along gets the
// highest free ids.
int
alloc_og_object_id()
{
  return g_state.objects.free_handle_from_top();
}

int
alloc_og_handle()
{
  return g_state.og_pool.free_handle();
}

int
alloc_link_handle()
{
  return g_state.link_pool.free_handle();
}

int
object_id_for_og_handle(int handle)
{
  if (handle <= 0 || handle >= MAX_GDK_OG_HANDLES ||
      !g_state.og_slots[handle].used) {
    return 0;
  }
  return g_state.og_slots[handle].object_id;
}

::data::object_link*
link_for_handle(int handle)
{
  if (handle <= 0 || handle >= MAX_GDK_LINK_HANDLES ||
      !g_state.link_slots[handle].used) {
    return NULL;
  }
  return g_state.link_slots[handle].link;
}

int
ensure_link_handle(::data::object_link* link)
{
  if (link == NULL) {
    return 0;
  }
  for (int i = 0; i < g_state.link_pool.count(); ++i) {
    const int handle = g_state.link_pool.at(i);
    if (g_state.link_slots[handle].link == link) {
      return handle;
    }
  }
  const int handle = alloc_link_handle();
  if (handle <= 0) {
    return 0;
  }
  g_state.link_slots[handle].used = true;
  g_state.link_pool.take(handle);
  g_state.link_slots[handle].link = link;
  return handle;
}

void
clear_og_slot(int handle)
{
  if (handle <= 0 || handle >= MAX_GDK_OG_HANDLES) {
    return;
  }
  g_state.og_slots[handle].used = false;
  g_state.og_pool.release(handle);
  g_state.og_slots[handle].object_id = 0;
}

void
clear_link_slot(int handle)
{
  if (handle <= 0 || handle >= MAX_GDK_LINK_HANDLES) {
    return;
  }
  g_state.link_slots[handle].used = false;
  g_state.link_pool.release(handle);
  g_state.link_slots[handle].link = NULL;
}

static void
clear_og_slots_for_object(int objectId)
{
  for (int i = g_state.og_pool.count() - 1; i >= 0; --i) {
    const int handle = g_state.og_pool.at(i);
    if (g_state.og_slots[handle].object_id == objectId) {
      clear_og_slot(handle);
    }
  }
}

void
close_og_reader(int reader)
{
  if (reader > 0 && reader < MAX_GDK_OG_READERS) {
    mSAFE_DELETE(g_state.og_readers[reader]);
  }
}

::data::game_object*
spawn_og_object(int objectId, ::data::og_reader* reader)
{
  ensure_runtime();
  if (!valid_object_id(objectId) || g_state.scene == NULL ||
      reader == NULL || reader->failed()) {
    return NULL;
  }
  if (object_for(objectId) != NULL) {
    return NULL;
  }

  char objName[64];
  ::platf::snprintf(objName, sizeof(objName), "__gdk_og_%d", objectId);

  ::data::game_object* obj =
    new ::data::game_object(::data::NULL_GOID,
                          ::data::game_object::OBJTYPE_STATIC,
                          objName);

  PROPERTIES_DO_SILENT({
    obj->set(new ::geom::transform(), true, true);
    obj->set_alive(true);
    g_state.scene->add_game_object(obj);
    g_state.scene->root_object()->add_child_node(obj);
    g_state.scene->connect_object_to_scene(obj);
    reader->create_instance(obj);
    finalize_scene_object(obj);
  });

  g_state.objects.set(objectId, obj);
  g_state.object_owned[objectId] = true;
  g_state.anim_states[objectId] = object_anim_state();
  g_state.playing.release(objectId);
  g_state.anim_states[objectId].used = true;
  return obj;
}

bool
instance_og_on_object(int objectId, ::data::og_definition* definition)
{
  ensure_runtime();
  if (!valid_object_id(objectId) || definition == NULL) {
    return false;
  }

  ::data::game_object* obj = object_for(objectId);
  if (obj == NULL || obj->og_instance().ref() != NULL) {
    return false;
  }

  PROPERTIES_DO_SILENT({
    if (g_state.scene != NULL) {
      g_state.scene->connect_object_to_scene(obj);
    }
    definition->create_instance(obj);
    if (obj->og_instance().ref() != NULL) {
      finalize_scene_object(obj);
    }
  });
  return obj->og_instance().ref() != NULL;
}

} // namespace gdk_rt
