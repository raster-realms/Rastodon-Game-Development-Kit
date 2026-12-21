#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/game/game.h>
#include <engine/data/m3d/m3d_loader.h>
#include <engine/geom/transform.h>
#include <engine/math/quat.h>
#include <stdio.h>
#include <string.h>
#include <engine/scene/visual/core/drawable_instance.h>
#include <engine/scene/visual/meshes/box.h>
#include <engine/scene/visual/meshes/billboard.h>
#include <engine/scene/visual/meshes/text_label.h>
#include <engine/scene/visual/meshes/uvsphere.h>

static gdk::m3d::ImportOptions s_m3d_import_options = { 0 };

static ::geom::transform*
object_transform(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return NULL;
  }
  return obj->transform().ref();
}

// Angles are in radians everywhere in the gdk, turned about y, then x, then z.
static ::math::quat
rot_from_angles(const ::math::vec3& angles)
{
  return ::math::rot_xyz(angles);
}

static void
turn_object(int object, const ::math::vec3& angles)
{
  ::geom::transform* tr = object_transform(object);
  if (tr == NULL) {
    return;
  }
  tr->rot.set(rot_from_angles(::math::quat2_xyz(*tr->rot) + angles));
  gdk_rt::sync_object_drawable(object);
}

static bool
path_has_extension(const char* filename, const char* ext)
{
  if (filename == NULL || ext == NULL) {
    return false;
  }
  const char* dot = strrchr(filename, '.');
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

static int
register_mesh(::scene::visual::mesh* mesh, bool owned)
{
  if (mesh == NULL) {
    return 0;
  }

  const int meshHandle = gdk_rt::alloc_mesh_handle();
  if (meshHandle == 0) {
    if (owned) {
      mSAFE_DELETE(mesh);
    }
    return 0;
  }

  gdk_rt::runtime_state& rs = gdk_rt::state();
  rs.meshes[meshHandle] = mesh;
  rs.mesh_owned[meshHandle] = owned;
  rs.mesh_armatures[meshHandle] = NULL;
  rs.mesh_animations[meshHandle].clear_size();
  rs.mesh_has_m3d_meta[meshHandle] = false;
  return meshHandle;
}

static int
register_m3d_mesh(::data::m3d_loader::load_result& loaded)
{
  if (!loaded.ok || loaded.mesh == NULL) {
    ::data::m3d_loader::free_result(loaded);
    return 0;
  }

  const int meshHandle = gdk_rt::alloc_mesh_handle();
  if (meshHandle == 0) {
    ::data::m3d_loader::free_result(loaded);
    return 0;
  }

  gdk_rt::runtime_state& rs = gdk_rt::state();
  rs.meshes[meshHandle] = loaded.mesh;
  rs.mesh_owned[meshHandle] = true;
  rs.mesh_armatures[meshHandle] = loaded.armature;
  rs.mesh_animations[meshHandle] = loaded.animations;
  rs.mesh_m3d_meta[meshHandle] = loaded.metadata;
  rs.mesh_has_m3d_meta[meshHandle] = true;
  loaded.metadata.owned_texture_pixels.clear_size();
  loaded.metadata.actions.clear_size();
  loaded.metadata.materials.clear_size();
  loaded.metadata.textures.clear_size();
  loaded.mesh = NULL;
  loaded.armature = NULL;
  loaded.animations.clear_size();
  loaded.ok = false;
  return meshHandle;
}

int
gdk::mesh::createMeshCube(float size)
{
  ::scene::visual::material* mat = gdk_rt::default_material();
  if (mat == NULL) {
    return 0;
  }

  char meshName[64];
  static int meshSerial = 0;
  ::platf::snprintf(meshName, sizeof(meshName), "__gdk_mesh_cube_%d", ++meshSerial);

  ::scene::visual::mesh* mesh =
    new ::scene::visual::box_mesh(meshName, ::math::vec3(size, size, size), mat);
  return register_mesh(mesh, true);
}

int
gdk::mesh::createMeshSphere(float size)
{
  ::scene::visual::material* mat = gdk_rt::default_material();
  if (mat == NULL) {
    return 0;
  }

  char meshName[64];
  static int meshSerial = 0;
  ::platf::snprintf(meshName, sizeof(meshName), "__gdk_mesh_sphere_%d", ++meshSerial);

  ::scene::visual::mesh* mesh = new ::scene::visual::uv_sphere_mesh(
    meshName, mat, 24, 24, size * 0.5f);
  return register_mesh(mesh, true);
}

int
gdk::mesh::createMeshBox(float width, float height, float depth)
{
  ::scene::visual::material* mat = gdk_rt::default_material();
  if (mat == NULL) {
    return 0;
  }

  char meshName[64];
  static int meshSerial = 0;
  ::platf::snprintf(meshName, sizeof(meshName), "__gdk_mesh_box_%d", ++meshSerial);

  ::scene::visual::mesh* mesh = new ::scene::visual::box_mesh(
    meshName, ::math::vec3(width, depth, height), mat);
  return register_mesh(mesh, true);
}

// withCollider: also build the triangle objects picking and the mesh
// collider use (each is a full collider, so this is most of the cost)
static int
create_mesh_triangles(const ::math::vec3* positions,
                      const ::math::vec3* normals,
                      const ::math::vec2* uvs,
                      int vertexCount,
                      const unsigned int* indices,
                      int indexCount,
                      bool withCollider)
{
  if (positions == NULL || indices == NULL || vertexCount <= 0 || indexCount < 3) {
    return 0;
  }
  ::scene::visual::material* mat = gdk_rt::default_material();
  if (mat == NULL) {
    return 0;
  }

  char meshName[64];
  static int meshSerial = 0;
  ::platf::snprintf(meshName, sizeof(meshName), "__gdk_mesh_tris_%d", ++meshSerial);
  ::scene::visual::mesh* mesh = new ::scene::visual::mesh(meshName);
  ::scene::visual::mesh_data& md = mesh->meshdata;
  md.default_mat_refs.push_back(mat->get_reference());
  md.mat_indices.push_back(structs::list<uint32>());
  md.uvs.push_back(structs::list<::math::vec2>());
  ::structs::list<uint32>& outIndices = md.mat_indices[0];
  ::structs::list<::math::vec2>& outUvs = md.uvs[0];
  md.positions.reserve(vertexCount);
  md.normals.reserve(vertexCount);
  md.tangents.reserve(vertexCount);
  outUvs.reserve(vertexCount);
  outIndices.reserve(indexCount);
  for (int i = 0; i < vertexCount; ++i) {
    const ::math::vec3 n = normals != NULL ? normals[i] : ::math::vec3(0.0f, 0.0f, 1.0f);
    md.positions.push_back(positions[i]);
    md.normals.push_back(n);
    // tangent: +X projected onto the surface
    ::math::vec3 t = ::math::vec3(1.0f, 0.0f, 0.0f) - n * n.x;
    md.tangents.push_back(t.length2() > 1e-8f ? t.normal() : ::math::vec3(0.0f, 1.0f, 0.0f));
    outUvs.push_back(uvs != NULL ? uvs[i] : ::math::vec2(0.0f, 0.0f));
  }
  for (int i = 0; i + 2 < indexCount; i += 3) {
    const uint32 ia = indices[i];
    const uint32 ib = indices[i + 1];
    const uint32 ic = indices[i + 2];
    if (ia >= (uint32)vertexCount || ib >= (uint32)vertexCount || ic >= (uint32)vertexCount) {
      continue;
    }
    outIndices.push_back(ia);
    outIndices.push_back(ib);
    outIndices.push_back(ic);
  }
  if (withCollider) {
    mesh->use_mesh_collider();
  }
  return register_mesh(mesh, true);
}

int
gdk::mesh::createMeshTriangles(const gdk::Vec3* positions,
                               const gdk::Vec3* normals,
                               const gdk::Vec2* uvs,
                               int vertexCount,
                               const unsigned int* indices,
                               int indexCount)
{
  return create_mesh_triangles(gdk_rt::eng(positions), gdk_rt::eng(normals), gdk_rt::eng(uvs), vertexCount, indices,
                               indexCount, true);
}

int
gdk::mesh::createMeshTrianglesRenderOnly(const gdk::Vec3* positions,
                                         const gdk::Vec3* normals,
                                         const gdk::Vec2* uvs,
                                         int vertexCount,
                                         const unsigned int* indices,
                                         int indexCount)
{
  return create_mesh_triangles(gdk_rt::eng(positions), gdk_rt::eng(normals), gdk_rt::eng(uvs), vertexCount, indices,
                               indexCount, false);
}

int
gdk::mesh::updateMeshVertices(int meshId, const gdk::Vec3* positions, const gdk::Vec3* normals, int vertexCount)
{
  ::scene::visual::mesh* mesh = gdk_rt::mesh_for(meshId);
  if (mesh == NULL || positions == NULL || normals == NULL || (int)mesh->meshdata.positions.size() != vertexCount) {
    return 0;
  }
  ::scene::visual::mesh_data& md = mesh->meshdata;
  for (int i = 0; i < vertexCount; ++i) {
    const ::math::vec3& n = normals[i];
    md.positions[i] = positions[i];
    md.normals[i] = n;
    const ::math::vec3 t = ::math::vec3(1.0f, 0.0f, 0.0f) - n * n.x;
    md.tangents[i] = t.length2() > 1e-8f ? t.normal() : ::math::vec3(0.0f, 1.0f, 0.0f);
  }
  mesh->vertices_changed();
  return 1;
}

void
gdk::mesh::forgetMeshArrays(int meshId)
{
  ::scene::visual::mesh* mesh = gdk_rt::mesh_for(meshId);
  if (mesh != NULL && mesh->bake_get_collider() == NULL && mesh->get_armature_ctl() == NULL) {
    mesh->forget_data();
  }
}

int
gdk::mesh::loadMesh(const char* filename)
{
  if (filename == NULL) {
    return 0;
  }

  gdk_rt::ensure_runtime();
  if (game_instance == NULL || game_instance->assets == NULL) {
    return 0;
  }

  if (path_has_extension(filename, ".m3d")) {
    return gdk::mesh::loadMeshM3d(filename);
  }

  const ::data::resource_ref meshRes =
    ::data::memstore::get_resource_ref(::structs::string(filename));
  ::scene::visual::mesh* mesh = meshRes.as_mesh();
  if (mesh == NULL) {
    mLOG(::platf::log_type::WARNING,
         "GDK: gdk::mesh::loadMesh could not find mesh \"%s\".",
         filename);
    return 0;
  }

  return register_mesh(mesh, false);
}

void
gdk::mesh::setM3dImportOptions(const gdk::m3d::ImportOptions* options)
{
  if (options == NULL) {
    s_m3d_import_options.yUp = 0;
    return;
  }
  s_m3d_import_options = *options;
}

void
gdk::mesh::getM3dImportOptions(gdk::m3d::ImportOptions* out)
{
  if (out == NULL) {
    return;
  }
  *out = s_m3d_import_options;
}

int
gdk::mesh::loadMeshM3d(const char* filename)
{
  if (filename == NULL) {
    return 0;
  }

  gdk_rt::ensure_runtime();
  ::data::m3d_loader::load_options options;
  options.fix_up_axis = s_m3d_import_options.yUp != 0;
  ::data::m3d_loader::load_result loaded =
    ::data::m3d_loader::load_file(filename, 0, options);
  if (!loaded.ok) {
    return 0;
  }
  return register_m3d_mesh(loaded);
}

void
gdk::mesh::deleteMesh(int mesh)
{
  ::scene::visual::mesh* m = gdk_rt::mesh_for(mesh);
  if (m == NULL) {
    return;
  }
  if (gdk_rt::mesh_in_use(m)) {
    mLOG(::platf::log_type::WARNING,
         "GDK: mesh %d is still used by an object.",
         mesh);
    return;
  }

  gdk_rt::runtime_state& rs = gdk_rt::state();
  if (rs.mesh_owned[mesh]) {
    if (rs.scene != NULL) {
      rs.scene->clear_drawlists_for_drawable(m);
    }
    if (rs.mesh_armatures[mesh] != NULL) {
      rs.meshes[mesh]->set_armature_ctl(NULL);
      mSAFE_DELETE(rs.mesh_armatures[mesh]);
    }
    for (int ai = 0; ai < rs.mesh_animations[mesh].size(); ++ai) {
      mSAFE_DELETE(rs.mesh_animations[mesh][ai]);
    }
    rs.mesh_animations[mesh].clear_size();
    if (rs.mesh_has_m3d_meta[mesh]) {
      rs.mesh_m3d_meta[mesh].clear();
      rs.mesh_has_m3d_meta[mesh] = false;
    }
    mSAFE_DELETE(rs.meshes[mesh]);
  }
  rs.meshes[mesh] = NULL;
  rs.mesh_owned[mesh] = false;
  rs.mesh_armatures[mesh] = NULL;
}

int
gdk::mesh::meshExist(int mesh)
{
  return gdk_rt::mesh_for(mesh) != NULL ? 1 : 0;
}

int
gdk::mesh::meshCount(void)
{
  gdk_rt::ensure_runtime();
  int count = 0;
  const gdk_rt::runtime_state& rs = gdk_rt::state();
  for (int i = 1; i < gdk_rt::MAX_GDK_MESHES; ++i) {
    if (rs.meshes[i] != NULL) {
      ++count;
    }
  }
  return count;
}

int
gdk::mesh::meshAt(int index)
{
  if (index < 0) {
    return 0;
  }
  gdk_rt::ensure_runtime();
  const gdk_rt::runtime_state& rs = gdk_rt::state();
  int n = 0;
  for (int i = 1; i < gdk_rt::MAX_GDK_MESHES; ++i) {
    if (rs.meshes[i] == NULL) {
      continue;
    }
    if (n == index) {
      return i;
    }
    ++n;
  }
  return 0;
}

const char*
gdk::mesh::meshName(int mesh)
{
  ::scene::visual::mesh* m = gdk_rt::mesh_for(mesh);
  if (m == NULL || m->name.cstr() == NULL) {
    return "";
  }
  return m->name.cstr();
}

int
gdk::mesh::meshTriangleCounts(int mesh, int* vertexCount, int* indexCount)
{
  _size vertices = 0, indices = 0;
  ::scene::visual::mesh* m = gdk_rt::mesh_for(mesh);
  if (m != NULL) {
    const ::scene::visual::mesh_data& d = m->meshdata;
    vertices = d.positions.size();
    for (_size mi = 0; mi < d.mat_indices.size(); ++mi) {
      indices += d.mat_indices[mi].size();
    }
  }
  if (vertexCount != NULL) {
    *vertexCount = (int)vertices;
  }
  if (indexCount != NULL) {
    *indexCount = vertices > 0 ? (int)indices : 0;
  }
  return vertices > 0 ? 1 : 0;
}

int
gdk::mesh::meshTriangles(int mesh, gdk::Vec3* positions, gdk::Vec3* normals, gdk::Vec2* uvs, unsigned int* indices)
{
  ::scene::visual::mesh* m = gdk_rt::mesh_for(mesh);
  if (m == NULL || m->meshdata.positions.size() == 0) {
    return 0;
  }
  const ::scene::visual::mesh_data& d = m->meshdata;
  const _size n = d.positions.size();
  for (_size vi = 0; vi < n; ++vi) {
    if (positions != NULL) {
      positions[vi] = d.positions[vi];
    }
    if (normals != NULL) {
      normals[vi] = vi < d.normals.size() ? d.normals[vi] : ::math::vec3(0.0f, 0.0f, 1.0f);
    }
    if (uvs != NULL) {
      uvs[vi] = d.uvs.size() > 0 && vi < d.uvs[0].size() ? d.uvs[0][vi] : ::math::vec2(0.0f, 0.0f);
    }
  }
  if (indices != NULL) {
    _size at = 0;
    for (_size mi = 0; mi < d.mat_indices.size(); ++mi) {
      for (_size k = 0; k < d.mat_indices[mi].size(); ++k) {
        indices[at++] = (unsigned int)d.mat_indices[mi][k];
      }
    }
  }
  return 1;
}

int
gdk::mesh::meshBounds(int mesh, gdk::Vec3& boundsMin, gdk::Vec3& boundsMax)
{
  ::scene::visual::mesh* m = gdk_rt::mesh_for(mesh);
  ::math::vec3 lo, hi;
  if (m == NULL || !m->local_box(lo, hi)) {
    return 0;
  }
  boundsMin = lo;
  boundsMax = hi;
  return 1;
}

void
gdk::object::createObject(int object, int mesh)
{
  ::scene::visual::mesh* m = gdk_rt::mesh_for(mesh);
  if (m == NULL) {
    return;
  }
  gdk_rt::spawn_mesh_object(object, m, ::data::game_object::OBJTYPE_STATIC);
}

int
gdk::object::objectIsDynamic(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return 0;
  }
  return obj->object_type == ::data::game_object::OBJTYPE_ANIM_MOVING ? 1 : 0;
}

void
gdk::object::setObjectDynamic(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return;
  }
  obj->object_type = ::data::game_object::OBJTYPE_ANIM_MOVING;
  obj->set_is_updated();
  gdk_rt::sync_object_drawable(object);
}

void
gdk::object::setObjectStatic(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return;
  }
  obj->object_type = ::data::game_object::OBJTYPE_ANIM_STATIC;
  gdk_rt::sync_object_drawable(object);
}

void
gdk::object::makeObjectCube(int object, float size)
{
  const int mesh = gdk::mesh::createMeshCube(size);
  if (mesh != 0) {
    gdk::object::createObject(object, mesh);
  }
}

void
gdk::object::makeObjectSphere(int object, float size)
{
  const int mesh = gdk::mesh::createMeshSphere(size);
  if (mesh != 0) {
    gdk::object::createObject(object, mesh);
  }
}

void
gdk::object::makeObjectBox(int object, float width, float height, float depth)
{
  const int mesh = gdk::mesh::createMeshBox(width, height, depth);
  if (mesh != 0) {
    gdk::object::createObject(object, mesh);
  }
}

void
gdk::object::loadObject(const char* filename, int object)
{
  const int mesh = gdk::mesh::loadMesh(filename);
  if (mesh != 0) {
    gdk::object::createObject(object, mesh);
  }
}

void
gdk::object::deleteObject(int object)
{
  if (gdk_rt::object_for(object) == NULL) {
    return;
  }
  gdk_rt::destroy_object_slot(object);
}

int
gdk::object::objectExist(int object)
{
  return gdk_rt::object_for(object) != NULL ? 1 : 0;
}

void
gdk::object::hideObject(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj != NULL) {
    ::scene::visual::billboard* bb =
      mDYN_CAST(::scene::visual::billboard*, obj->drawable_inst().ref());
    if (bb != NULL) {
      bb->enabled = false;
      bb->sync_to_pool();
      return;
    }
    ::scene::visual::text_label* label =
      mDYN_CAST(::scene::visual::text_label*, obj->drawable_inst().ref());
    if (label != NULL) {
      label->enabled = false;
      label->sync_to_pool();
      return;
    }
  }
  ::scene::visual::mesh_instance* minst = gdk_rt::mesh_instance_for(object);
  if (minst != NULL) {
    minst->set_hidden(true);
  }
}

void
gdk::object::setObjectCastShadows(int object, int castShadows)
{
  ::scene::visual::mesh_instance* minst = gdk_rt::mesh_instance_for(object);
  if (minst != NULL) {
    minst->no_shadow_cast = castShadows == 0;
  }
}

void
gdk::object::cullObject(int object, int culled)
{
  ::scene::visual::mesh_instance* minst = gdk_rt::mesh_instance_for(object);
  if (minst == NULL) {
    if (culled != 0) {
      gdk::object::hideObject(object);
    } else {
      gdk::object::showObject(object);
    }
    return;
  }
  // the shadow passes show it for themselves while it is culled
  if (culled != 0) {
    minst->hide();
  } else {
    minst->show();
  }
}

void
gdk::object::showObject(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj != NULL) {
    ::scene::visual::billboard* bb =
      mDYN_CAST(::scene::visual::billboard*, obj->drawable_inst().ref());
    if (bb != NULL) {
      bb->enabled = true;
      bb->sync_to_pool();
      return;
    }
    ::scene::visual::text_label* label =
      mDYN_CAST(::scene::visual::text_label*, obj->drawable_inst().ref());
    if (label != NULL) {
      label->enabled = true;
      label->sync_to_pool();
      return;
    }
  }
  ::scene::visual::mesh_instance* minst = gdk_rt::mesh_instance_for(object);
  if (minst != NULL) {
    minst->set_hidden(false);
  }
}

void
gdk::object::forceObjectDraw(int object)
{
  ::data::game_object* obj = gdk_rt::object_for(object);
  if (obj == NULL) {
    return;
  }
  ::scene::visual::drawable_instance* d = obj->drawable_inst().ref();
  if (d != NULL) {
    d->set_visibility_fast(true);
    d->update_basis();
  }
}

void
gdk::object::syncObjectDrawable(int object)
{
  gdk_rt::sync_object_drawable(object);
}

void
gdk::object::positionObject(int object, const gdk::Vec3& pos)
{
  ::geom::transform* tr = object_transform(object);
  if (tr == NULL) {
    return;
  }
  tr->pos.set(pos);
  gdk_rt::sync_object_drawable(object);
}

gdk::Vec3
gdk::object::objectPosition(int object)
{
  ::geom::transform* tr = object_transform(object);
  return tr != NULL ? tr->refresh_world().pos() : ::math::vec3(0.0f);
}

void
gdk::object::rotateObject(int object, const gdk::Vec3& euler)
{
  ::geom::transform* tr = object_transform(object);
  if (tr == NULL) {
    return;
  }
  tr->rot.set(rot_from_angles(euler));
  gdk_rt::sync_object_drawable(object);
}

gdk::Vec3
gdk::object::objectAngles(int object)
{
  ::geom::transform* tr = object_transform(object);
  return tr != NULL ? ::math::quat2_xyz(*tr->rot) : ::math::vec3(0.0f);
}

void
gdk::object::scaleObject(int object, const gdk::Vec3& scale)
{
  ::geom::transform* tr = object_transform(object);
  if (tr == NULL) {
    return;
  }
  tr->scale.set(::math::mat3(scale));
  gdk_rt::sync_object_drawable(object);
}

gdk::Vec3
gdk::object::objectScale(int object)
{
  ::geom::transform* tr = object_transform(object);
  return tr != NULL ? tr->scale->getScale() : ::math::vec3(1.0f);
}

void
gdk::object::moveObject(int object, float dist)
{
  ::geom::transform* tr = object_transform(object);
  if (tr == NULL) {
    return;
  }
  tr->pos.set(*tr->pos + tr->world().dir() * dist);
  gdk_rt::sync_object_drawable(object);
}

void
gdk::object::xRotateObject(int object, float angle)
{
  turn_object(object, ::math::vec3(angle, 0.0f, 0.0f));
}

void
gdk::object::yRotateObject(int object, float angle)
{
  turn_object(object, ::math::vec3(0.0f, angle, 0.0f));
}

void
gdk::object::zRotateObject(int object, float angle)
{
  turn_object(object, ::math::vec3(0.0f, 0.0f, angle));
}

void
gdk::object::setObjectQuaternion(int object, const gdk::Quat& q)
{
  ::geom::transform* tr = object_transform(object);
  if (tr == NULL) {
    return;
  }
  tr->rot.set(q);
  gdk_rt::sync_object_drawable(object);
}

gdk::Quat
gdk::object::objectQuaternion(int object)
{
  ::geom::transform* tr = object_transform(object);
  return tr != NULL ? *tr->rot : ::math::quat(0.0f, 0.0f, 0.0f, 1.0f);
}
