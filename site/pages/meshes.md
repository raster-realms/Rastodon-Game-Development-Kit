# Meshes

Meshes are referenced by handle and can be shared by multiple objects.

| Function | Description |
|----------|-------------|
| `int gdk::mesh::createMeshCube(float size)` | Create a cube mesh. Returns mesh handle. |
| `int gdk::mesh::createMeshSphere(float size)` | Create a UV sphere mesh. |
| `int gdk::mesh::createMeshBox(float w, float h, float d)` | Create an axis-aligned box mesh (`w`×`h`×`d`). |
| `int gdk::fx::spawnBillboardRect(x, y, z, width, height, mode, texture)` | Spawn a width x height pooled billboard (mode 0 camera-facing, 1 upright). |
| `int gdk::texture::updateTexturePixels(int texture, int width, int height, const uint8_t* pixels)` | New pixels for a texture from `createTextureFromPixels` (same size and channels); materials keep it. Returns 0 if the size differs. Prefer it to delete + create: deleting a texture renumbers the texture store, so bind textures to materials again after a delete. |
| `int gdk::texture::updateTextureArea(int texture, int x, int y, int width, int height, const uint8_t* pixels)` | The same for a part of it, `width` x `height` pixels from `x`, `y`. Returns 0 if it doesn't fit. |
| `int gdk::mesh::createMeshTriangles(const gdk::Vec3* positions, const gdk::Vec3* normals, const gdk::Vec2* uvs, int vertexCount, const unsigned int* indices, int indexCount)` | Makes a mesh from your own triangles. `positions`, `normals` and `uvs` have `vertexCount` entries each; `indices` has three per triangle, `indexCount` in all, counter-clockwise when seen from the front. `normals` and `uvs` may be `NULL`. It uses the default material until you give it one. |
| `int gdk::mesh::createMeshTrianglesRenderOnly(const gdk::Vec3* positions, const gdk::Vec3* normals, const gdk::Vec2* uvs, int vertexCount, const unsigned int* indices, int indexCount)` | Like `createMeshTriangles`, but the mesh is only drawn: the mouse can't pick it, and it can't give a collider. It costs less memory. |
| `void gdk::mesh::forgetMeshArrays(int mesh)` | Lets go of a render only mesh's arrays once it is on the graphics card; the box around it stays known. It cannot be changed, or given to another object after its last one, then. |
| `int gdk::mesh::loadMesh(const char* filename)` | Load a mesh from a `.m3d` file. |
| `int gdk::mesh::loadMeshM3d(const char* filename)` | Loads a Model 3D (`.m3d`) file, with its skeleton and all its animation clips; see [Animation](animation.md). |
| `void gdk::mesh::deleteMesh(int mesh)` | Delete an owned mesh (primitives, M3D). Fails if still used by an object. |
| `int gdk::mesh::meshExist(int mesh)` | Returns `1` if the mesh handle is valid. |
| `void gdk::material::setMeshMaterial(int mesh, int material)` | One material for the whole mesh. |
| `int gdk::material::meshMaterialCount(int mesh)` | How many parts of the mesh can have their own material. |
| `void gdk::material::setMeshMaterialAt(int mesh, int index, int material)` | The material of one part. For an M3D mesh `index` is the index in `gdk::m3d::getMaterial`; faces without a material are a last part. |
