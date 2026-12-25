#include "./material_editor.h"
#include "./editor_icons.h"
#include "./material_preview.h"
#include "./file_browser.h"
#include "./asset_editor.h"

#include <engine/data/json/jsmnpp.h>
#include <engine/data/m3d/m3d_loader.h>
#include <engine/data/memstore/memstore.h>
#include <engine/game/game.h>
#include <engine/macros.h>
#include <engine/platf.h>
#include <engine/scene/visual/core/material.h>
#include <platforms/gles/common/shaders/shader.h>
#include <platforms/gles/common/texture.h>
#include <gdk/gdk.h>
#include <gdk/gdk_engine.h>

#include <imgui.h>
#include <stdio.h>
#include <string.h>

namespace editorCore {
namespace {

struct SlotDef
{
  const char* key;
  bool isMap;
  int propKind;
  float def[4];
};

static const SlotDef kGenericSlots[] = {
  {"texture0", true, 0, {0.0f, 0.0f, 0.0f, 0.0f}},
  {"color", false, MATERIAL_PROP_COLOR, {1.0f, 1.0f, 1.0f, 1.0f}},
  {"offset0", false, MATERIAL_PROP_VEC3, {0.0f, 0.0f, 0.0f, 0.0f}},
  {"scale0", false, MATERIAL_PROP_VEC3, {1.0f, 1.0f, 1.0f, 0.0f}},
};

static const SlotDef kM3dSlots[] = {
  {"map_Kd", true, 0, {0.0f, 0.0f, 0.0f, 0.0f}},
  {"map_Ka", true, 0, {0.0f, 0.0f, 0.0f, 0.0f}},
  {"map_Ks", true, 0, {0.0f, 0.0f, 0.0f, 0.0f}},
  {"map_Ke", true, 0, {0.0f, 0.0f, 0.0f, 0.0f}},
  {"map_Ns", true, 0, {0.0f, 0.0f, 0.0f, 0.0f}},
  {"map_D", true, 0, {0.0f, 0.0f, 0.0f, 0.0f}},
  {"map_N", true, 0, {0.0f, 0.0f, 0.0f, 0.0f}},
  {"map_Km", true, 0, {0.0f, 0.0f, 0.0f, 0.0f}},
  {"map_Pr", true, 0, {0.0f, 0.0f, 0.0f, 0.0f}},
  {"map_Pm", true, 0, {0.0f, 0.0f, 0.0f, 0.0f}},
  {"Kd", false, MATERIAL_PROP_COLOR, {1.0f, 1.0f, 1.0f, 1.0f}},
  {"Ka", false, MATERIAL_PROP_COLOR, {0.2f, 0.2f, 0.2f, 1.0f}},
  {"Ks", false, MATERIAL_PROP_COLOR, {0.0f, 0.0f, 0.0f, 1.0f}},
  {"Ke", false, MATERIAL_PROP_COLOR, {0.0f, 0.0f, 0.0f, 1.0f}},
  {"Ns", false, MATERIAL_PROP_FLOAT, {32.0f, 0.0f, 0.0f, 0.0f}},
  {"Km", false, MATERIAL_PROP_FLOAT, {1.0f, 0.0f, 0.0f, 0.0f}},
  {"d", false, MATERIAL_PROP_FLOAT, {1.0f, 0.0f, 0.0f, 0.0f}},
  {"Ni", false, MATERIAL_PROP_FLOAT, {1.0f, 0.0f, 0.0f, 0.0f}},
  {"Pr", false, MATERIAL_PROP_FLOAT, {0.5f, 0.0f, 0.0f, 0.0f}},
  {"Pm", false, MATERIAL_PROP_FLOAT, {0.0f, 0.0f, 0.0f, 0.0f}},
  {"offset0", false, MATERIAL_PROP_VEC3, {0.0f, 0.0f, 0.0f, 0.0f}},
  {"scale0", false, MATERIAL_PROP_VEC3, {1.0f, 1.0f, 1.0f, 0.0f}},
};

static FileBrowser sBrowser;
static bool sBrowserInited = false;
static int sBrowserMode = 0;
static int sBrowserMapSlot = -1;
static int sWhiteTex = 0;
static int sWhiteRefs = 0;
static int sMapPreviewTex = 0;
static char sMapPreviewPath[512];

static void
copyBounded(char* dst, int dstSize, const char* src)
{
  if (dst == NULL || dstSize <= 0) {
    return;
  }
  dst[0] = '\0';
  if (src == NULL) {
    return;
  }
  strncpy(dst, src, (size_t)dstSize - 1);
  dst[dstSize - 1] = '\0';
}

static const char*
fileLabel(const char* path)
{
  if (path == NULL || path[0] == '\0') {
    return "(none)";
  }
  const char* name = path;
  for (const char* p = path; *p != '\0'; ++p) {
    if (*p == '\\' || *p == '/') {
      name = p + 1;
    }
  }
  return name[0] != '\0' ? name : path;
}

static void
clearMapPreviewCache()
{
  if (sMapPreviewTex > 0) {
    gdk::texture::deleteTexture(sMapPreviewTex);
    sMapPreviewTex = 0;
  }
  sMapPreviewPath[0] = '\0';
}

static void
parentDir(const char* path, char* out, int outSize)
{
  copyBounded(out, outSize, path);
  char* last = NULL;
  for (char* p = out; *p != '\0'; ++p) {
    if (*p == '\\' || *p == '/') {
      last = p;
    }
  }
  if (last != NULL) {
    *last = '\0';
  }
}

static void
joinPath(char* out, int outSize, const char* dir, const char* file)
{
  if (file != NULL) {
    while (file[0] == '.' && (file[1] == '/' || file[1] == '\\')) {
      file += 2;
    }
  }
  if (file != NULL && (file[0] == '/' || file[0] == '\\' ||
                       (file[0] != '\0' && file[1] == ':'))) {
    copyBounded(out, outSize, file);
    return;
  }
  if (dir == NULL || dir[0] == '\0') {
    copyBounded(out, outSize, file);
    return;
  }
  copyBounded(out, outSize, dir);
  const int n = (int)strlen(out);
  if (n <= 0) {
    copyBounded(out, outSize, file);
    return;
  }
  if (out[n - 1] != '/' && out[n - 1] != '\\' && n + 1 < outSize) {
    out[n] = platf::path_separator();
    out[n + 1] = '\0';
  }
  strncat(out, file != NULL ? file : "", (size_t)outSize - strlen(out) - 1);
}

static bool
pathEq(const char* a, const char* b)
{
  if (a == NULL || b == NULL) {
    return a == b;
  }
  return (platf::paths_ignore_case() ? platf::stricmp(a, b) : strcmp(a, b)) == 0;
}

static void
resolveMapFilePath(const char* origin,
                   const char* browseDir,
                   const char* file,
                   char* out,
                   int outSize)
{
  if (file == NULL || file[0] == '\0') {
    out[0] = '\0';
    return;
  }
  if (file[0] == '/' || file[0] == '\\' || (file[0] != '\0' && file[1] == ':')) {
    copyBounded(out, outSize, file);
    return;
  }
  if (origin != NULL && origin[0] != '\0') {
    char dir[512];
    parentDir(origin, dir, (int)sizeof(dir));
    joinPath(out, outSize, dir, file);
    if (platf::fileExists(out)) {
      return;
    }
  }
  if (browseDir != NULL && browseDir[0] != '\0') {
    joinPath(out, outSize, browseDir, file);
    if (platf::fileExists(out)) {
      return;
    }
  }
  copyBounded(out, outSize, file);
}

static void
setStatus(MaterialEditor& ed, const char* message)
{
  copyBounded(ed.status, (int)sizeof(ed.status), message);
}

static const SlotDef*
modelSlots(int model, int& count)
{
  if (model == MATERIAL_MODEL_M3D) {
    count = (int)(sizeof(kM3dSlots) / sizeof(kM3dSlots[0]));
    return kM3dSlots;
  }
  count = (int)(sizeof(kGenericSlots) / sizeof(kGenericSlots[0]));
  return kGenericSlots;
}

static int
findMap(const MaterialDesc& mat, const char* key)
{
  if (key == NULL) {
    return -1;
  }
  for (int i = 0; i < mat.mapCount; ++i) {
    if (strcmp(mat.maps[i].key, key) == 0) {
      return i;
    }
  }
  return -1;
}

static int
findProp(const MaterialDesc& mat, const char* key)
{
  if (key == NULL) {
    return -1;
  }
  for (int i = 0; i < mat.propCount; ++i) {
    if (strcmp(mat.props[i].key, key) == 0) {
      return i;
    }
  }
  return -1;
}

static void
releaseMapTexture(MaterialTexMap& map)
{
  if (map.owned && map.texture > 0 && gdk::texture::textureExist(map.texture)) {
    gdk::texture::deleteTexture(map.texture);
  }
  map.texture = 0;
  map.owned = false;
}

static void
releaseDescTextures(MaterialDesc& mat)
{
  for (int i = 0; i < mat.mapCount; ++i) {
    releaseMapTexture(mat.maps[i]);
  }
}

static void
clearDesc(MaterialDesc& mat)
{
  releaseDescTextures(mat);
  memset(&mat, 0, sizeof(mat));
  copyBounded(mat.name, (int)sizeof(mat.name), "material");
  copyBounded(mat.shader, (int)sizeof(mat.shader), "environment2");
  mat.model = MATERIAL_MODEL_GENERIC;
  mat.priority = 0.0f;
}

static void
addMapSlot(MaterialDesc& mat, const SlotDef& def, bool fromModel)
{
  if (mat.mapCount >= MATERIAL_EDITOR_MAX_MAPS) {
    return;
  }
  if (findMap(mat, def.key) >= 0) {
    return;
  }
  MaterialTexMap& map = mat.maps[mat.mapCount++];
  memset(&map, 0, sizeof(map));
  copyBounded(map.key, (int)sizeof(map.key), def.key);
  map.fromModel = fromModel;
}

static void
addPropSlot(MaterialDesc& mat, const SlotDef& def, bool fromModel)
{
  if (mat.propCount >= MATERIAL_EDITOR_MAX_PROPS) {
    return;
  }
  if (findProp(mat, def.key) >= 0) {
    return;
  }
  MaterialProperty& prop = mat.props[mat.propCount++];
  memset(&prop, 0, sizeof(prop));
  copyBounded(prop.key, (int)sizeof(prop.key), def.key);
  prop.kind = def.propKind;
  prop.v[0] = def.def[0];
  prop.v[1] = def.def[1];
  prop.v[2] = def.def[2];
  prop.v[3] = def.def[3];
  prop.fromModel = fromModel;
  prop.filled = false;
}

static void
applyModelSlots(MaterialDesc& mat, int model, bool keepValues)
{
  MaterialTexMap oldMaps[MATERIAL_EDITOR_MAX_MAPS];
  MaterialProperty oldProps[MATERIAL_EDITOR_MAX_PROPS];
  const int oldMapCount = keepValues ? mat.mapCount : 0;
  const int oldPropCount = keepValues ? mat.propCount : 0;
  if (keepValues) {
    memcpy(oldMaps, mat.maps, sizeof(oldMaps));
    memcpy(oldProps, mat.props, sizeof(oldProps));
    mat.mapCount = 0;
    mat.propCount = 0;
  } else {
    releaseDescTextures(mat);
    mat.mapCount = 0;
    mat.propCount = 0;
  }

  mat.model = model;
  int slotCount = 0;
  const SlotDef* slots = modelSlots(model, slotCount);
  for (int i = 0; i < slotCount; ++i) {
    if (slots[i].isMap) {
      addMapSlot(mat, slots[i], true);
    } else {
      addPropSlot(mat, slots[i], true);
    }
  }

  if (!keepValues) {
    return;
  }

  for (int i = 0; i < oldMapCount; ++i) {
    const int idx = findMap(mat, oldMaps[i].key);
    if (idx >= 0) {
      const bool fromModel = mat.maps[idx].fromModel;
      mat.maps[idx] = oldMaps[i];
      mat.maps[idx].fromModel = fromModel;
      continue;
    }
    if (!oldMaps[i].fromModel && mat.mapCount < MATERIAL_EDITOR_MAX_MAPS) {
      mat.maps[mat.mapCount++] = oldMaps[i];
      mat.maps[mat.mapCount - 1].fromModel = false;
    } else {
      releaseMapTexture(oldMaps[i]);
    }
  }

  for (int i = 0; i < oldPropCount; ++i) {
    const int idx = findProp(mat, oldProps[i].key);
    if (idx >= 0) {
      const bool fromModel = mat.props[idx].fromModel;
      mat.props[idx] = oldProps[i];
      mat.props[idx].fromModel = fromModel;
      continue;
    }
    if (!oldProps[i].fromModel && mat.propCount < MATERIAL_EDITOR_MAX_PROPS) {
      mat.props[mat.propCount++] = oldProps[i];
      mat.props[mat.propCount - 1].fromModel = false;
    }
  }
}

static void
initDesc(MaterialDesc& mat, int model)
{
  clearDesc(mat);
  applyModelSlots(mat, model, false);
}

static MaterialDesc*
ensureCurrent(MaterialEditor& ed)
{
  if (ed.materialCount <= 0) {
    initDesc(ed.materials[0], MATERIAL_MODEL_GENERIC);
    ed.materialCount = 1;
    ed.selected = 0;
  }
  if (ed.selected < 0 || ed.selected >= ed.materialCount) {
    ed.selected = 0;
  }
  return &ed.materials[ed.selected];
}

static void
releaseOwnedMaterial(MaterialEditor& ed)
{
  if (ed.gdkMaterialOwned && ed.gdkMaterial > 0 &&
      gdk::material::materialExist(ed.gdkMaterial)) {
    gdk::material::deleteMaterial(ed.gdkMaterial);
  }
  ed.gdkMaterial = 0;
  ed.gdkMaterialOwned = false;
}

static void
releaseAllTextures(MaterialEditor& ed)
{
  for (int i = 0; i < ed.materialCount; ++i) {
    releaseDescTextures(ed.materials[i]);
  }
}

static int
whiteTexture()
{
  if (sWhiteTex <= 0 || !gdk::texture::textureExist(sWhiteTex)) {
    static const uint8_t px[4] = {255, 255, 255, 255};
    sWhiteTex =
      gdk::texture::createTextureFromPixels("__mat_ed_white", 1, 1, 4, px);
  }
  return sWhiteTex;
}

static int
inferModel(data::json::object& matobj)
{
  if (matobj["model"].type() == data::json::value::TYPE_STRING) {
    const structs::string& id = matobj["model"].unwrap<structs::string>();
    const int model = materialEditorModelFromId(id.cstr());
    if (model >= 0) {
      return model;
    }
  }

  bool m3dHint = false;
  if (matobj["textures"].type() == data::json::value::TYPE_OBJECT) {
    const data::json::object& texs =
      matobj["textures"].unwrap<data::json::object>();
    for (int i = 0; i < (int)texs.map().size(); ++i) {
      auto kv = texs.map().keyval(i);
      if (strncmp(kv.first.cstr(), "map_", 4) == 0) {
        m3dHint = true;
        break;
      }
    }
  }
  if (!m3dHint && matobj["properties"].type() == data::json::value::TYPE_OBJECT) {
    const data::json::object& props =
      matobj["properties"].unwrap<data::json::object>();
    for (int i = 0; i < (int)props.map().size(); ++i) {
      auto kv = props.map().keyval(i);
      const char* key = kv.first.cstr();
      if (strcmp(key, "Kd") == 0 || strcmp(key, "Ks") == 0 ||
          strcmp(key, "Ka") == 0 || strcmp(key, "Ns") == 0) {
        m3dHint = true;
        break;
      }
    }
  }
  return m3dHint ? MATERIAL_MODEL_M3D : MATERIAL_MODEL_GENERIC;
}

static int
propKindFromKey(const char* key, int fallback)
{
  if (key == NULL) {
    return fallback;
  }
  if (strcmp(key, "Kd") == 0 || strcmp(key, "Ka") == 0 ||
      strcmp(key, "Ks") == 0 || strcmp(key, "Ke") == 0 ||
      strcmp(key, "color") == 0) {
    return MATERIAL_PROP_COLOR;
  }
  return fallback;
}

static void
setMapPath(MaterialTexMap& map, const char* path, int texture, bool owned)
{
  releaseMapTexture(map);
  copyBounded(map.path, (int)sizeof(map.path), path);
  map.texture = texture;
  map.owned = owned && texture > 0;
}

static bool
loadMapFile(MaterialTexMap& map, const char* loadPath, const char* storePath = NULL)
{
  if (loadPath == NULL || loadPath[0] == '\0') {
    return false;
  }
  const int tex = gdk::texture::loadTexture(loadPath);
  if (tex <= 0) {
    return false;
  }
  setMapPath(map,
             storePath != NULL && storePath[0] != '\0' ? storePath : loadPath,
             tex,
             true);
  return true;
}

static void
assignLoadedTexture(MaterialTexMap& map, int texture)
{
  if (texture <= 0 || !gdk::texture::textureExist(texture)) {
    return;
  }
  setMapPath(map, gdk::texture::textureName(texture), texture, false);
}

static void
readJsonMaterial(MaterialDesc& mat, data::json::object& matobj)
{
  const int model = inferModel(matobj);
  initDesc(mat, model);

  if (matobj["name"].type() == data::json::value::TYPE_STRING) {
    copyBounded(mat.name,
                (int)sizeof(mat.name),
                matobj["name"].unwrap<structs::string>().cstr());
  }
  if (matobj["shader"].type() == data::json::value::TYPE_STRING) {
    copyBounded(mat.shader,
                (int)sizeof(mat.shader),
                matobj["shader"].unwrap<structs::string>().cstr());
  }
  if (matobj["translucent"].type() == data::json::value::TYPE_NUMBER) {
    mat.translucent = matobj["translucent"].unwrap<double>() > 0.0;
  }
  if (matobj["priority"].type() == data::json::value::TYPE_NUMBER) {
    mat.priority = (float)matobj["priority"].unwrap<double>();
  }

  if (matobj["textures"].type() == data::json::value::TYPE_OBJECT) {
    data::json::object& texs = matobj["textures"].unwrap<data::json::object>();
    for (int i = 0; i < (int)texs.map().size(); ++i) {
      auto kv = texs.map().keyval(i);
      if (kv.second.type() != data::json::value::TYPE_STRING) {
        continue;
      }
      const char* key = kv.first.cstr();
      const char* path = kv.second.unwrap<structs::string>().cstr();
      int idx = findMap(mat, key);
      if (idx < 0 && mat.mapCount < MATERIAL_EDITOR_MAX_MAPS) {
        MaterialTexMap& extra = mat.maps[mat.mapCount++];
        memset(&extra, 0, sizeof(extra));
        copyBounded(extra.key, (int)sizeof(extra.key), key);
        extra.fromModel = false;
        idx = mat.mapCount - 1;
      }
      if (idx < 0) {
        continue;
      }
      copyBounded(mat.maps[idx].path, (int)sizeof(mat.maps[idx].path), path);
    }
  }

  if (matobj["properties"].type() != data::json::value::TYPE_OBJECT) {
    return;
  }
  data::json::object& props = matobj["properties"].unwrap<data::json::object>();
  for (int i = 0; i < (int)props.map().size(); ++i) {
    auto kv = props.map().keyval(i);
    const char* key = kv.first.cstr();
    int kind = MATERIAL_PROP_FLOAT;
    float v[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    if (kv.second.type() == data::json::value::TYPE_NUMBER) {
      kind = MATERIAL_PROP_FLOAT;
      v[0] = (float)kv.second.unwrap<double>();
    } else if (kv.second.type() == data::json::value::TYPE_ARRAY) {
      data::json::array& arr = kv.second.unwrap<data::json::array>();
      if (arr.size() >= 4) {
        kind = MATERIAL_PROP_VEC4;
        v[0] = (float)arr[0].unwrap<double>();
        v[1] = (float)arr[1].unwrap<double>();
        v[2] = (float)arr[2].unwrap<double>();
        v[3] = (float)arr[3].unwrap<double>();
      } else if (arr.size() == 3) {
        kind = MATERIAL_PROP_VEC3;
        v[0] = (float)arr[0].unwrap<double>();
        v[1] = (float)arr[1].unwrap<double>();
        v[2] = (float)arr[2].unwrap<double>();
      } else if (arr.size() >= 1) {
        kind = MATERIAL_PROP_FLOAT;
        v[0] = (float)arr[0].unwrap<double>();
      }
    } else {
      continue;
    }
    kind = propKindFromKey(key, kind);

    int idx = findProp(mat, key);
    if (idx < 0 && mat.propCount < MATERIAL_EDITOR_MAX_PROPS) {
      MaterialProperty& extra = mat.props[mat.propCount++];
      memset(&extra, 0, sizeof(extra));
      copyBounded(extra.key, (int)sizeof(extra.key), key);
      extra.fromModel = false;
      idx = mat.propCount - 1;
    }
    if (idx < 0) {
      continue;
    }
    mat.props[idx].kind = kind;
    mat.props[idx].v[0] = v[0];
    mat.props[idx].v[1] = v[1];
    mat.props[idx].v[2] = v[2];
    mat.props[idx].v[3] = v[3];
    mat.props[idx].filled = true;
  }
}

static void
writeVecArray(data::json::array& arr, const float* v, int n)
{
  arr.clear();
  for (int i = 0; i < n; ++i) {
    arr.push(data::json::number((double)v[i]));
  }
}

static bool
mapPathIsFileReference(const char* path)
{
  if (path == NULL || path[0] == '\0') {
    return false;
  }
  if (strncmp(path, "embedded:", 9) == 0) {
    return false;
  }
  if (strchr(path, '/') != NULL || strchr(path, '\\') != NULL) {
    return true;
  }
  const char* dot = strrchr(path, '.');
  return dot != NULL && dot[1] != '\0';
}

static const char*
jsonTexKeyForMap(const char* key)
{
  if (key == NULL || key[0] == '\0') {
    return "texture0";
  }
  if (strcmp(key, "map_Kd") == 0 || strcmp(key, "map_kd") == 0 ||
      strcmp(key, "albedo") == 0) {
    return "texture0";
  }
  return key;
}

static const char*
canonicalAlbedoMapKey(const char* key)
{
  if (key == NULL || key[0] == '\0' ||
      strcmp(key, "map_Kd") == 0 || strcmp(key, "map_kd") == 0 ||
      strcmp(key, "albedo") == 0) {
    return "texture0";
  }
  return key;
}

static void
writeJsonMaterial(const MaterialEditor& med,
                  const MaterialDesc& mat,
                  data::json::object& matobj)
{
  matobj["name"] = mat.name;
  matobj["model"] = materialEditorModelId(mat.model);
  matobj["shader"] = mat.shader;
  matobj["translucent"] = mat.translucent ? 1 : 0;
  matobj["priority"] = data::json::number((double)mat.priority);

  data::json::object textures;
  bool hasTex = false;
  for (int i = 0; i < mat.mapCount; ++i) {
    if (mat.maps[i].path[0] == '\0') {
      continue;
    }
    if (mapPathIsFileReference(mat.maps[i].path)) {
      char stored[512];
      assetEditorPathToStored(med.jsonPath,
                              med.browseDir,
                              mat.origin,
                              mat.maps[i].path,
                              stored,
                              (int)sizeof(stored));
      textures[structs::string(jsonTexKeyForMap(mat.maps[i].key))] = stored;
    } else {
      textures[structs::string(jsonTexKeyForMap(mat.maps[i].key))] =
        mat.maps[i].path;
    }
    hasTex = true;
  }
  if (hasTex) {
    matobj["textures"] = textures;
  }

  data::json::object props;
  bool hasProp = false;
  for (int i = 0; i < mat.propCount; ++i) {
    const MaterialProperty& prop = mat.props[i];
    if (prop.fromModel && !prop.filled) {
      continue;
    }
    if (prop.kind == MATERIAL_PROP_FLOAT) {
      props[structs::string(prop.key)] = data::json::number((double)prop.v[0]);
    } else if (prop.kind == MATERIAL_PROP_VEC3) {
      data::json::array arr;
      writeVecArray(arr, prop.v, 3);
      props[structs::string(prop.key)] = arr;
    } else {
      data::json::array arr;
      writeVecArray(arr, prop.v, 4);
      props[structs::string(prop.key)] = arr;
    }
    hasProp = true;
  }
  if (hasProp) {
    matobj["properties"] = props;
  }
}

static bool
writeJsonFile(const char* path, const data::json::object& root)
{
  if (path == NULL || path[0] == '\0') {
    return false;
  }
  platf::ensure_directory_for_file(path);
  platf::file_ifc* file = platf::openFile(path, "w");
  if (file == NULL) {
    return false;
  }
  structs::string jsonStr =
    data::json::serialize(root, data::json::serialization_args(' ', '\n'));
  jsonStr += '\n';
  const _size n = file->write(
    (void*)jsonStr.cstr(), 1, jsonStr.getLength());
  platf::discardFile(file);
  return n == jsonStr.getLength();
}

static int
mapHandle(const MaterialDesc& mat, const char* key)
{
  const int idx = findMap(mat, key);
  if (idx < 0) {
    return 0;
  }
  return mat.maps[idx].texture;
}

static const MaterialProperty*
propPtr(const MaterialDesc& mat, const char* key)
{
  const int idx = findProp(mat, key);
  if (idx < 0) {
    return NULL;
  }
  return &mat.props[idx];
}

static void
openBrowser(MaterialEditor& ed, int mode, const char* ext, const char* title)
{
  if (!sBrowserInited) {
    fileBrowserInit(sBrowser, ed.browseDir, ext, title);
    sBrowserInited = true;
  }
  sBrowser.open = true;
  sBrowser.saveMode = mode == 2;
  copyBounded(sBrowser.extensions, (int)sizeof(sBrowser.extensions), ext);
  copyBounded(sBrowser.title, (int)sizeof(sBrowser.title), title);
  if (ed.browseDir[0] != '\0') {
    copyBounded(sBrowser.directory, (int)sizeof(sBrowser.directory), ed.browseDir);
  }
  sBrowser.listedDir[0] = '\0';
  sBrowser.filter[0] = '\0';
  sBrowser.filename[0] = '\0';
  sBrowserMode = mode;
}

static bool
shaderIsHidden(const char* name)
{
  if (name == NULL || name[0] == '\0') {
    return true;
  }
  if (name[0] == '_' && name[1] == '_') {
    return true;
  }
  if (game_instance == NULL || game_instance->assets == NULL) {
    return false;
  }
  ::data::stored_resource<gl::shader>** slot =
    game_instance->assets->shaders[::structs::string(name)];
  if (slot == NULL || *slot == NULL || (*slot)->get() == NULL) {
    return false;
  }
  return (*slot)->get()->internal;
}

static bool
drawShaderCombo(MaterialEditor& ed, MaterialDesc& mat)
{
  bool changed = false;
  const char* preview = mat.shader[0] != '\0' ? mat.shader : "(none)";
  if (ImGui::BeginCombo("Shader", preview)) {
    if (game_instance != NULL && game_instance->assets != NULL) {
      auto& shaders = game_instance->assets->shaders;
      for (int i = 0; i < (int)shaders.size(); ++i) {
        const structs::string& key = shaders.keys()[i];
        const char* name = key.cstr();
        if (name == NULL || name[0] == '\0' || shaderIsHidden(name)) {
          continue;
        }
        const bool selected = strcmp(mat.shader, name) == 0;
        if (ImGui::Selectable(name, selected)) {
          copyBounded(mat.shader, (int)sizeof(mat.shader), name);
          changed = true;
        }
        if (selected) {
          ImGui::SetItemDefaultFocus();
        }
      }
    }
    for (int i = 0; i < ed.extraShaderCount; ++i) {
      const char* name = ed.extraShaderNames != NULL ? ed.extraShaderNames[i] : NULL;
      if (name == NULL || name[0] == '\0' || shaderIsHidden(name)) {
        continue;
      }
      const bool selected = strcmp(mat.shader, name) == 0;
      if (ImGui::Selectable(name, selected)) {
        copyBounded(mat.shader, (int)sizeof(mat.shader), name);
        changed = true;
      }
    }
    ImGui::EndCombo();
  }
  return changed;
}

static bool
mapShown(const MaterialTexMap& map, bool showUnused)
{
  if (showUnused) {
    return true;
  }
  return map.path[0] != '\0' || map.texture > 0;
}

static bool
propShown(const MaterialProperty& prop, bool showUnused)
{
  if (showUnused) {
    return true;
  }
  if (!prop.fromModel) {
    return true;
  }
  return prop.filled;
}

static void
drawTextureThumb(::gl::texture* tex, float size)
{
  if (tex == NULL || tex->id() == 0 || tex->texture_type() != GL_TEXTURE_2D) {
    ImGui::Dummy(ImVec2(size, size));
    return;
  }
  ImGui::Image((ImTextureID)(intptr_t)tex->id(),
               ImVec2(size, size),
               ImVec2(0.0f, 1.0f),
               ImVec2(1.0f, 0.0f));
}

static ::gl::texture*
previewTexture2D(const char* path, const char* storeName)
{
  if (storeName != NULL && storeName[0] != '\0') {
    const int named = gdk::texture::findTexture(storeName);
    ::gl::texture* byName = gdk_rt::texture_for(named);
    if (byName != NULL && byName->id() != 0 &&
        byName->texture_type() == GL_TEXTURE_2D) {
      return byName;
    }
  }
  if (path != NULL && path[0] != '\0' && platf::fileExists(path)) {
    if (sMapPreviewTex > 0 && pathEq(sMapPreviewPath, path)) {
      ::gl::texture* cached = gdk_rt::texture_for(sMapPreviewTex);
      if (cached != NULL && cached->id() != 0 &&
          cached->texture_type() == GL_TEXTURE_2D) {
        return cached;
      }
    }
    clearMapPreviewCache();
    sMapPreviewTex = gdk::texture::loadTexture(path);
    copyBounded(sMapPreviewPath, (int)sizeof(sMapPreviewPath), path);
    ::gl::texture* loaded = gdk_rt::texture_for(sMapPreviewTex);
    if (loaded != NULL && loaded->id() != 0 &&
        loaded->texture_type() == GL_TEXTURE_2D) {
      return loaded;
    }
  }
  if (storeName != NULL && storeName[0] != '\0') {
    const int named = gdk::texture::findTexture(storeName);
    ::gl::texture* tex = gdk_rt::texture_for(named);
    if (tex != NULL && tex->id() != 0 && tex->texture_type() == GL_TEXTURE_2D) {
      return tex;
    }
  }
  return NULL;
}

static ::gl::texture*
mapPreviewTexture(const MaterialEditor& ed,
                  const MaterialDesc& mat,
                  const MaterialTexMap& map)
{
  if (map.texture > 0 && gdk::texture::textureExist(map.texture)) {
    ::gl::texture* tex = gdk_rt::texture_for(map.texture);
    if (tex != NULL && tex->id() != 0 && tex->texture_type() == GL_TEXTURE_2D) {
      return tex;
    }
  }
  if (map.path[0] == '\0') {
    return NULL;
  }
  const int existing = gdk::texture::findTexture(map.path);
  if (existing > 0) {
    ::gl::texture* tex = gdk_rt::texture_for(existing);
    if (tex != NULL && tex->id() != 0 && tex->texture_type() == GL_TEXTURE_2D) {
      return tex;
    }
  }
  char resolved[512];
  resolved[0] = '\0';
  if (ed.textureLookup != NULL) {
    char file[512];
    char texOrigin[512];
    if (ed.textureLookup(map.path,
                         file,
                         (int)sizeof(file),
                         texOrigin,
                         (int)sizeof(texOrigin),
                         ed.textureLookupUser)) {
      resolveMapFilePath(texOrigin[0] != '\0' ? texOrigin : mat.origin,
                         ed.browseDir,
                         file,
                         resolved,
                         (int)sizeof(resolved));
    }
  }
  if (resolved[0] == '\0') {
    resolveMapFilePath(
      mat.origin, ed.browseDir, map.path, resolved, (int)sizeof(resolved));
  }
  return previewTexture2D(resolved, map.path);
}

static bool
drawTextureCombo(MaterialEditor& ed, MaterialDesc& mat, MaterialTexMap& map)
{
  bool changed = false;
  ::gl::texture* curTex = mapPreviewTexture(ed, mat, map);
  drawTextureThumb(curTex, 20.0f);
  ImGui::SameLine();
  const char* preview = map.path[0] != '\0' ? fileLabel(map.path) : "(none)";
  if (ImGui::BeginCombo("Loaded", preview)) {
    if (ImGui::Selectable("(none)", map.texture <= 0 && map.path[0] == '\0')) {
      releaseMapTexture(map);
      map.path[0] = '\0';
      changed = true;
    }
    const int texCount = gdk::texture::textureCount();
    for (int i = 0; i < texCount; ++i) {
      const int handle = gdk::texture::textureAt(i);
      const char* name = gdk::texture::textureName(handle);
      if (name == NULL || name[0] == '\0') {
        continue;
      }
      const bool selected = map.texture == handle;
      ::gl::texture* itemTex = gdk_rt::texture_for(handle);
      drawTextureThumb(itemTex, 20.0f);
      ImGui::SameLine();
      if (ImGui::Selectable(name, selected)) {
        assignLoadedTexture(map, handle);
        changed = true;
      }
      if (selected) {
        ImGui::SetItemDefaultFocus();
      }
    }
    ImGui::EndCombo();
  }
  return changed;
}

static bool
drawMaps(MaterialEditor& ed, MaterialDesc& mat, bool editable)
{
  bool changed = false;
  ImGui::TextUnformatted("Texture maps");
  int removeIdx = -1;
  for (int i = 0; i < mat.mapCount; ++i) {
    MaterialTexMap& map = mat.maps[i];
    if (!mapShown(map, ed.showUnused)) {
      continue;
    }
    ImGui::PushID(i);
    drawTextureThumb(mapPreviewTexture(ed, mat, map), 32.0f);
    ImGui::SameLine();
    ImGui::BeginGroup();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(map.key);
    AssetEditor* assets =
      ed.textureLookupUser != NULL ? (AssetEditor*)ed.textureLookupUser : NULL;
    if (assets != NULL && assetEditorHasDocPath(*assets) &&
        mapPathIsFileReference(map.path)) {
      char rel[512];
      assetEditorToStoredPath(*assets, mat.origin, map.path, rel, (int)sizeof(rel));
      ImGui::TextDisabled("%s", rel);
    } else if (map.path[0] != '\0') {
      ImGui::TextDisabled("%s", map.path);
    }
    if (editable) {
      if (assets != NULL) {
        char picked[128];
        copyBounded(picked, (int)sizeof(picked), map.path);
        if (assetEditorDrawTextureSelector(
              *assets, "Texture", map.path, true, picked, (int)sizeof(picked))) {
          if (picked[0] == '\0') {
            releaseMapTexture(map);
            map.path[0] = '\0';
          } else {
            assetEditorApplyRuntime(*assets);
            const int handle = gdk::texture::findTexture(picked);
            if (handle > 0) {
              assignLoadedTexture(map, handle);
            } else {
              setMapPath(map, picked, 0, false);
            }
          }
          changed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button(ICON_CLOSE " Clear")) {
          releaseMapTexture(map);
          map.path[0] = '\0';
          changed = true;
        }
      } else {
        if (ImGui::Button(ICON_SEARCH " Browse")) {
          sBrowserMapSlot = i;
          openBrowser(ed, 3, ".png,.jpg,.jpeg,.tga,.bmp", "Load texture");
        }
        ImGui::SameLine();
        if (ImGui::Button(ICON_CLOSE " Clear")) {
          releaseMapTexture(map);
          map.path[0] = '\0';
          changed = true;
        }
        if (drawTextureCombo(ed, mat, map)) {
          changed = true;
        }
      }
      if (!map.fromModel) {
        ImGui::SameLine();
        if (ImGui::Button(ICON_DELETE " Remove")) {
          removeIdx = i;
        }
      }
    }
    ImGui::EndGroup();
    ImGui::Separator();
    ImGui::PopID();
  }

  if (removeIdx >= 0) {
    releaseMapTexture(mat.maps[removeIdx]);
    for (int i = removeIdx; i < mat.mapCount - 1; ++i) {
      mat.maps[i] = mat.maps[i + 1];
    }
    --mat.mapCount;
    changed = true;
  }

  if (editable) {
    static char sAddMapKey[64] = {};
    ImGui::InputText("Map slot", sAddMapKey, sizeof(sAddMapKey));
    ImGui::SameLine();
    if (ImGui::Button(ICON_ADD " Add map") && sAddMapKey[0] != '\0') {
      SlotDef def = {sAddMapKey, true, 0, {0.0f, 0.0f, 0.0f, 0.0f}};
      addMapSlot(mat, def, false);
      sAddMapKey[0] = '\0';
      changed = true;
    }
  }
  return changed;
}

static bool
drawProps(MaterialDesc& mat, bool showUnused, bool editable)
{
  bool changed = false;
  ImGui::TextUnformatted("Shader properties");
  int removeIdx = -1;
  for (int i = 0; i < mat.propCount; ++i) {
    MaterialProperty& prop = mat.props[i];
    if (!propShown(prop, showUnused)) {
      continue;
    }
    ImGui::PushID(i);
    if (!editable) {
      if (prop.kind == MATERIAL_PROP_FLOAT) {
        ImGui::Text("%s: %.3f", prop.key, prop.v[0]);
      } else if (prop.kind == MATERIAL_PROP_VEC3) {
        ImGui::Text("%s: %.3f %.3f %.3f", prop.key, prop.v[0], prop.v[1],
                    prop.v[2]);
      } else if (prop.kind == MATERIAL_PROP_COLOR) {
        ImGui::ColorButton("##c",
                           ImVec4(prop.v[0], prop.v[1], prop.v[2], prop.v[3]));
        ImGui::SameLine();
        ImGui::Text("%s: %.3f %.3f %.3f %.3f",
                    prop.key,
                    prop.v[0],
                    prop.v[1],
                    prop.v[2],
                    prop.v[3]);
      } else {
        ImGui::Text("%s: %.3f %.3f %.3f %.3f",
                    prop.key,
                    prop.v[0],
                    prop.v[1],
                    prop.v[2],
                    prop.v[3]);
      }
    } else {
      bool edited = false;
      if (prop.kind == MATERIAL_PROP_FLOAT) {
        edited = ImGui::DragFloat(prop.key, &prop.v[0], 0.01f);
      } else if (prop.kind == MATERIAL_PROP_VEC3) {
        edited = ImGui::DragFloat3(prop.key, prop.v, 0.01f);
      } else if (prop.kind == MATERIAL_PROP_COLOR) {
        edited = ImGui::ColorEdit4(prop.key, prop.v, ImGuiColorEditFlags_Float);
      } else {
        edited = ImGui::DragFloat4(prop.key, prop.v, 0.01f);
      }
      if (edited) {
        prop.filled = true;
        changed = true;
      }
      if (!prop.fromModel) {
        ImGui::SameLine();
        if (ImGui::SmallButton(ICON_CLOSE)) {
          removeIdx = i;
        }
      }
    }
    ImGui::PopID();
  }

  if (removeIdx >= 0) {
    for (int i = removeIdx; i < mat.propCount - 1; ++i) {
      mat.props[i] = mat.props[i + 1];
    }
    --mat.propCount;
    changed = true;
  }

  if (editable) {
    static char sAddPropKey[64] = {};
    static int sAddPropKind = MATERIAL_PROP_FLOAT;
    ImGui::InputText("Property", sAddPropKey, sizeof(sAddPropKey));
    const char* kinds[] = {"float", "vec3", "vec4", "color"};
    ImGui::Combo("Type", &sAddPropKind, kinds, 4);
    ImGui::SameLine();
    if (ImGui::Button(ICON_ADD " Add property") && sAddPropKey[0] != '\0') {
      SlotDef def = {sAddPropKey, false, sAddPropKind, {0.0f, 0.0f, 0.0f, 1.0f}};
      if (sAddPropKind == MATERIAL_PROP_VEC3 || sAddPropKind == MATERIAL_PROP_COLOR) {
        def.def[0] = def.def[1] = def.def[2] = 1.0f;
        def.def[3] = 1.0f;
      }
      addPropSlot(mat, def, false);
      sAddPropKey[0] = '\0';
      changed = true;
    }
  }
  return changed;
}

static bool
drawBrowser(MaterialEditor& ed)
{
  if (!sBrowser.open) {
    return false;
  }
  bool changed = false;
  if (fileBrowserDraw(sBrowser, false)) {
    copyBounded(ed.browseDir, (int)sizeof(ed.browseDir), sBrowser.directory);
    if (sBrowserMode == 1) {
      changed = materialEditorLoadJson(ed, sBrowser.selectedPath);
    } else if (sBrowserMode == 2) {
      char path[512];
      copyBounded(path, (int)sizeof(path), sBrowser.selectedPath);
      if (strrchr(path, '.') == NULL) {
        strncat(path, ".json", sizeof(path) - strlen(path) - 1);
      }
      materialEditorSaveJson(ed, path);
    } else if (sBrowserMode == 3) {
      MaterialDesc* mat = ensureCurrent(ed);
      if (mat != NULL && sBrowserMapSlot >= 0 &&
          sBrowserMapSlot < mat->mapCount) {
        char stored[512];
        assetEditorPathToStored(ed.jsonPath,
                                ed.browseDir,
                                mat->origin,
                                sBrowser.selectedPath,
                                stored,
                                (int)sizeof(stored));
        if (loadMapFile(mat->maps[sBrowserMapSlot], sBrowser.selectedPath, stored)) {
          changed = true;
          setStatus(ed, "Texture loaded.");
        } else {
          setStatus(ed, "Failed to load texture.");
        }
      }
    }
    sBrowser.open = false;
  }
  return changed;
}

} // namespace

int
materialEditorModelCount()
{
  return MATERIAL_MODEL_COUNT;
}

const char*
materialEditorModelId(int model)
{
  switch (model) {
    case MATERIAL_MODEL_M3D:
      return "m3d";
    default:
      return "generic";
  }
}

const char*
materialEditorModelLabel(int model)
{
  switch (model) {
    case MATERIAL_MODEL_M3D:
      return "M3D";
    default:
      return "Generic";
  }
}

int
materialEditorModelFromId(const char* id)
{
  if (id == NULL) {
    return -1;
  }
  if (strcmp(id, "m3d") == 0) {
    return MATERIAL_MODEL_M3D;
  }
  if (strcmp(id, "generic") == 0) {
    return MATERIAL_MODEL_GENERIC;
  }
  return -1;
}

void
materialEditorInit(MaterialEditor& ed, const char* browseDir)
{
  memset(&ed, 0, sizeof(ed));
  copyBounded(ed.browseDir, (int)sizeof(ed.browseDir), browseDir);
  initDesc(ed.materials[0], MATERIAL_MODEL_GENERIC);
  ed.materialCount = 1;
  ed.selected = 0;
  ed.showPreview = true;
  ed.previewShape = 0;
  ++sWhiteRefs;
}

void
materialEditorShutdown(MaterialEditor& ed)
{
  releaseAllTextures(ed);
  clearMapPreviewCache();
  releaseOwnedMaterial(ed);
  ed.materialCount = 0;
  ed.selected = 0;
  ed.jsonPath[0] = '\0';
  ed.dirty = false;
  ed.gdkMaterial = 0;
  ed.gdkMaterialOwned = false;
  ed.textureLookup = NULL;
  ed.textureLookupUser = NULL;
  if (sWhiteRefs > 0) {
    --sWhiteRefs;
  }
  if (sWhiteRefs <= 0 && sWhiteTex > 0) {
    if (gdk::texture::textureExist(sWhiteTex)) {
      gdk::texture::deleteTexture(sWhiteTex);
    }
    sWhiteTex = 0;
    sWhiteRefs = 0;
  }
}

void
materialEditorReset(MaterialEditor& ed, int model)
{
  releaseAllTextures(ed);
  ed.materialCount = 0;
  ed.selected = 0;
  ed.jsonPath[0] = '\0';
  initDesc(ed.materials[0], model);
  ed.materialCount = 1;
  ed.dirty = true;
}

void
materialEditorSetModel(MaterialEditor& ed, int model)
{
  MaterialDesc* mat = ensureCurrent(ed);
  if (mat == NULL) {
    return;
  }
  if (model < 0 || model >= MATERIAL_MODEL_COUNT) {
    model = MATERIAL_MODEL_GENERIC;
  }
  applyModelSlots(*mat, model, true);
  ed.showUnused = true;
  ed.dirty = true;
}

MaterialDesc*
materialEditorCurrent(MaterialEditor& ed)
{
  return ensureCurrent(ed);
}

const MaterialDesc*
materialEditorCurrent(const MaterialEditor& ed)
{
  if (ed.selected < 0 || ed.selected >= ed.materialCount) {
    return NULL;
  }
  return &ed.materials[ed.selected];
}

bool
materialEditorAddNew(MaterialEditor& ed)
{
  if (ed.materialCount >= MATERIAL_EDITOR_MAX_MATERIALS) {
    return false;
  }
  initDesc(ed.materials[ed.materialCount], MATERIAL_MODEL_GENERIC);
  ed.selected = ed.materialCount;
  ++ed.materialCount;
  ed.dirty = true;
  return true;
}

void
materialEditorRemoveAt(MaterialEditor& ed, int index)
{
  if (index < 0 || index >= ed.materialCount) {
    return;
  }
  releaseDescTextures(ed.materials[index]);
  for (int i = index; i < ed.materialCount - 1; ++i) {
    ed.materials[i] = ed.materials[i + 1];
  }
  --ed.materialCount;
  if (ed.selected >= ed.materialCount) {
    ed.selected = ed.materialCount - 1;
  }
  ed.dirty = true;
}

bool
materialEditorAppendFromObject(MaterialEditor& ed,
                               data::json::object& matobj,
                               const char* origin)
{
  if (ed.materialCount >= MATERIAL_EDITOR_MAX_MATERIALS) {
    return false;
  }
  MaterialDesc& mat = ed.materials[ed.materialCount];
  readJsonMaterial(mat, matobj); // clears the origin as well
  copyBounded(mat.origin, (int)sizeof(mat.origin), origin);
  ++ed.materialCount;
  return true;
}

bool
materialEditorAppendFromM3dDesc(MaterialEditor& ed,
                                  const data::m3d_loader::material_desc& src,
                                  const char* const* textureCatalogNames,
                                  int textureCatalogCount)
{
  if (ed.materialCount >= MATERIAL_EDITOR_MAX_MATERIALS) {
    return false;
  }

  MaterialDesc& mat = ed.materials[ed.materialCount];
  initDesc(mat, MATERIAL_MODEL_M3D);
  copyBounded(mat.shader, (int)sizeof(mat.shader), "m3d");
  if (src.name.getLength() > 0) {
    copyBounded(mat.name, (int)sizeof(mat.name), src.name.cstr());
  }

  for (int pi = 0; pi < src.properties.size(); ++pi) {
    const data::m3d_loader::material_property_desc& prop = src.properties[pi];
    const char* key = prop.key.cstr();
    if (key == NULL || key[0] == '\0') {
      continue;
    }
    if (prop.kind == data::m3d_loader::M3D_PROP_TEXTURE_MAP) {
      const char* mapKey = canonicalAlbedoMapKey(key);
      int idx = findMap(mat, mapKey);
      if (idx < 0 && mat.mapCount < MATERIAL_EDITOR_MAX_MAPS) {
        MaterialTexMap& extra = mat.maps[mat.mapCount++];
        memset(&extra, 0, sizeof(extra));
        copyBounded(extra.key, (int)sizeof(extra.key), mapKey);
        extra.fromModel = false;
        idx = mat.mapCount - 1;
      }
      if (idx < 0) {
        continue;
      }
      const char* texName = NULL;
      if (prop.texture.valid && prop.texture.index >= 0 &&
          prop.texture.index < textureCatalogCount &&
          textureCatalogNames != NULL &&
          textureCatalogNames[prop.texture.index] != NULL &&
          textureCatalogNames[prop.texture.index][0] != '\0') {
        texName = textureCatalogNames[prop.texture.index];
      } else if (prop.texture.valid && prop.texture.name.getLength() > 0) {
        texName = prop.texture.name.cstr();
      } else {
        texName = key;
      }
      copyBounded(mat.maps[idx].path, (int)sizeof(mat.maps[idx].path), texName);
    } else if (prop.kind == data::m3d_loader::M3D_PROP_COLOR) {
      int idx = findProp(mat, key);
      if (idx < 0 && mat.propCount < MATERIAL_EDITOR_MAX_PROPS) {
        MaterialProperty& extra = mat.props[mat.propCount++];
        memset(&extra, 0, sizeof(extra));
        copyBounded(extra.key, (int)sizeof(extra.key), key);
        extra.kind = MATERIAL_PROP_COLOR;
        extra.fromModel = false;
        idx = mat.propCount - 1;
      }
      if (idx >= 0) {
        mat.props[idx].kind = MATERIAL_PROP_COLOR;
        mat.props[idx].v[0] = prop.color.x;
        mat.props[idx].v[1] = prop.color.y;
        mat.props[idx].v[2] = prop.color.z;
        mat.props[idx].v[3] = prop.color.w;
        mat.props[idx].filled = true;
      }
    } else if (prop.kind == data::m3d_loader::M3D_PROP_FLOAT ||
               prop.kind == data::m3d_loader::M3D_PROP_UINT) {
      int idx = findProp(mat, key);
      if (idx < 0 && mat.propCount < MATERIAL_EDITOR_MAX_PROPS) {
        MaterialProperty& extra = mat.props[mat.propCount++];
        memset(&extra, 0, sizeof(extra));
        copyBounded(extra.key, (int)sizeof(extra.key), key);
        extra.kind = MATERIAL_PROP_FLOAT;
        extra.fromModel = false;
        idx = mat.propCount - 1;
      }
      if (idx >= 0) {
        mat.props[idx].kind = MATERIAL_PROP_FLOAT;
        mat.props[idx].v[0] =
          prop.kind == data::m3d_loader::M3D_PROP_UINT
            ? (float)prop.uint_value
            : prop.scalar;
        mat.props[idx].filled = true;
      }
    }
  }

  ++ed.materialCount;
  ed.dirty = true;
  return true;
}

bool
materialEditorDraw(MaterialEditor& ed, bool showList)
{
  bool changed = false;
  ImGui::PushID(&ed);

  MaterialDesc* mat = NULL;
  if (showList) {
    ImGui::TextUnformatted("Materials");
    int removeMat = -1;
    for (int i = 0; i < ed.materialCount; ++i) {
      ImGui::PushID(i + 1000);
      const bool selected = i == ed.selected;
      const char* label = ed.materials[i].name[0] != '\0' ? ed.materials[i].name
                                                          : "(unnamed)";
      if (ImGui::Selectable(label, selected)) {
        ed.selected = i;
        changed = true;
      }
      ImGui::SameLine();
      if (ImGui::SmallButton(ICON_CLOSE) && ed.materialCount > 1) {
        removeMat = i;
      }
      ImGui::PopID();
    }
    if (removeMat >= 0) {
      materialEditorRemoveAt(ed, removeMat);
      changed = true;
    }
    if (ImGui::Button(ICON_MATERIAL " Add material") && materialEditorAddNew(ed)) {
      changed = true;
    }
    mat = ensureCurrent(ed);
    ImGui::Separator();
  } else if (ed.selected >= 0 && ed.selected < ed.materialCount) {
    mat = &ed.materials[ed.selected];
  }

  if (mat == NULL) {
    ImGui::PopID();
    return drawBrowser(ed) || changed;
  }

  if (ed.showPreview) {
    materialPreviewDraw(ed, ImGui::GetIO().DeltaTime);
    ImGui::Separator();
  }

  const bool locked = mat->origin[0] != '\0';
  if (locked) {
    ImGui::TextDisabled("From %s", fileLabel(mat->origin));
    ImGui::Text("Name: %s", mat->name);
    ImGui::Text("Shader: %s", mat->shader);
    ImGui::Text("Model: %s", materialEditorModelLabel(mat->model));
    ImGui::Text("Translucent: %s", mat->translucent ? "yes" : "no");
    ImGui::Text("Priority: %.3f", mat->priority);
  } else {
    const char* modelPreview = materialEditorModelLabel(mat->model);
    if (ImGui::BeginCombo("Model", modelPreview)) {
      for (int i = 0; i < MATERIAL_MODEL_COUNT; ++i) {
        const bool selected = i == mat->model;
        if (ImGui::Selectable(materialEditorModelLabel(i), selected)) {
          materialEditorSetModel(ed, i);
          changed = true;
        }
        if (selected) {
          ImGui::SetItemDefaultFocus();
        }
      }
      ImGui::EndCombo();
    }

    if (ImGui::InputText("Name", mat->name, sizeof(mat->name))) {
      changed = true;
    }
    if (drawShaderCombo(ed, *mat)) {
      changed = true;
    }
    if (ImGui::Checkbox("Translucent", &mat->translucent)) {
      changed = true;
    }
    if (ImGui::DragFloat("Priority", &mat->priority, 0.01f)) {
      changed = true;
    }
  }

  ImGui::Checkbox("Show unused", &ed.showUnused);
  ImGui::Separator();
  if (drawMaps(ed, *mat, !locked)) {
    changed = true;
  }
  ImGui::Separator();
  if (drawProps(*mat, ed.showUnused, !locked)) {
    changed = true;
  }

  if (ed.status[0] != '\0') {
    ImGui::Separator();
    ImGui::TextWrapped("%s", ed.status);
  }

  if (drawBrowser(ed)) {
    changed = true;
  }

  ImGui::PopID();
  if (changed && !locked) {
    ed.dirty = true;
    materialEditorApply(ed);
  }
  return changed;
}

static void
resolveMapTextureFromPath(MaterialTexMap& map)
{
  if (map.texture > 0 || map.path[0] == '\0') {
    return;
  }
  const int handle = gdk::texture::findTexture(map.path);
  if (handle > 0) {
    map.texture = handle;
    map.owned = false;
  }
}

// the shader, the values and the textures of mat into a gdk material
static void
applyDesc(MaterialDesc* mat, int gdkMaterial)
{
  const int shader = gdk::shader::loadShader(
    mat->shader[0] != '\0' ? mat->shader : "environment2");
  if (shader > 0) {
    gdk::material::setMaterialShader(gdkMaterial, shader);
  }

  ::scene::visual::material* live = gdk_rt::material_for(gdkMaterial);
  if (live != NULL) {
    live->vars.clear_uniform_values();
  }

  gdk::material::setMaterialTranslucent(gdkMaterial, mat->translucent ? 1 : 0);
  gdk::material::setMaterialPriority(gdkMaterial, mat->priority);

  int albedo = 0;
  for (int i = 0; i < mat->mapCount; ++i) {
    MaterialTexMap& map = mat->maps[i];
    resolveMapTextureFromPath(map);
    if (map.texture <= 0) {
      continue;
    }
    gdk::texture::setMaterialTexture(gdkMaterial, map.key, map.texture, i);
    if (strcmp(map.key, "texture0") == 0 || strcmp(map.key, "map_Kd") == 0) {
      albedo = map.texture;
    }
  }
  if (albedo > 0) {
    gdk::texture::setMaterialTexture(gdkMaterial, "texture0", albedo, 0);
  } else {
    const int white = whiteTexture();
    if (white > 0) {
      gdk::texture::setMaterialTexture(gdkMaterial, "texture0", white, 0);
    }
  }

  for (int i = 0; i < mat->propCount; ++i) {
    const MaterialProperty& prop = mat->props[i];
    if (!prop.fromModel && !prop.filled) {
      continue;
    }
    if (prop.kind == MATERIAL_PROP_FLOAT) {
      gdk::material::setMaterialFloat(gdkMaterial, prop.key, prop.v[0]);
    } else if (prop.kind == MATERIAL_PROP_VEC3) {
      gdk::material::setMaterialVec3(
        gdkMaterial, prop.key, math::vec3(prop.v[0], prop.v[1], prop.v[2]));
    } else {
      gdk::material::setMaterialVec4(
        gdkMaterial,
        prop.key,
        math::vec4(prop.v[0], prop.v[1], prop.v[2], prop.v[3]));
    }
  }

  const MaterialProperty* kd = propPtr(*mat, "Kd");
  const MaterialProperty* color = propPtr(*mat, "color");
  if (color == NULL && kd != NULL) {
    gdk::material::setMaterialColor(
      gdkMaterial, math::vec4(kd->v[0], kd->v[1], kd->v[2], kd->v[3]));
  }

  const MaterialProperty* opacity = propPtr(*mat, "d");
  if (opacity != NULL && opacity->v[0] < 0.999f) {
    gdk::material::setMaterialTranslucent(gdkMaterial, 1);
  }
}

bool
materialEditorApplyTo(MaterialEditor& ed, int index, int gdkMaterial)
{
  if (index < 0 || index >= ed.materialCount ||
      !gdk::material::materialExist(gdkMaterial)) {
    return false;
  }
  applyDesc(&ed.materials[index], gdkMaterial);
  return true;
}

bool
materialEditorApply(MaterialEditor& ed)
{
  MaterialDesc* mat = ensureCurrent(ed);
  if (mat == NULL) {
    return false;
  }

  if (ed.gdkMaterial <= 0 || !gdk::material::materialExist(ed.gdkMaterial)) {
    ed.gdkMaterial = gdk::material::createMaterial(
      mat->name[0] != '\0' ? mat->name : "material");
    ed.gdkMaterialOwned = ed.gdkMaterial > 0;
  }
  if (ed.gdkMaterial <= 0) {
    setStatus(ed, "Failed to create material.");
    return false;
  }

  applyDesc(mat, ed.gdkMaterial);
  ed.dirty = false;
  return true;
}

void
materialEditorBindMesh(MaterialEditor& ed, int mesh)
{
  if (mesh <= 0) {
    return;
  }
  if (ed.gdkMaterial <= 0 || !gdk::material::materialExist(ed.gdkMaterial)) {
    materialEditorApply(ed);
  }
  if (ed.gdkMaterial > 0) {
    gdk::material::setMeshMaterial(mesh, ed.gdkMaterial);
  }
}

bool
materialEditorHasFileTexture(const MaterialEditor& ed)
{
  const MaterialDesc* mat = materialEditorCurrent(ed);
  if (mat == NULL) {
    return false;
  }
  for (int i = 0; i < mat->mapCount; ++i) {
    if (mat->maps[i].path[0] != '\0' || mat->maps[i].texture > 0) {
      return true;
    }
  }
  return false;
}

bool
materialEditorReadFromObject(MaterialEditor& ed, data::json::object& root)
{
  releaseAllTextures(ed);
  ed.materialCount = 0;
  ed.selected = 0;

  if (root["materials"].type() == data::json::value::TYPE_ARRAY) {
    data::json::array& arr = root["materials"].unwrap<data::json::array>();
    for (int i = 0; i < arr.size() && ed.materialCount < MATERIAL_EDITOR_MAX_MATERIALS;
         ++i) {
      if (arr[i].type() != data::json::value::TYPE_OBJECT) {
        continue;
      }
      readJsonMaterial(ed.materials[ed.materialCount],
                       arr[i].unwrap<data::json::object>());
      ++ed.materialCount;
    }
  }

  if (ed.materialCount <= 0) {
    initDesc(ed.materials[0], MATERIAL_MODEL_GENERIC);
    ed.materialCount = 1;
  }
  ed.dirty = true;
  materialEditorApply(ed);
  return true;
}

void
materialEditorWriteToObject(const MaterialEditor& ed, data::json::object& root)
{
  int owned = 0;
  for (int i = 0; i < ed.materialCount; ++i) {
    if (ed.materials[i].origin[0] == '\0') {
      ++owned;
    }
  }
  if (owned <= 0) {
    return;
  }
  root["materials"] = data::json::array();
  data::json::array& arr = root["materials"].unwrap<data::json::array>();
  for (int i = 0; i < ed.materialCount; ++i) {
    if (ed.materials[i].origin[0] != '\0') {
      continue;
    }
    data::json::object matobj;
    writeJsonMaterial(ed, ed.materials[i], matobj);
    arr.push(matobj);
  }
}

bool
materialEditorLoadJson(MaterialEditor& ed, const char* path)
{
  if (path == NULL || path[0] == '\0' || !platf::fileExists(path)) {
    setStatus(ed, "Failed to load JSON.");
    return false;
  }

  data::json::object* root = NULL;
  data::json::parse_file(path, root);
  if (root == NULL) {
    setStatus(ed, "Failed to parse JSON.");
    return false;
  }

  materialEditorReadFromObject(ed, *root);
  mSAFE_DELETE(root);
  copyBounded(ed.jsonPath, (int)sizeof(ed.jsonPath), path);
  setStatus(ed, "Loaded JSON.");
  return true;
}

bool
materialEditorSaveJson(MaterialEditor& ed, const char* path)
{
  if (path == NULL || path[0] == '\0') {
    setStatus(ed, "No JSON path.");
    return false;
  }

  data::json::object root;
  materialEditorWriteToObject(ed, root);
  if (!writeJsonFile(path, root)) {
    setStatus(ed, "Failed to write JSON.");
    return false;
  }
  copyBounded(ed.jsonPath, (int)sizeof(ed.jsonPath), path);
  setStatus(ed, "Saved JSON.");
  return true;
}

void
materialEditorUnload(MaterialEditor& ed)
{
  releaseAllTextures(ed);
  ed.materialCount = 0;
  ed.selected = 0;
  ed.jsonPath[0] = '\0';
  initDesc(ed.materials[0], MATERIAL_MODEL_GENERIC);
  ed.materialCount = 1;
  ed.dirty = true;
  if (ed.gdkMaterial > 0 && gdk::material::materialExist(ed.gdkMaterial)) {
    materialEditorApply(ed);
  }
}

bool
materialEditorImportM3d(MaterialEditor& ed, int mesh, int matIndex)
{
  releaseAllTextures(ed);
  ed.materialCount = 0;
  ed.selected = 0;
  ed.jsonPath[0] = '\0';

  const int begin = matIndex >= 0 ? matIndex : 0;
  const int end = matIndex >= 0 ? matIndex + 1 : gdk::m3d::materialCount(mesh);

  for (int mi = begin; mi < end && ed.materialCount < MATERIAL_EDITOR_MAX_MATERIALS;
       ++mi) {
    gdk::m3d::Material src;
    if (!gdk::m3d::getMaterial(mesh, mi, src)) {
      break;
    }
    MaterialDesc& mat = ed.materials[ed.materialCount];
    initDesc(mat, MATERIAL_MODEL_M3D);
    copyBounded(mat.shader, (int)sizeof(mat.shader), "m3d");
    if (src.name[0] != '\0') {
      copyBounded(mat.name, (int)sizeof(mat.name), src.name);
    }

    gdk::m3d::Property prop;
    for (int pi = 0; gdk::m3d::getMaterialProperty(mesh, mi, pi, prop); ++pi) {
      const char* key = prop.key;
      if (key[0] == '\0') {
        continue;
      }
      if (prop.kind == gdk::m3d::PROPERTY_TEXTURE) {
        int idx = findMap(mat, key);
        if (idx < 0 && mat.mapCount < MATERIAL_EDITOR_MAX_MAPS) {
          MaterialTexMap& extra = mat.maps[mat.mapCount++];
          memset(&extra, 0, sizeof(extra));
          copyBounded(extra.key, (int)sizeof(extra.key), key);
          extra.fromModel = false;
          idx = mat.mapCount - 1;
        }
        if (idx < 0) {
          continue;
        }
        gdk::m3d::Texture inFile;
        const bool hasTexture = gdk::m3d::getTexture(mesh, prop.texture, inFile) != 0;
        const char* texName = hasTexture && inFile.name[0] != '\0' ? inFile.name : key;
        copyBounded(mat.maps[idx].path, (int)sizeof(mat.maps[idx].path), texName);
        if (hasTexture) {
          const int tex =
            gdk::texture::createTextureFromM3d(mesh, prop.texture);
          if (tex > 0) {
            setMapPath(mat.maps[idx], texName, tex, true);
          }
        }
      } else if (prop.kind == gdk::m3d::PROPERTY_COLOR) {
        int idx = findProp(mat, key);
        if (idx < 0 && mat.propCount < MATERIAL_EDITOR_MAX_PROPS) {
          MaterialProperty& extra = mat.props[mat.propCount++];
          memset(&extra, 0, sizeof(extra));
          copyBounded(extra.key, (int)sizeof(extra.key), key);
          extra.kind = MATERIAL_PROP_COLOR;
          extra.fromModel = false;
          idx = mat.propCount - 1;
        }
        if (idx >= 0) {
          mat.props[idx].kind = MATERIAL_PROP_COLOR;
          mat.props[idx].v[0] = prop.color.x;
          mat.props[idx].v[1] = prop.color.y;
          mat.props[idx].v[2] = prop.color.z;
          mat.props[idx].v[3] = prop.color.w;
          mat.props[idx].filled = true;
        }
      } else if (prop.kind == gdk::m3d::PROPERTY_FLOAT ||
                 prop.kind == gdk::m3d::PROPERTY_INT) {
        int idx = findProp(mat, key);
        if (idx < 0 && mat.propCount < MATERIAL_EDITOR_MAX_PROPS) {
          MaterialProperty& extra = mat.props[mat.propCount++];
          memset(&extra, 0, sizeof(extra));
          copyBounded(extra.key, (int)sizeof(extra.key), key);
          extra.kind = MATERIAL_PROP_FLOAT;
          extra.fromModel = false;
          idx = mat.propCount - 1;
        }
        if (idx >= 0) {
          mat.props[idx].kind = MATERIAL_PROP_FLOAT;
          mat.props[idx].v[0] = prop.number;
          mat.props[idx].filled = true;
        }
      }
    }
    ++ed.materialCount;
  }

  if (ed.materialCount <= 0) {
    initDesc(ed.materials[0], MATERIAL_MODEL_M3D);
    ed.materialCount = 1;
  }
  ed.dirty = true;
  materialEditorApply(ed);
  setStatus(ed, "Imported M3D materials.");
  return true;
}

} // namespace editorCore
