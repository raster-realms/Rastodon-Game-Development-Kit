# M3D loading notes

- `.m3d` files are loaded via `gdk::mesh::loadMesh` / `gdk::mesh::loadMeshM3d`.
- Geometry, bone hierarchy, skin weights (top 3 bones), and animation clips are converted to engine mesh + `armature_ctl`.
- Materials from M3D are not auto-applied; use the metadata APIs below to build engine materials yourself.
- All the file's animation clips are loaded; [Animation](animation.md) plays them.

### M3D metadata

After loading an M3D mesh, query imported data (its animation clips are on the [Animation](animation.md) page):

| Function | Description |
|----------|-------------|
| `int gdk::m3d::textureCount(int mesh)`, `int gdk::m3d::materialCount(int mesh)` | How many there are; `0` if not an M3D mesh. |
| `int gdk::m3d::getTexture(int mesh, int index, Texture& texture)` | Embedded texture: `name`, `width`, `height`, `channels`, `pixels` (`NULL` if it could not be read). |
| `int gdk::m3d::getMaterial(int mesh, int index, Material& material)` | `name`, `propertyCount`. |
| `int gdk::m3d::getMaterialProperty(int mesh, int material, int index, Property& property)` | One property of a material, see below. |

The `get` functions return `0` where there is no such index. The names and pixels they give last until the mesh is deleted or read again.

`gdk::m3d::Property` fields:

| Field | Description |
|-------|-------------|
| `key` | Property name (`Kd`, `map_Kd`, `Pr`, …) |
| `kind` | `PROPERTY_COLOR`, `PROPERTY_FLOAT`, `PROPERTY_INT`, `PROPERTY_TEXTURE` |
| `color` | RGBA, for `PROPERTY_COLOR` |
| `number` | The value (`Ns`, `d`, `Pr`, `il`, …), for `PROPERTY_FLOAT` and `PROPERTY_INT` |
| `texture` | Index for `getTexture` and `createTextureFromM3d`, for `PROPERTY_TEXTURE`; `-1` if it is not in the file |

The engine's shader `m3d` shows these materials: `Kd`, `d`, `Ke`, `Km`, `Pr`, `Pm` as they are, and the maps `texture0` (for `map_Kd`), `map_D`, `map_Ke`, `map_N`, `map_Km`, `map_Pr`, `map_Pm`. What a material does not set gets a default. `Ks`, `Ns`, `Ni`, `Tf` and the other maps are not shown.

Example — the materials of an M3D mesh:

```cpp
const int mesh = gdk::mesh::loadMeshM3d("model.m3d");
gdk::m3d::Material src;
for (int mi = 0; gdk::m3d::getMaterial(mesh, mi, src); ++mi) {
  const int mat = gdk::material::createMaterial(src.name);
  gdk::material::setMaterialShader(mat, gdk::shader::loadShader("m3d"));
  gdk::texture::setMaterialTexture(mat, "texture0", gdk::texture::findTexture("__white_tex"), 0);
  int unit = 1;
  gdk::m3d::Property prop;
  for (int pi = 0; gdk::m3d::getMaterialProperty(mesh, mi, pi, prop); ++pi) {
    if (prop.kind == gdk::m3d::PROPERTY_COLOR) {
      gdk::material::setMaterialVec4(mat, prop.key, prop.color);
    } else if (prop.kind == gdk::m3d::PROPERTY_FLOAT) {
      gdk::material::setMaterialFloat(mat, prop.key, prop.number);
    } else if (prop.kind == gdk::m3d::PROPERTY_TEXTURE && prop.texture >= 0) {
      const int tex = gdk::texture::createTextureFromM3d(mesh, prop.texture);
      if (strcmp(prop.key, "map_Kd") == 0) {
        gdk::texture::setMaterialTexture(mat, "texture0", tex, 0);
      } else {
        gdk::texture::setMaterialTexture(mat, prop.key, tex, unit++);
      }
    }
  }
  gdk::material::setMeshMaterialAt(mesh, mi, mat);
}
```
