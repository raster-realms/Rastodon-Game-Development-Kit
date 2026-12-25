#include "./asset_editor.h"
#include "./editor_icons.h"
#include "./editor_theme.h"
#include "./file_browser.h"
#include "./material_preview.h"
#include "./shader_source_view.h"

#include <engine/data/json/jsmnpp.h>
#include <engine/data/m3d/m3d_loader.h>
#include <engine/data/memstore/assets.h>
#include <engine/game/game.h>
#include <engine/macros.h>
#include <engine/platf.h>
#include <engine/settings.h>
#include <gdk/gdk.h>
#include <gdk/gdk_engine.h>
#include <platforms/gles/common/texture.h>
#include <engine/rend/shader_source_loader.h>

#include <imgui.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace editorCore {

bool assetEditorImportMesh(AssetEditor& ed, const char* filepath);

namespace {

static FileBrowser sBrowser;
static bool sBrowserInited = false;
static int sBrowserMode = 0;
static int sFilePreview = 0;
static char sFilePreviewPath[512];
static char sShaderPreviewPath[512];
static char sShaderPreviewDefineKey[512];
static structs::string sShaderPreviewRaw;
static structs::string sShaderPreviewResolved;

static void
clearShaderPreview()
{
  sShaderPreviewPath[0] = '\0';
  sShaderPreviewDefineKey[0] = '\0';
  sShaderPreviewRaw = structs::string();
  sShaderPreviewResolved = structs::string();
}

static void
clearFilePreview()
{
  if (sFilePreview > 0) {
    gdk::texture::deleteTexture(sFilePreview);
    sFilePreview = 0;
  }
  sFilePreviewPath[0] = '\0';
  clearShaderPreview();
}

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

static void
setStatus(AssetEditor& ed, const char* message)
{
  copyBounded(ed.status, (int)sizeof(ed.status), message);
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
normalizeSlashes(char* path)
{
  if (path == NULL) {
    return;
  }
  for (char* p = path; *p != '\0'; ++p) {
    if (*p == '\\') {
      *p = '/';
    }
  }
}

static void
resolveEntryFile(const AssetEditor& ed,
                 const char* origin,
                 const char* file,
                 char* out,
                 int outSize);

static void
syncMeshEntryUrl(AssetEditor& ed, AssetMeshEntry& e);

static int
pathCmpChar(char a, char b)
{
  if (a == '\\') {
    a = '/';
  }
  if (b == '\\') {
    b = '/';
  }
  if (platf::paths_ignore_case()) {
    if (a >= 'A' && a <= 'Z') {
      a = (char)(a - 'A' + 'a');
    }
    if (b >= 'A' && b <= 'Z') {
      b = (char)(b - 'A' + 'a');
    }
  }
  return (unsigned char)a - (unsigned char)b;
}

static bool
pathPrefixEq(const char* path, const char* prefix, int prefixLen)
{
  for (int i = 0; i < prefixLen; ++i) {
    if (path[i] == '\0') {
      return false;
    }
    if (pathCmpChar(path[i], prefix[i]) != 0) {
      return false;
    }
  }
  return path[prefixLen] == '\0' || path[prefixLen] == '/' || path[prefixLen] == '\\';
}

// the next part of a path, without its slashes; a "." is left out. False after
// the last one
static bool
nextPathPart(const char*& at, const char*& part, int& length)
{
  do {
    at += strspn(at, "/\\");
    part = at;
    length = (int)strcspn(at, "/\\");
    at += length;
  } while (length == 1 && part[0] == '.');
  return length > 0;
}

static int
pathPartCount(const char* path)
{
  const char* part = NULL;
  int length = 0;
  int count = 0;
  while (nextPathPart(path, part, length)) {
    ++count;
  }
  return count;
}

static void
pathPartAt(const char* path, int index, char* out, int outSize)
{
  const char* part = NULL;
  int length = 0;
  out[0] = '\0';
  for (int i = 0; nextPathPart(path, part, length); ++i) {
    if (i == index) {
      snprintf(out, (size_t)outSize, "%.*s", length, part);
      return;
    }
  }
}

static void
resolveToAbsolutePath(const AssetEditor* ed,
                      const char* docPath,
                      const char* browseDir,
                      const char* origin,
                      const char* inPath,
                      char* out,
                      int outSize)
{
  out[0] = '\0';
  if (inPath == NULL || inPath[0] == '\0') {
    return;
  }
  if (platf::is_absolute_path(inPath)) {
    copyBounded(out, outSize, inPath);
    normalizeSlashes(out);
    return;
  }
  if (ed != NULL) {
    resolveEntryFile(*ed, origin, inPath, out, outSize);
    if (out[0] != '\0') {
      normalizeSlashes(out);
      return;
    }
  }
  char dir[512];
  if (docPath != NULL && docPath[0] != '\0') {
    parentDir(docPath, dir, (int)sizeof(dir));
  } else if (browseDir != NULL && browseDir[0] != '\0') {
    copyBounded(dir, (int)sizeof(dir), browseDir);
  } else {
    copyBounded(out, outSize, inPath);
    normalizeSlashes(out);
    return;
  }
  joinPath(out, outSize, dir, inPath);
  normalizeSlashes(out);
}

static void
relativizeFromDir(const char* fromDir, const char* toAbs, char* out, int outSize)
{
  out[0] = '\0';
  if (toAbs == NULL || toAbs[0] == '\0') {
    return;
  }
  char dir[512];
  char target[512];
  copyBounded(dir, (int)sizeof(dir), fromDir != NULL ? fromDir : "");
  copyBounded(target, (int)sizeof(target), toAbs);
  normalizeSlashes(dir);
  normalizeSlashes(target);

  const int dirLen = (int)strlen(dir);
  if (dirLen > 0 && pathPrefixEq(target, dir, dirLen)) {
    const char* tail = target + dirLen;
    while (*tail == '/') {
      ++tail;
    }
    copyBounded(out, outSize, tail);
    return;
  }

  const int dirCount = pathPartCount(dir);
  const int targetCount = pathPartCount(target);
  int common = 0;
  while (common < dirCount && common < targetCount) {
    char a[128];
    char b[128];
    pathPartAt(dir, common, a, (int)sizeof(a));
    pathPartAt(target, common, b, (int)sizeof(b));
    if (!pathEq(a, b)) {
      break;
    }
    ++common;
  }

  char rel[512];
  rel[0] = '\0';
  for (int i = common; i < dirCount; ++i) {
    strncat(rel, "../", sizeof(rel) - strlen(rel) - 1);
  }
  for (int i = common; i < targetCount; ++i) {
    char part[128];
    pathPartAt(target, i, part, (int)sizeof(part));
    if (rel[0] != '\0' && rel[strlen(rel) - 1] != '/') {
      strncat(rel, "/", sizeof(rel) - strlen(rel) - 1);
    }
    strncat(rel, part, sizeof(rel) - strlen(rel) - 1);
  }
  if (rel[0] != '\0') {
    copyBounded(out, outSize, rel);
    return;
  }
  copyBounded(out, outSize, target);
}

static void
pathToStoredImpl(const AssetEditor* ed,
                 const char* docPath,
                 const char* browseDir,
                 const char* origin,
                 const char* inPath,
                 char* out,
                 int outSize)
{
  out[0] = '\0';
  if (inPath == NULL || inPath[0] == '\0') {
    return;
  }
  if (data::is_mesh_asset_url(inPath)) {
    copyBounded(out, outSize, inPath);
    return;
  }
  if (strncmp(inPath, "embedded:", 9) == 0) {
    copyBounded(out, outSize, inPath);
    return;
  }

  char normalized[512];
  copyBounded(normalized, (int)sizeof(normalized), inPath);
  normalizeSlashes(normalized);

  if (docPath == NULL || docPath[0] == '\0') {
    copyBounded(out, outSize, normalized);
    return;
  }

  if (!platf::is_absolute_path(normalized) && strchr(normalized, '/') == NULL &&
      strchr(normalized, '\\') == NULL) {
    copyBounded(out, outSize, normalized);
    return;
  }

  char absPath[512];
  resolveToAbsolutePath(
    ed, docPath, browseDir, origin, normalized, absPath, (int)sizeof(absPath));

  char docDir[512];
  parentDir(docPath, docDir, (int)sizeof(docDir));
  normalizeSlashes(docDir);

  char rel[512];
  relativizeFromDir(docDir, absPath, rel, (int)sizeof(rel));
  if (rel[0] != '\0') {
    copyBounded(out, outSize, rel);
    normalizeSlashes(out);
    return;
  }
  copyBounded(out, outSize, normalized);
}

static void
syncMaterialDocPath(AssetEditor& ed)
{
  copyBounded(ed.materials.jsonPath,
              (int)sizeof(ed.materials.jsonPath),
              ed.path);
}

static void
normalizeEditorStoredPaths(AssetEditor& ed)
{
  if (ed.path[0] == '\0') {
    return;
  }
  for (int i = 0; i < ed.preloadCount; ++i) {
    if (ed.preloads[i].implicit) {
      continue;
    }
    char stored[512];
    pathToStoredImpl(&ed,
                     ed.path,
                     ed.browseDir,
                     NULL,
                     ed.preloads[i].path,
                     stored,
                     (int)sizeof(stored));
    copyBounded(ed.preloads[i].path, (int)sizeof(ed.preloads[i].path), stored);
  }
  for (int i = 0; i < ed.textureCount; ++i) {
    if (ed.textures[i].origin[0] != '\0') {
      continue;
    }
    char stored[512];
    pathToStoredImpl(&ed,
                     ed.path,
                     ed.browseDir,
                     ed.textures[i].origin,
                     ed.textures[i].file,
                     stored,
                     (int)sizeof(stored));
    copyBounded(ed.textures[i].file, (int)sizeof(ed.textures[i].file), stored);
  }
  for (int i = 0; i < ed.meshCount; ++i) {
    if (ed.meshes[i].origin[0] != '\0') {
      continue;
    }
    char stored[512];
    pathToStoredImpl(&ed,
                     ed.path,
                     ed.browseDir,
                     ed.meshes[i].origin,
                     ed.meshes[i].file,
                     stored,
                     (int)sizeof(stored));
    copyBounded(ed.meshes[i].file, (int)sizeof(ed.meshes[i].file), stored);
    syncMeshEntryUrl(ed, ed.meshes[i]);
  }
  for (int i = 0; i < ed.codeCount; ++i) {
    if (ed.codes[i].origin[0] != '\0') {
      continue;
    }
    char stored[512];
    pathToStoredImpl(&ed,
                     ed.path,
                     ed.browseDir,
                     ed.codes[i].origin,
                     ed.codes[i].file,
                     stored,
                     (int)sizeof(stored));
    copyBounded(ed.codes[i].file, (int)sizeof(ed.codes[i].file), stored);
  }
}

static const AssetTextureEntry*
findTextureByName(const AssetEditor& ed, const char* name)
{
  if (name == NULL || name[0] == '\0') {
    return NULL;
  }
  for (int i = 0; i < ed.textureCount; ++i) {
    if (strcmp(ed.textures[i].name, name) == 0) {
      return &ed.textures[i];
    }
  }
  return NULL;
}

static void
formatResourceLabelImpl(const AssetEditor& ed,
                        const char* name,
                        const char* origin,
                        const char* storedPath,
                        char* out,
                        int outSize)
{
  const char* n = (name != NULL && name[0] != '\0') ? name : "(unnamed)";
  if (origin != NULL && origin[0] != '\0') {
    snprintf(out, (size_t)outSize, "%s  [%s]", n, fileLabel(origin));
    return;
  }
  if (ed.path[0] == '\0' || storedPath == NULL || storedPath[0] == '\0') {
    copyBounded(out, outSize, n);
    return;
  }
  char rel[512];
  pathToStoredImpl(
    &ed, ed.path, ed.browseDir, origin, storedPath, rel, (int)sizeof(rel));
  if (rel[0] == '\0') {
    copyBounded(out, outSize, n);
    return;
  }
  snprintf(out, (size_t)outSize, "%s  [%s]", n, rel);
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
  const _size n =
    file->write((void*)jsonStr.cstr(), 1, jsonStr.getLength());
  platf::discardFile(file);
  return n == jsonStr.getLength();
}

static void
openBrowser(AssetEditor& ed, int mode, const char* ext, const char* title)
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

static void
readStringField(data::json::object& obj, const char* key, char* dst, int dstSize)
{
  if (obj[key].type() == data::json::value::TYPE_STRING) {
    copyBounded(dst, dstSize, obj[key].unwrap<structs::string>().cstr());
  }
}

static bool
preloadWalkCycle(const char* filePath, structs::list<structs::string>& stack)
{
  if (filePath == NULL || filePath[0] == '\0' || !platf::fileExists(filePath)) {
    return false;
  }
  const structs::string pathStr(filePath);
  if (stack.find(pathStr) != stack.end()) {
    return true;
  }
  data::json::object* root = NULL;
  data::json::parse_file(filePath, root);
  if (root == NULL) {
    return false;
  }
  stack.push_back(pathStr);
  bool cycle = false;
  data::json::array* arr = NULL;
  if ((*root)["preloads"].type() == data::json::value::TYPE_ARRAY) {
    arr = &(*root)["preloads"].unwrap<data::json::array>();
  } else if ((*root)["includes"].type() == data::json::value::TYPE_ARRAY) {
    arr = &(*root)["includes"].unwrap<data::json::array>();
  }
  char dir[512];
  parentDir(filePath, dir, (int)sizeof(dir));
  if (arr != NULL) {
    for (int i = 0; i < arr->size(); ++i) {
      if ((*arr)[i].type() != data::json::value::TYPE_STRING) {
        continue;
      }
      char resolved[512];
      joinPath(resolved,
               (int)sizeof(resolved),
               dir,
               (*arr)[i].unwrap<structs::string>().cstr());
      if (preloadWalkCycle(resolved, stack)) {
        cycle = true;
        break;
      }
    }
  }
  if (stack.size() > 0) {
    stack.pop_back();
  }
  mSAFE_DELETE(root);
  return cycle;
}

static void
resolveDocPath(const AssetEditor& ed, const char* file, char* out, int outSize)
{
  if (file != NULL && (file[0] == '/' || file[0] == '\\' ||
                       (file[0] != '\0' && file[1] == ':'))) {
    copyBounded(out, outSize, file);
    return;
  }
  char dir[512];
  if (ed.path[0] != '\0') {
    parentDir(ed.path, dir, (int)sizeof(dir));
  } else {
    copyBounded(dir, (int)sizeof(dir), ed.browseDir);
  }
  joinPath(out, outSize, dir, file);
}

static void
resolveEntryFile(const AssetEditor& ed,
                 const char* origin,
                 const char* file,
                 char* out,
                 int outSize)
{
  if (origin != NULL && origin[0] != '\0') {
    char dir[512];
    parentDir(origin, dir, (int)sizeof(dir));
    joinPath(out, outSize, dir, file);
    if (platf::fileExists(out)) {
      return;
    }
  }
  resolveDocPath(ed, file, out, outSize);
}

static ::gl::texture*
previewTexture2D(const char* path, const char* storeName)
{
  if (path != NULL && path[0] != '\0' && platf::fileExists(path)) {
    if (sFilePreview > 0 && pathEq(sFilePreviewPath, path)) {
      ::gl::texture* cached = gdk_rt::texture_for(sFilePreview);
      if (cached != NULL && cached->id() != 0 &&
          cached->texture_type() == GL_TEXTURE_2D) {
        return cached;
      }
    }
    clearFilePreview();
    sFilePreview = gdk::texture::loadTexture(path);
    copyBounded(sFilePreviewPath, (int)sizeof(sFilePreviewPath), path);
    ::gl::texture* loaded = gdk_rt::texture_for(sFilePreview);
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

static void
drawImagePreview(::gl::texture* tex, const float* crop)
{
  if (tex == NULL || tex->id() == 0) {
    return;
  }
  float w = (float)tex->getWidth();
  float h = (float)tex->getHeight();
  if (w < 1.0f || h < 1.0f) {
    return;
  }
  const float maxSide = 256.0f;
  const float scale = maxSide / (w > h ? w : h);
  float x = 0.0f;
  float y = 0.0f;
  float cw = 1.0f;
  float ch = 1.0f;
  if (crop != NULL) {
    x = crop[0];
    y = crop[1];
    cw = crop[2];
    ch = crop[3];
  }
  ImGui::Image((ImTextureID)(intptr_t)tex->id(),
               ImVec2(w * scale, h * scale),
               ImVec2(x, 1.0f - y),
               ImVec2(x + cw, 1.0f - (y + ch)));
  ImGui::TextDisabled("%dx%d", tex->getWidth(), tex->getHeight());
}

static const char*
jsonStrAt(data::json::object& obj, const char* key)
{
  if (obj[key].type() != data::json::value::TYPE_STRING) {
    return "";
  }
  return obj[key].unwrap<structs::string>().cstr();
}

enum
{
  TEX_WRAP_REPEAT = 0,
  TEX_WRAP_CLAMP = 1,
  TEX_WRAP_MIRROR = 2,
  TEX_FILTER_LINEAR = 0,
  TEX_FILTER_NEAREST = 1,
  TEX_FILTER_MIPMAP = 2
};

static void
initTextureEntry(AssetTextureEntry& e)
{
  memset(&e, 0, sizeof(e));
  e.nframes = 1;
  e.wrapS = TEX_WRAP_REPEAT;
  e.wrapT = TEX_WRAP_REPEAT;
  e.minFilter = TEX_FILTER_MIPMAP;
  e.magFilter = TEX_FILTER_LINEAR;
  e.crop[2] = 1.0f;
  e.crop[3] = 1.0f;
  e.tile[0] = 1.0f;
  e.tile[1] = 1.0f;
}

static int
wrapFromName(const char* name, int fallback)
{
  if (name == NULL || name[0] == '\0') {
    return fallback;
  }
  if (strcmp(name, "clamp") == 0 || strcmp(name, "clamp_to_edge") == 0) {
    return TEX_WRAP_CLAMP;
  }
  if (strcmp(name, "mirror") == 0 || strcmp(name, "mirrored_repeat") == 0) {
    return TEX_WRAP_MIRROR;
  }
  if (strcmp(name, "repeat") == 0) {
    return TEX_WRAP_REPEAT;
  }
  return fallback;
}

static int
filterFromName(const char* name, int fallback)
{
  if (name == NULL || name[0] == '\0') {
    return fallback;
  }
  if (strcmp(name, "nearest") == 0) {
    return TEX_FILTER_NEAREST;
  }
  if (strcmp(name, "linear") == 0) {
    return TEX_FILTER_LINEAR;
  }
  if (strcmp(name, "mipmap") == 0) {
    return TEX_FILTER_MIPMAP;
  }
  return fallback;
}

static const char*
wrapName(int wrap)
{
  if (wrap == TEX_WRAP_CLAMP) {
    return "clamp";
  }
  if (wrap == TEX_WRAP_MIRROR) {
    return "mirror";
  }
  return "repeat";
}

static const char*
filterName(int filter)
{
  if (filter == TEX_FILTER_NEAREST) {
    return "nearest";
  }
  if (filter == TEX_FILTER_MIPMAP) {
    return "mipmap";
  }
  return "linear";
}

static void
readFloats(data::json::value& val, float* out, int n)
{
  if (val.type() == data::json::value::TYPE_NUMBER && n > 0) {
    out[0] = (float)val.unwrap<double>();
    return;
  }
  if (val.type() != data::json::value::TYPE_ARRAY) {
    return;
  }
  data::json::array& arr = val.unwrap<data::json::array>();
  const int count = arr.size() < n ? arr.size() : n;
  for (int i = 0; i < count; ++i) {
    if (arr[i].type() == data::json::value::TYPE_NUMBER) {
      out[i] = (float)arr[i].unwrap<double>();
    }
  }
}

static void
readTextureExtras(AssetTextureEntry& e, data::json::object& o)
{
  if (o["nframes"].type() == data::json::value::TYPE_NUMBER) {
    e.nframes = (int)o["nframes"].unwrap<double>();
  }
  if (o["ncols"].type() == data::json::value::TYPE_NUMBER) {
    e.ncols = (int)o["ncols"].unwrap<double>();
  }
  const char* wrapBoth = jsonStrAt(o, "wrap");
  e.wrapS = wrapFromName(wrapBoth, e.wrapS);
  e.wrapT = wrapFromName(wrapBoth, e.wrapT);
  e.wrapS = wrapFromName(jsonStrAt(o, "wrap_s"), e.wrapS);
  e.wrapT = wrapFromName(jsonStrAt(o, "wrap_t"), e.wrapT);
  const char* filterBoth = jsonStrAt(o, "filter");
  e.minFilter = filterFromName(filterBoth, e.minFilter);
  e.magFilter = filterFromName(filterBoth, e.magFilter);
  e.minFilter = filterFromName(jsonStrAt(o, "min_filter"), e.minFilter);
  e.magFilter = filterFromName(jsonStrAt(o, "mag_filter"), e.magFilter);
  readFloats(o["crop"], e.crop, 4);
  readFloats(o["tile"], e.tile, 2);
}

static void
writeTextureExtras(const AssetTextureEntry& e, data::json::object& o)
{
  if (e.nframes > 1) {
    o["nframes"] = e.nframes;
  }
  if (e.ncols > 0) {
    o["ncols"] = e.ncols;
  }
  if (e.wrapS == e.wrapT) {
    if (e.wrapS != TEX_WRAP_REPEAT) {
      o["wrap"] = wrapName(e.wrapS);
    }
  } else {
    o["wrap_s"] = wrapName(e.wrapS);
    o["wrap_t"] = wrapName(e.wrapT);
  }
  if (e.minFilter == e.magFilter) {
    if (e.minFilter != TEX_FILTER_MIPMAP) {
      o["filter"] = filterName(e.minFilter);
    }
  } else {
    if (e.minFilter != TEX_FILTER_MIPMAP) {
      o["min_filter"] = filterName(e.minFilter);
    }
    if (e.magFilter != TEX_FILTER_LINEAR) {
      o["mag_filter"] = filterName(e.magFilter);
    }
  }
  if (e.crop[0] != 0.0f || e.crop[1] != 0.0f || e.crop[2] != 1.0f ||
      e.crop[3] != 1.0f) {
    data::json::array crop;
    crop.push(data::json::number((double)e.crop[0]));
    crop.push(data::json::number((double)e.crop[1]));
    crop.push(data::json::number((double)e.crop[2]));
    crop.push(data::json::number((double)e.crop[3]));
    o["crop"] = crop;
  }
  if (e.tile[0] != 1.0f || e.tile[1] != 1.0f) {
    data::json::array tile;
    tile.push(data::json::number((double)e.tile[0]));
    tile.push(data::json::number((double)e.tile[1]));
    o["tile"] = tile;
  }
}

static void
initCodeEntry(AssetShaderCodeEntry& e)
{
  memset(&e, 0, sizeof(e));
  copyBounded(e.type, (int)sizeof(e.type), "frag");
  e.defineCount = 0;
  e.instancedRendering = false;
}

static void
readCodeExtras(AssetShaderCodeEntry& e, data::json::object& o)
{
  e.defineCount = 0;
  e.instancedRendering = false;
  if (o["instanced_rendering"].type() == data::json::value::TYPE_BOOLEAN) {
    e.instancedRendering = o["instanced_rendering"].unwrap<bool>();
  } else if (o["instanced_rendering"].type() == data::json::value::TYPE_NUMBER) {
    e.instancedRendering = o["instanced_rendering"].unwrap<double>() > 0.0;
  }
  if (o["defines"].type() != data::json::value::TYPE_OBJECT) {
    return;
  }
  data::json::object& defs = o["defines"].unwrap<data::json::object>();
  for (int i = 0; i < (int)defs.map().size() &&
                  e.defineCount < data::ASSET_EDITOR_MAX_CODE_DEFINES;
       ++i) {
    auto kv = defs.map().keyval(i);
    AssetShaderDefineEntry& def = e.defines[e.defineCount++];
    copyBounded(def.key, (int)sizeof(def.key), kv.first.cstr());
    copyBounded(def.value,
                (int)sizeof(def.value),
                kv.second.as_string().cstr());
  }
}

static void
writeCodeExtras(const AssetShaderCodeEntry& e, data::json::object& o)
{
  if (e.instancedRendering) {
    o["instanced_rendering"] = true;
  }
  if (e.defineCount <= 0) {
    return;
  }
  data::json::object defs;
  for (int i = 0; i < e.defineCount; ++i) {
    if (e.defines[i].key[0] == '\0') {
      continue;
    }
    char* end = NULL;
    const double num = strtod(e.defines[i].value, &end);
    if (e.defines[i].value[0] != '\0' && end != NULL && *end == '\0') {
      defs[structs::string(e.defines[i].key)] = data::json::number(num);
    } else if (e.defines[i].value[0] != '\0') {
      defs[structs::string(e.defines[i].key)] = e.defines[i].value;
    } else {
      defs[structs::string(e.defines[i].key)] = data::json::number(1.0);
    }
  }
  if (defs.size() > 0) {
    o["defines"] = defs;
  }
}

static bool
readTextFileString(const char* path, structs::string& out)
{
  out = structs::string();
  if (path == NULL || path[0] == '\0' || !platf::fileExists(path)) {
    return false;
  }
  platf::file_ifc* file = platf::openFile(path, "rb");
  if (file == NULL) {
    return false;
  }
  const _size total = file->totalSize();
  if (total <= 0) {
    platf::discardFile(file);
    return false;
  }
  out = structs::string((uint32)total + 1);
  file->read(out.cstr(), 1, total);
  out.cstr()[total] = '\0';
  platf::discardFile(file);
  return true;
}

static void
appendCodeDefineMap(const AssetShaderCodeEntry& e,
                    structs::hashmap<structs::string, structs::string>& map)
{
  map.clear();
  for (int i = 0; i < e.defineCount; ++i) {
    if (e.defines[i].key[0] == '\0') {
      continue;
    }
    if (e.defines[i].value[0] == '\0') {
      map.set(structs::string(e.defines[i].key), structs::string("1"));
    } else {
      map.set(structs::string(e.defines[i].key),
              structs::string(e.defines[i].value));
    }
  }
}

static void
buildShaderPreviewDefineKey(const AssetShaderCodeEntry& e,
                            char* out,
                            int outSize)
{
  if (out == NULL || outSize <= 0) {
    return;
  }
  out[0] = '\0';
  for (int i = 0; i < e.defineCount; ++i) {
    if (e.defines[i].key[0] == '\0') {
      continue;
    }
    if (out[0] != '\0') {
      strncat(out, ";", (size_t)outSize - strlen(out) - 1);
    }
    strncat(out, e.defines[i].key, (size_t)outSize - strlen(out) - 1);
    strncat(out, "=", (size_t)outSize - strlen(out) - 1);
    strncat(out, e.defines[i].value, (size_t)outSize - strlen(out) - 1);
  }
}

static void
refreshShaderPreview(const AssetShaderCodeEntry& e, const char* resolvedPath)
{
  char defineKey[512];
  buildShaderPreviewDefineKey(e, defineKey, (int)sizeof(defineKey));
  copyBounded(sShaderPreviewPath, (int)sizeof(sShaderPreviewPath), resolvedPath);
  copyBounded(sShaderPreviewDefineKey,
              (int)sizeof(sShaderPreviewDefineKey),
              defineKey);
  sShaderPreviewRaw = structs::string();
  sShaderPreviewResolved = structs::string();
  readTextFileString(resolvedPath, sShaderPreviewRaw);
  normalizeShaderPreviewText(sShaderPreviewRaw);
  structs::hashmap<structs::string, structs::string> defs(8);
  appendCodeDefineMap(e, defs);
  sShaderPreviewResolved =
    rend::build_shader_compile_source(resolvedPath, defs, false, gl::shader_code::preamble(false).cstr());
  normalizeShaderPreviewText(sShaderPreviewResolved);
}

static bool
shaderPreviewNeedsRefresh(const AssetShaderCodeEntry& e,
                          const char* resolvedPath)
{
  char defineKey[512];
  buildShaderPreviewDefineKey(e, defineKey, (int)sizeof(defineKey));
  return !pathEq(sShaderPreviewPath, resolvedPath) ||
         !pathEq(sShaderPreviewDefineKey, defineKey);
}

static void
drawShaderSourcePreview(const AssetEditor& ed, const AssetShaderCodeEntry& e)
{
  if (e.file[0] == '\0') {
    return;
  }
  char resolved[512];
  resolveEntryFile(ed, e.origin, e.file, resolved, (int)sizeof(resolved));
  ImGui::Separator();
  if (shaderPreviewNeedsRefresh(e, resolved)) {
    refreshShaderPreview(e, resolved);
  }
  if (ImGui::BeginTabBar("shader_source_tabs")) {
    if (ImGui::BeginTabItem("File source")) {
      const float sourceHeight = ImGui::GetContentRegionAvail().y;
      if (sShaderPreviewRaw.getLength() <= 0) {
        ImGui::TextDisabled("Unavailable: %s", resolved);
      } else {
        drawShaderSourceView(
          sShaderPreviewRaw.cstr(), "shader_source_file", sourceHeight);
      }
      ImGui::EndTabItem();
    }
    if (ImGui::BeginTabItem("Pre compilation")) {
      const float sourceHeight = ImGui::GetContentRegionAvail().y;
      if (sShaderPreviewResolved.getLength() <= 0) {
        ImGui::TextDisabled("Unavailable: %s", resolved);
      } else {
        drawShaderSourceView(sShaderPreviewResolved.cstr(),
                              "shader_source_compile",
                              sourceHeight);
      }
      ImGui::EndTabItem();
    }
    ImGui::EndTabBar();
  }
}

static bool
drawCodeDefines(AssetShaderCodeEntry& e, bool editable)
{
  bool changed = false;
  ImGui::TextUnformatted("Defines");
  int removeIdx = -1;
  for (int i = 0; i < e.defineCount; ++i) {
    ImGui::PushID(i);
    if (editable) {
      ImGui::SetNextItemWidth(140.0f);
      if (ImGui::InputTextWithHint("##def_key",
                                   "Key",
                                   e.defines[i].key,
                                   (int)sizeof(e.defines[i].key))) {
        changed = true;
      }
      ImGui::SameLine();
      ImGui::SetNextItemWidth(100.0f);
      if (ImGui::InputTextWithHint("##def_val",
                                   "Value",
                                   e.defines[i].value,
                                   (int)sizeof(e.defines[i].value))) {
        changed = true;
      }
      ImGui::SameLine();
      if (ImGui::SmallButton(ICON_CLOSE)) {
        removeIdx = i;
      }
    } else if (e.defines[i].key[0] != '\0') {
      ImGui::Text("%s = %s", e.defines[i].key, e.defines[i].value);
    }
    ImGui::PopID();
  }
  if (removeIdx >= 0) {
    for (int i = removeIdx; i < e.defineCount - 1; ++i) {
      e.defines[i] = e.defines[i + 1];
    }
    --e.defineCount;
    changed = true;
  }
  if (editable) {
    if (ImGui::Button(ICON_ADD " Add define") &&
        e.defineCount < data::ASSET_EDITOR_MAX_CODE_DEFINES) {
      ++e.defineCount;
      changed = true;
    }
  } else if (e.defineCount <= 0) {
    ImGui::TextDisabled("(none)");
  }
  return changed;
}

static bool
drawTextureExtras(AssetTextureEntry& e, bool editable)
{
  bool changed = false;
  if (!editable) {
    ImGui::Text("Wrap: %s / %s", wrapName(e.wrapS), wrapName(e.wrapT));
    ImGui::Text("Filter: %s / %s", filterName(e.minFilter), filterName(e.magFilter));
    ImGui::Text("Crop: %.2f %.2f %.2f %.2f", e.crop[0], e.crop[1], e.crop[2],
                e.crop[3]);
    ImGui::Text("Tile: %.2f %.2f", e.tile[0], e.tile[1]);
    return false;
  }
  if (ImGui::Combo("Wrap S", &e.wrapS, "Repeat\0Clamp\0Mirror\0")) {
    changed = true;
  }
  if (ImGui::Combo("Wrap T", &e.wrapT, "Repeat\0Clamp\0Mirror\0")) {
    changed = true;
  }
  if (ImGui::Combo("Min filter", &e.minFilter, "Linear\0Nearest\0Mipmap\0")) {
    changed = true;
  }
  if (ImGui::Combo("Mag filter", &e.magFilter, "Linear\0Nearest\0Mipmap\0")) {
    changed = true;
  }
  if (ImGui::DragFloat4("Crop", e.crop, 0.01f, 0.0f, 1.0f)) {
    changed = true;
  }
  if (ImGui::DragFloat2("Tile", e.tile, 0.01f, 0.01f, 64.0f)) {
    changed = true;
  }
  return changed;
}

static bool
textureNameExists(const AssetEditor& ed, const char* name)
{
  for (int i = 0; i < ed.textureCount; ++i) {
    if (strcmp(ed.textures[i].name, name) == 0) {
      return true;
    }
  }
  return false;
}

static void
initMeshEntry(AssetMeshEntry& e)
{
  memset(&e, 0, sizeof(e));
}

static bool
meshNameExists(const AssetEditor& ed, const char* name)
{
  for (int i = 0; i < ed.meshCount; ++i) {
    if (strcmp(ed.meshes[i].name, name) == 0) {
      return true;
    }
  }
  return false;
}

static bool
meshUrlExists(const AssetEditor& ed, const char* url)
{
  for (int i = 0; i < ed.meshCount; ++i) {
    if (strcmp(ed.meshes[i].url, url) == 0) {
      return true;
    }
  }
  return false;
}

static void
syncMeshEntryUrl(AssetEditor& /*ed*/, AssetMeshEntry& e)
{
  if (e.name[0] == '\0') {
    e.url[0] = '\0';
    return;
  }
  char url[512];
  snprintf(url, (int)sizeof(url), "mesh/%s", e.name);
  copyBounded(e.url, (int)sizeof(e.url), url);
}

static bool
appendMeshEntry(AssetEditor& ed,
                const char* name,
                const char* url,
                const char* file,
                const char* origin)
{
  if (name == NULL || name[0] == '\0' || url == NULL || url[0] == '\0' ||
      ed.meshCount >= data::ASSET_EDITOR_MAX_MESHES || meshUrlExists(ed, url)) {
    return false;
  }
  AssetMeshEntry& e = ed.meshes[ed.meshCount++];
  initMeshEntry(e);
  copyBounded(e.name, (int)sizeof(e.name), name);
  copyBounded(e.url, (int)sizeof(e.url), url);
  if (file != NULL) {
    copyBounded(e.file, (int)sizeof(e.file), file);
  }
  if (origin != NULL) {
    copyBounded(e.origin, (int)sizeof(e.origin), origin);
  }
  return true;
}

static void
fileBaseNameNoExt(const char* path, char* out, int outSize)
{
  if (out == NULL || outSize <= 0) {
    return;
  }
  out[0] = '\0';
  if (path == NULL || path[0] == '\0') {
    return;
  }
  const char* base = path;
  const char* slash = strrchr(path, '/');
  const char* bslash = strrchr(path, '\\');
  if (slash != NULL && slash + 1 > base) {
    base = slash + 1;
  }
  if (bslash != NULL && bslash + 1 > base) {
    base = bslash + 1;
  }
  copyBounded(out, outSize, base);
  char* dot = strrchr(out, '.');
  if (dot != NULL) {
    *dot = '\0';
  }
  if (out[0] == '\0') {
    copyBounded(out, outSize, "mesh");
  }
}

static void
makeUniqueMeshName(const AssetEditor& ed, const char* base, char* out, int outSize)
{
  copyBounded(out, outSize, base);
  if (!meshNameExists(ed, out)) {
    return;
  }
  for (int i = 2; i < 1000; ++i) {
    snprintf(out, (size_t)outSize, "%s_%d", base, i);
    if (!meshNameExists(ed, out)) {
      return;
    }
  }
}

static void
makeUniqueTextureName(const AssetEditor& ed, const char* base, char* out, int outSize)
{
  copyBounded(out, outSize, base);
  if (!textureNameExists(ed, out)) {
    return;
  }
  for (int i = 2; i < 1000; ++i) {
    snprintf(out, (size_t)outSize, "%s_%d", base, i);
    if (!textureNameExists(ed, out)) {
      return;
    }
  }
}

static bool
appendTextureCatalogEntry(AssetEditor& ed, const char* name, const char* file)
{
  if (name == NULL || name[0] == '\0' || file == NULL || file[0] == '\0' ||
      ed.textureCount >= data::ASSET_EDITOR_MAX_TEXTURES ||
      textureNameExists(ed, name)) {
    return false;
  }
  AssetTextureEntry& e = ed.textures[ed.textureCount++];
  initTextureEntry(e);
  copyBounded(e.name, (int)sizeof(e.name), name);
  copyBounded(e.file, (int)sizeof(e.file), file);
  return true;
}

static bool
codeNameExists(const AssetEditor& ed, const char* name)
{
  for (int i = 0; i < ed.codeCount; ++i) {
    if (strcmp(ed.codes[i].name, name) == 0) {
      return true;
    }
  }
  return false;
}

static bool
progNameExists(const AssetEditor& ed, const char* name)
{
  for (int i = 0; i < ed.progCount; ++i) {
    if (strcmp(ed.progs[i].name, name) == 0) {
      return true;
    }
  }
  return false;
}

static bool
shaderNameExists(const AssetEditor& ed, const char* name)
{
  for (int i = 0; i < ed.shaderCount; ++i) {
    if (strcmp(ed.shaders[i].name, name) == 0) {
      return true;
    }
  }
  return false;
}

static bool
materialNameExists(const AssetEditor& ed, const char* name)
{
  for (int i = 0; i < ed.materials.materialCount; ++i) {
    if (strcmp(ed.materials.materials[i].name, name) == 0) {
      return true;
    }
  }
  return false;
}

static void
makeUniqueMaterialName(const AssetEditor& ed, const char* base, char* out, int outSize)
{
  copyBounded(out, outSize, base);
  if (!materialNameExists(ed, out)) {
    return;
  }
  for (int i = 2; i < 1000; ++i) {
    snprintf(out, (size_t)outSize, "%s_%d", base, i);
    if (!materialNameExists(ed, out)) {
      return;
    }
  }
}

static bool
textureIsUsed(const AssetEditor& ed, const char* name)
{
  if (name == NULL || name[0] == '\0') {
    return false;
  }
  for (int i = 0; i < ed.materials.materialCount; ++i) {
    const MaterialDesc& mat = ed.materials.materials[i];
    for (int m = 0; m < mat.mapCount; ++m) {
      if (strcmp(mat.maps[m].path, name) == 0) {
        return true;
      }
    }
  }
  return false;
}

static bool
codeIsUsed(const AssetEditor& ed, const char* name)
{
  if (name == NULL || name[0] == '\0') {
    return false;
  }
  for (int i = 0; i < ed.progCount; ++i) {
    const AssetShaderProgEntry& pr = ed.progs[i];
    if (strcmp(pr.vertcode, name) == 0 || strcmp(pr.fragRender, name) == 0 ||
        strcmp(pr.fragShadow, name) == 0 || strcmp(pr.shadowVert, name) == 0) {
      return true;
    }
  }
  return false;
}

static bool
progIsUsed(const AssetEditor& ed, const char* name)
{
  if (name == NULL || name[0] == '\0') {
    return false;
  }
  for (int i = 0; i < ed.shaderCount; ++i) {
    if (strcmp(ed.shaders[i].renderprog, name) == 0 ||
        strcmp(ed.shaders[i].shadowprog, name) == 0 ||
        strcmp(ed.shaders[i].skinned_renderprog, name) == 0 ||
        strcmp(ed.shaders[i].skinned_shadowprog, name) == 0) {
      return true;
    }
  }
  return false;
}

static bool
shaderIsUsed(const AssetEditor& ed, const char* name)
{
  if (name == NULL || name[0] == '\0') {
    return false;
  }
  for (int i = 0; i < ed.materials.materialCount; ++i) {
    if (strcmp(ed.materials.materials[i].shader, name) == 0) {
      return true;
    }
  }
  return false;
}

static bool
drawDeleteUnused(bool imported, bool used)
{
  if (imported) {
    ImGui::TextDisabled("From preload; cannot delete.");
    return false;
  }
  if (used) {
    ImGui::TextDisabled("In use; cannot delete.");
    return false;
  }
  return ImGui::Button(ICON_DELETE " Delete");
}

static data::json::object*
drawinstConstr(data::json::object& drawinst)
{
  if (drawinst["*"].type() == data::json::value::TYPE_OBJECT) {
    return &drawinst["*"].unwrap<data::json::object>();
  }
  for (int i = 0; i < (int)drawinst.map().size(); ++i) {
    auto kv = drawinst.map().keyval(i);
    if (kv.second.type() == data::json::value::TYPE_OBJECT) {
      return &kv.second.unwrap<data::json::object>();
    }
  }
  return NULL;
}

static bool
meshRefMatchesName(const AssetEditor& ed,
                   const char* meshName,
                   const char* ref)
{
  if (meshName == NULL || meshName[0] == '\0' || ref == NULL || ref[0] == '\0') {
    return false;
  }
  char url[512];
  snprintf(url, (int)sizeof(url), "mesh/%s", meshName);
  if (strcmp(ref, url) == 0 || strcmp(ref, meshName) == 0) {
    return true;
  }
  for (int i = 0; i < ed.meshCount; ++i) {
    if (strcmp(ed.meshes[i].name, meshName) != 0) {
      continue;
    }
    if (strcmp(ref, ed.meshes[i].url) == 0) {
      return true;
    }
    if (ed.meshes[i].file[0] != '\0') {
      char resolved[512];
      resolveEntryFile(
        ed, ed.meshes[i].origin, ed.meshes[i].file, resolved, (int)sizeof(resolved));
      if (resolved[0] != '\0' && strcmp(ref, resolved) == 0) {
        return true;
      }
      if (strcmp(ref, ed.meshes[i].file) == 0) {
        return true;
      }
    }
  }
  return false;
}

static bool
jsonStringEqName(const char* jsonVal, const char* name)
{
  return name != NULL && name[0] != '\0' && jsonVal != NULL &&
         strcmp(jsonVal, name) == 0;
}

static bool
objectNodeUsesResource(const AssetEditor& ed,
                       int selKind,
                       const char* name,
                       data::json::object& node)
{
  if (name == NULL || name[0] == '\0') {
    return false;
  }

  if (selKind == ASSET_SEL_TEXTURE) {
    if (node["particle_emitter"].type() == data::json::value::TYPE_OBJECT) {
      data::json::object& pe =
        node["particle_emitter"].unwrap<data::json::object>();
      if (jsonStringEqName(jsonStrAt(pe, "texture"), name)) {
        return true;
      }
    }
    if (node["decal_spawner"].type() == data::json::value::TYPE_OBJECT) {
      data::json::object& ds = node["decal_spawner"].unwrap<data::json::object>();
      if (jsonStringEqName(jsonStrAt(ds, "texture"), name)) {
        return true;
      }
    }
    if (node["billboard"].type() == data::json::value::TYPE_OBJECT) {
      data::json::object& bb = node["billboard"].unwrap<data::json::object>();
      if (jsonStringEqName(jsonStrAt(bb, "texture"), name)) {
        return true;
      }
    }
  }

  if (node["drawinst"].type() != data::json::value::TYPE_OBJECT) {
    return false;
  }
  data::json::object* constr =
    drawinstConstr(node["drawinst"].unwrap<data::json::object>());
  if (constr == NULL) {
    return false;
  }

  if (selKind == ASSET_SEL_TEXTURE &&
      jsonStringEqName(jsonStrAt(*constr, "texture"), name)) {
    return true;
  }

  if (selKind == ASSET_SEL_MATERIAL &&
      (*constr)["materials"].type() == data::json::value::TYPE_ARRAY) {
    data::json::array& mats = (*constr)["materials"].unwrap<data::json::array>();
    for (int mi = 0; mi < mats.size(); ++mi) {
      if (mats[mi].type() != data::json::value::TYPE_STRING) {
        continue;
      }
      if (jsonStringEqName(mats[mi].unwrap<structs::string>().cstr(), name)) {
        return true;
      }
    }
  }

  if (selKind == ASSET_SEL_MESH &&
      (*constr)["type"].type() == data::json::value::TYPE_STRING &&
      (*constr)["type"].unwrap<structs::string>().equals_i("mesh") &&
      (*constr)["args"].type() == data::json::value::TYPE_ARRAY) {
    data::json::array& args = (*constr)["args"].unwrap<data::json::array>();
    if (args.size() > 0 && args[0].type() == data::json::value::TYPE_STRING) {
      if (ed.mesh_ref_matches_name( name, args[0].unwrap<structs::string>().cstr())) {
        return true;
      }
    }
  }

  return false;
}

static bool
documentUsesResourceFromFile(const AssetEditor& ed, int selKind, const char* name)
{
  if (ed.path[0] == '\0') {
    return false;
  }
  data::json::object* root = NULL;
  data::json::parse_file(ed.path, root);
  if (root == NULL || (*root)["objects"].type() != data::json::value::TYPE_ARRAY) {
    mSAFE_DELETE(root);
    return false;
  }
  data::json::array& objs = (*root)["objects"].unwrap<data::json::array>();
  for (int i = 0; i < objs.size(); ++i) {
    if (objs[i].type() != data::json::value::TYPE_OBJECT) {
      continue;
    }
    if (objectNodeUsesResource(
          ed, selKind, name, objs[i].unwrap<data::json::object>())) {
      mSAFE_DELETE(root);
      return true;
    }
  }
  mSAFE_DELETE(root);
  return false;
}

static bool
documentUsesResource(const AssetEditor& ed, int selKind, const char* name)
{
  if (ed.hooks.uses_resource != NULL) {
    return ed.hooks.uses_resource(selKind, name, ed.hooks.user);
  }
  return documentUsesResourceFromFile(ed, selKind, name);
}

static void
propagateInternalResourceRename(AssetEditor& ed,
                                int selKind,
                                const char* oldName,
                                const char* newName)
{
  if (oldName == NULL || oldName[0] == '\0' || newName == NULL ||
      newName[0] == '\0' || strcmp(oldName, newName) == 0) {
    return;
  }

  if (selKind == ASSET_SEL_CODE) {
    for (int i = 0; i < ed.progCount; ++i) {
      AssetShaderProgEntry& pr = ed.progs[i];
      if (strcmp(pr.vertcode, oldName) == 0) {
        copyBounded(pr.vertcode, (int)sizeof(pr.vertcode), newName);
      }
      if (strcmp(pr.fragRender, oldName) == 0) {
        copyBounded(pr.fragRender, (int)sizeof(pr.fragRender), newName);
      }
      if (strcmp(pr.fragShadow, oldName) == 0) {
        copyBounded(pr.fragShadow, (int)sizeof(pr.fragShadow), newName);
      }
      if (strcmp(pr.shadowVert, oldName) == 0) {
        copyBounded(pr.shadowVert, (int)sizeof(pr.shadowVert), newName);
      }
    }
  } else if (selKind == ASSET_SEL_PROG) {
    for (int i = 0; i < ed.shaderCount; ++i) {
      if (strcmp(ed.shaders[i].renderprog, oldName) == 0) {
        copyBounded(
          ed.shaders[i].renderprog, (int)sizeof(ed.shaders[i].renderprog), newName);
      }
      if (strcmp(ed.shaders[i].shadowprog, oldName) == 0) {
        copyBounded(
          ed.shaders[i].shadowprog, (int)sizeof(ed.shaders[i].shadowprog), newName);
      }
      if (strcmp(ed.shaders[i].skinned_renderprog, oldName) == 0) {
        copyBounded(ed.shaders[i].skinned_renderprog,
                    (int)sizeof(ed.shaders[i].skinned_renderprog),
                    newName);
      }
      if (strcmp(ed.shaders[i].skinned_shadowprog, oldName) == 0) {
        copyBounded(ed.shaders[i].skinned_shadowprog,
                    (int)sizeof(ed.shaders[i].skinned_shadowprog),
                    newName);
      }
    }
  } else if (selKind == ASSET_SEL_SHADER) {
    for (int i = 0; i < ed.materials.materialCount; ++i) {
      if (strcmp(ed.materials.materials[i].shader, oldName) == 0) {
        copyBounded(ed.materials.materials[i].shader,
                    (int)sizeof(ed.materials.materials[i].shader),
                    newName);
      }
    }
  } else if (selKind == ASSET_SEL_TEXTURE) {
    for (int i = 0; i < ed.materials.materialCount; ++i) {
      MaterialDesc& mat = ed.materials.materials[i];
      for (int m = 0; m < mat.mapCount; ++m) {
        if (strcmp(mat.maps[m].path, oldName) == 0) {
          copyBounded(mat.maps[m].path, (int)sizeof(mat.maps[m].path), newName);
        }
      }
    }
  }
}

static bool
renameResourceInDocumentFile(AssetEditor& ed,
                             int selKind,
                             const char* oldName,
                             const char* newName)
{
  if (ed.path[0] == '\0') {
    return false;
  }
  data::json::object* root = NULL;
  data::json::parse_file(ed.path, root);
  if (root == NULL || (*root)["objects"].type() != data::json::value::TYPE_ARRAY) {
    mSAFE_DELETE(root);
    return false;
  }
  data::json::array& objs = (*root)["objects"].unwrap<data::json::array>();
  bool changed = false;
  for (int i = 0; i < objs.size(); ++i) {
    if (objs[i].type() != data::json::value::TYPE_OBJECT) {
      continue;
    }
    data::json::object& node = objs[i].unwrap<data::json::object>();
    if (selKind == ASSET_SEL_TEXTURE) {
      if (node["particle_emitter"].type() == data::json::value::TYPE_OBJECT) {
        data::json::object& pe =
          node["particle_emitter"].unwrap<data::json::object>();
        if (jsonStringEqName(jsonStrAt(pe, "texture"), oldName)) {
          pe["texture"] = newName;
          changed = true;
        }
      }
      if (node["decal_spawner"].type() == data::json::value::TYPE_OBJECT) {
        data::json::object& ds =
          node["decal_spawner"].unwrap<data::json::object>();
        if (jsonStringEqName(jsonStrAt(ds, "texture"), oldName)) {
          ds["texture"] = newName;
          changed = true;
        }
      }
      if (node["billboard"].type() == data::json::value::TYPE_OBJECT) {
        data::json::object& bb = node["billboard"].unwrap<data::json::object>();
        if (jsonStringEqName(jsonStrAt(bb, "texture"), oldName)) {
          bb["texture"] = newName;
          changed = true;
        }
      }
    }
    if (node["drawinst"].type() == data::json::value::TYPE_OBJECT) {
      data::json::object* constr =
        drawinstConstr(node["drawinst"].unwrap<data::json::object>());
      if (constr != NULL) {
        if (selKind == ASSET_SEL_TEXTURE &&
            jsonStringEqName(jsonStrAt(*constr, "texture"), oldName)) {
          (*constr)["texture"] = newName;
          changed = true;
        }
        if (selKind == ASSET_SEL_MATERIAL &&
            constr->operator[]("materials").type() == data::json::value::TYPE_ARRAY) {
          data::json::array& mats =
            constr->operator[]("materials").unwrap<data::json::array>();
          for (int mi = 0; mi < mats.size(); ++mi) {
            if (mats[mi].type() != data::json::value::TYPE_STRING) {
              continue;
            }
            if (jsonStringEqName(mats[mi].unwrap<structs::string>().cstr(), oldName)) {
              mats[mi] = newName;
              changed = true;
            }
          }
        }
        if (selKind == ASSET_SEL_MESH &&
            constr->operator[]("type").type() == data::json::value::TYPE_STRING &&
            constr->operator[]("type").unwrap<structs::string>().equals_i("mesh") &&
            constr->operator[]("args").type() == data::json::value::TYPE_ARRAY) {
          data::json::array& args =
            constr->operator[]("args").unwrap<data::json::array>();
          if (args.size() > 0 && args[0].type() == data::json::value::TYPE_STRING) {
            const char* ref = args[0].unwrap<structs::string>().cstr();
            if (ed.mesh_ref_matches_name( oldName, ref)) {
              char url[512];
              snprintf(url, (int)sizeof(url), "mesh/%s", newName);
              args[0] = url;
              changed = true;
            }
          }
        }
      }
    }
  }
  if (changed) {
    writeJsonFile(ed.path, *root);
  }
  mSAFE_DELETE(root);
  return changed;
}

static void
propagateResourceRename(AssetEditor& ed,
                        int selKind,
                        const char* oldName,
                        const char* newName)
{
  propagateInternalResourceRename(ed, selKind, oldName, newName);
  if (ed.hooks.propagate_rename != NULL) {
    ed.hooks.propagate_rename(selKind, oldName, newName, ed.hooks.user);
  } else {
    renameResourceInDocumentFile(ed, selKind, oldName, newName);
  }
  ed.dirty = true;
}

static bool
resourceIsUsed(const AssetEditor& ed, int selKind, const char* name)
{
  if (name == NULL || name[0] == '\0') {
    return false;
  }
  switch (selKind) {
  case ASSET_SEL_TEXTURE:
    if (textureIsUsed(ed, name)) {
      return true;
    }
    break;
  case ASSET_SEL_CODE:
    if (codeIsUsed(ed, name)) {
      return true;
    }
    break;
  case ASSET_SEL_PROG:
    if (progIsUsed(ed, name)) {
      return true;
    }
    break;
  case ASSET_SEL_SHADER:
    if (shaderIsUsed(ed, name)) {
      return true;
    }
    break;
  case ASSET_SEL_MATERIAL:
    break;
  case ASSET_SEL_MESH:
    break;
  default:
    break;
  }
  return documentUsesResource(ed, selKind, name);
}

static bool
meshIsUsed(const AssetEditor& ed, const char* name)
{
  return ed.resource_is_used( ASSET_SEL_MESH, name);
}

static bool
materialIsUsed(const AssetEditor& ed, const char* name)
{
  return ed.resource_is_used( ASSET_SEL_MATERIAL, name);
}

static int sRenameTrackKind = ASSET_SEL_NONE;
static int sRenameTrackIndex = -1;
static char sRenamePrevName[128];

static void
trackRenameName(AssetEditor& ed, int selKind, int selIndex, const char* name)
{
  ed.track_rename_name(selKind, selIndex, name);
}


static void (*sOnMeshRenamed)(AssetEditor& ed) = NULL;

static void
meshRenameBridge(data::asset_document& doc)
{
  if (sOnMeshRenamed != NULL) {
    sOnMeshRenamed((AssetEditor&)doc);
  }
}

static void
applyRenameIfChanged(AssetEditor& ed,
                     int selKind,
                     const char* newName,
                     void (*onMeshRenamed)(AssetEditor& ed))
{
  sOnMeshRenamed = onMeshRenamed;
  ed.rename_resource(selKind, newName, onMeshRenamed != NULL ? meshRenameBridge : NULL);
  sOnMeshRenamed = NULL;
}

static void
syncMeshAfterRename(AssetEditor& ed)
{
  if (ed.selKind == ASSET_SEL_MESH && ed.selIndex >= 0 &&
      ed.selIndex < ed.meshCount) {
    syncMeshEntryUrl(ed, ed.meshes[ed.selIndex]);
  }
}

static void
itemLabel(char* out, int outSize, const char* name, const char* origin)
{
  const char* n = (name != NULL && name[0] != '\0') ? name : "(unnamed)";
  if (origin != NULL && origin[0] != '\0') {
    snprintf(out, (size_t)outSize, "%s  [%s]", n, fileLabel(origin));
  } else {
    copyBounded(out, outSize, n);
  }
}

static bool
strContainsI(const char* hay, const char* needle)
{
  if (needle == NULL || needle[0] == '\0') {
    return true;
  }
  if (hay == NULL || hay[0] == '\0') {
    return false;
  }
  for (const char* h = hay; *h != '\0'; ++h) {
    const char* hp = h;
    const char* np = needle;
    while (*hp != '\0' && *np != '\0') {
      char hc = *hp;
      char nc = *np;
      if (hc >= 'A' && hc <= 'Z') {
        hc = (char)(hc - 'A' + 'a');
      }
      if (nc >= 'A' && nc <= 'Z') {
        nc = (char)(nc - 'A' + 'a');
      }
      if (hc != nc) {
        break;
      }
      ++hp;
      ++np;
    }
    if (*np == '\0') {
      return true;
    }
  }
  return false;
}

static bool
assetEditorTextureLookup(const char* name,
                         char* fileOut,
                         int fileOutSize,
                         char* originOut,
                         int originOutSize,
                         void* user)
{
  if (name == NULL || name[0] == '\0' || user == NULL) {
    return false;
  }
  const AssetEditor& ed = *(const AssetEditor*)user;
  for (int i = 0; i < ed.textureCount; ++i) {
    if (strcmp(ed.textures[i].name, name) != 0) {
      continue;
    }
    copyBounded(fileOut, fileOutSize, ed.textures[i].file);
    if (originOut != NULL && originOutSize > 0) {
      copyBounded(originOut, originOutSize, ed.textures[i].origin);
    }
    return fileOut[0] != '\0';
  }
  return false;
}

static void
drawTreeSplitter(AssetEditor& ed)
{
  ImGui::SameLine(0.0f, 0.0f);
  ImGui::Button("##tree_split", ImVec2(4.0f, -1.0f));
  if (ImGui::IsItemActive()) {
    ed.treeWidth += ImGui::GetIO().MouseDelta.x;
    if (ed.treeWidth < 120.0f) {
      ed.treeWidth = 120.0f;
    } else if (ed.treeWidth > 640.0f) {
      ed.treeWidth = 640.0f;
    }
  }
  if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
  }
}

static bool
passFilter(const AssetEditor& ed, const char* a, const char* b = NULL)
{
  if (ed.filter[0] == '\0') {
    return true;
  }
  return strContainsI(a, ed.filter) || strContainsI(b, ed.filter);
}

static bool
isSystemOrigin(const AssetEditor& ed, const char* origin)
{
  if (origin == NULL || origin[0] == '\0') {
    return false;
  }
  for (int i = 0; i < ed.preloadCount; ++i) {
    if (!ed.preloads[i].implicit) {
      continue;
    }
    if (pathEq(ed.preloads[i].path, origin) ||
        pathEq(fileLabel(ed.preloads[i].path), fileLabel(origin))) {
      return true;
    }
  }
  return strContainsI(fileLabel(origin), "bootstrap");
}

static void
ingestObject(AssetEditor& ed, data::json::object& root, const char* origin)
{
  if (root["textures"].type() == data::json::value::TYPE_ARRAY) {
    data::json::array& arr = root["textures"].unwrap<data::json::array>();
    for (int i = 0; i < arr.size() && ed.textureCount < data::ASSET_EDITOR_MAX_TEXTURES;
         ++i) {
      if (arr[i].type() != data::json::value::TYPE_OBJECT) {
        continue;
      }
      data::json::object& o = arr[i].unwrap<data::json::object>();
      const char* name = jsonStrAt(o, "name");
      if (name[0] == '\0' || textureNameExists(ed, name)) {
        continue;
      }
      AssetTextureEntry& e = ed.textures[ed.textureCount];
      initTextureEntry(e);
      readStringField(o, "name", e.name, (int)sizeof(e.name));
      readStringField(o, "file", e.file, (int)sizeof(e.file));
      copyBounded(e.origin, (int)sizeof(e.origin), origin);
      readTextureExtras(e, o);
      ++ed.textureCount;
    }
  }

  if (root["shadercodes"].type() == data::json::value::TYPE_ARRAY) {
    data::json::array& arr = root["shadercodes"].unwrap<data::json::array>();
    for (int i = 0; i < arr.size() && ed.codeCount < data::ASSET_EDITOR_MAX_CODES; ++i) {
      if (arr[i].type() != data::json::value::TYPE_OBJECT) {
        continue;
      }
      data::json::object& o = arr[i].unwrap<data::json::object>();
      const char* name = jsonStrAt(o, "name");
      if (name[0] == '\0' || codeNameExists(ed, name)) {
        continue;
      }
      AssetShaderCodeEntry& e = ed.codes[ed.codeCount];
      initCodeEntry(e);
      readStringField(o, "name", e.name, (int)sizeof(e.name));
      readStringField(o, "file", e.file, (int)sizeof(e.file));
      readStringField(o, "type", e.type, (int)sizeof(e.type));
      readCodeExtras(e, o);
      copyBounded(e.origin, (int)sizeof(e.origin), origin);
      ++ed.codeCount;
    }
  }

  if (root["shaderprograms"].type() == data::json::value::TYPE_ARRAY) {
    data::json::array& arr = root["shaderprograms"].unwrap<data::json::array>();
    for (int i = 0; i < arr.size() && ed.progCount < data::ASSET_EDITOR_MAX_PROGS; ++i) {
      if (arr[i].type() != data::json::value::TYPE_OBJECT) {
        continue;
      }
      data::json::object& o = arr[i].unwrap<data::json::object>();
      const char* name = jsonStrAt(o, "name");
      if (name[0] == '\0' || progNameExists(ed, name)) {
        continue;
      }
      AssetShaderProgEntry& e = ed.progs[ed.progCount];
      memset(&e, 0, sizeof(e));
      readStringField(o, "name", e.name, (int)sizeof(e.name));
      readStringField(o, "vertcode", e.vertcode, (int)sizeof(e.vertcode));
      readStringField(o, "shadowvertcode", e.shadowVert, (int)sizeof(e.shadowVert));
      if (o["fragcode"].type() == data::json::value::TYPE_OBJECT) {
        data::json::object& fc = o["fragcode"].unwrap<data::json::object>();
        readStringField(fc, "render", e.fragRender, (int)sizeof(e.fragRender));
        readStringField(fc, "shadow", e.fragShadow, (int)sizeof(e.fragShadow));
      } else {
        readStringField(o, "fragcode", e.fragRender, (int)sizeof(e.fragRender));
      }
      copyBounded(e.origin, (int)sizeof(e.origin), origin);
      ++ed.progCount;
    }
  }

  if (root["shaders"].type() == data::json::value::TYPE_ARRAY) {
    data::json::array& arr = root["shaders"].unwrap<data::json::array>();
    for (int i = 0; i < arr.size() && ed.shaderCount < data::ASSET_EDITOR_MAX_SHADERS;
         ++i) {
      if (arr[i].type() != data::json::value::TYPE_OBJECT) {
        continue;
      }
      data::json::object& o = arr[i].unwrap<data::json::object>();
      const char* name = jsonStrAt(o, "name");
      if (name[0] == '\0' || shaderNameExists(ed, name)) {
        continue;
      }
      AssetShaderEntry& e = ed.shaders[ed.shaderCount];
      memset(&e, 0, sizeof(e));
      readStringField(o, "name", e.name, (int)sizeof(e.name));
      readStringField(o, "renderprog", e.renderprog, (int)sizeof(e.renderprog));
      readStringField(o, "shadowprog", e.shadowprog, (int)sizeof(e.shadowprog));
      readStringField(o,
                      "skinned_renderprog",
                      e.skinned_renderprog,
                      (int)sizeof(e.skinned_renderprog));
      readStringField(o,
                      "skinned_shadowprog",
                      e.skinned_shadowprog,
                      (int)sizeof(e.skinned_shadowprog));
      copyBounded(e.origin, (int)sizeof(e.origin), origin);
      e.internal = e.name[0] == '_' && e.name[1] == '_';
      if (o["internal"].type() == data::json::value::TYPE_NUMBER) {
        e.internal = o["internal"].unwrap<double>() > 0.0;
      } else if (o["internal"].type() == data::json::value::TYPE_BOOLEAN) {
        e.internal = o["internal"].unwrap<bool>();
      }
      ++ed.shaderCount;
    }
  }

  if (root["materials"].type() == data::json::value::TYPE_ARRAY) {
    data::json::array& arr = root["materials"].unwrap<data::json::array>();
    for (int i = 0; i < arr.size(); ++i) {
      if (arr[i].type() != data::json::value::TYPE_OBJECT) {
        continue;
      }
      data::json::object& o = arr[i].unwrap<data::json::object>();
      const char* name = jsonStrAt(o, "name");
      if (name[0] == '\0' || materialNameExists(ed, name)) {
        continue;
      }
      materialEditorAppendFromObject(ed.materials, o, origin);
    }
  }

  if (root["meshes"].type() == data::json::value::TYPE_ARRAY) {
    data::json::array& arr = root["meshes"].unwrap<data::json::array>();
    for (int i = 0; i < arr.size() && ed.meshCount < data::ASSET_EDITOR_MAX_MESHES; ++i) {
      if (arr[i].type() != data::json::value::TYPE_OBJECT) {
        continue;
      }
      data::json::object& o = arr[i].unwrap<data::json::object>();
      const char* name = jsonStrAt(o, "name");
      const char* file = jsonStrAt(o, "file");
      if (name[0] == '\0' || file[0] == '\0' || meshNameExists(ed, name)) {
        continue;
      }
      char url[512];
      snprintf(url, (int)sizeof(url), "mesh/%s", name);
      appendMeshEntry(ed, name, url, file, origin);
    }
  }
}

static void
ingestFileRecursive(AssetEditor& ed,
                    const char* path,
                    structs::list<structs::string>& visited)
{
  if (path == NULL || path[0] == '\0' || !platf::fileExists(path)) {
    return;
  }
  const structs::string pathStr(path);
  if (visited.find(pathStr) != visited.end()) {
    return;
  }
  visited.push_back(pathStr);

  data::json::object* root = NULL;
  data::json::parse_file(path, root);
  if (root == NULL) {
    return;
  }

  ingestObject(ed, *root, path);

  data::json::array* arr = NULL;
  if ((*root)["preloads"].type() == data::json::value::TYPE_ARRAY) {
    arr = &(*root)["preloads"].unwrap<data::json::array>();
  } else if ((*root)["includes"].type() == data::json::value::TYPE_ARRAY) {
    arr = &(*root)["includes"].unwrap<data::json::array>();
  }
  char dir[512];
  parentDir(path, dir, (int)sizeof(dir));
  if (arr != NULL) {
    for (int i = 0; i < arr->size(); ++i) {
      if ((*arr)[i].type() != data::json::value::TYPE_STRING) {
        continue;
      }
      char resolved[512];
      joinPath(resolved,
               (int)sizeof(resolved),
               dir,
               (*arr)[i].unwrap<structs::string>().cstr());
      ingestFileRecursive(ed, resolved, visited);
    }
  }
  mSAFE_DELETE(root);
}

static void
stripImported(AssetEditor& ed)
{
  int w = 0;
  for (int i = 0; i < ed.textureCount; ++i) {
    if (ed.textures[i].origin[0] == '\0') {
      if (w != i) {
        ed.textures[w] = ed.textures[i];
      }
      ++w;
    }
  }
  ed.textureCount = w;
  w = 0;
  for (int i = 0; i < ed.meshCount; ++i) {
    if (ed.meshes[i].origin[0] == '\0') {
      if (w != i) {
        ed.meshes[w] = ed.meshes[i];
      }
      ++w;
    }
  }
  ed.meshCount = w;
  w = 0;
  for (int i = 0; i < ed.codeCount; ++i) {
    if (ed.codes[i].origin[0] == '\0') {
      if (w != i) {
        ed.codes[w] = ed.codes[i];
      }
      ++w;
    }
  }
  ed.codeCount = w;
  w = 0;
  for (int i = 0; i < ed.progCount; ++i) {
    if (ed.progs[i].origin[0] == '\0') {
      if (w != i) {
        ed.progs[w] = ed.progs[i];
      }
      ++w;
    }
  }
  ed.progCount = w;
  w = 0;
  for (int i = 0; i < ed.shaderCount; ++i) {
    if (ed.shaders[i].origin[0] == '\0') {
      if (w != i) {
        ed.shaders[w] = ed.shaders[i];
      }
      ++w;
    }
  }
  ed.shaderCount = w;
  for (int i = ed.materials.materialCount - 1; i >= 0; --i) {
    if (ed.materials.materials[i].origin[0] != '\0') {
      materialEditorRemoveAt(ed.materials, i);
    }
  }
}

static void
refreshImported(AssetEditor& ed)
{
  stripImported(ed);
  structs::list<structs::string> visited;
  if (ed.path[0] != '\0') {
    visited.push_back(structs::string(ed.path));
  }
  for (int i = 0; i < ed.preloadCount; ++i) {
    char resolved[512];
    resolveDocPath(ed, ed.preloads[i].path, resolved, (int)sizeof(resolved));
    ingestFileRecursive(
      ed, platf::fileExists(resolved) ? resolved : ed.preloads[i].path, visited);
  }
}

static void
appendImplicitPreload(AssetEditor& ed, const char* path)
{
  if (path == NULL || path[0] == '\0' ||
      ed.preloadCount >= data::ASSET_EDITOR_MAX_PRELOADS) {
    return;
  }
  if (!platf::fileExists(path)) {
    return;
  }
  if (ed.path[0] != '\0' && pathEq(ed.path, path)) {
    return;
  }
  if (assetEditorHasPreload(ed, path)) {
    return;
  }
  AssetPreloadEntry& e = ed.preloads[ed.preloadCount];
  memset(&e, 0, sizeof(e));
  copyBounded(e.path, (int)sizeof(e.path), path);
  e.implicit = true;
  ++ed.preloadCount;
}

static void
dropSelfImplicitPreloads(AssetEditor& ed)
{
  if (ed.path[0] == '\0') {
    return;
  }
  int w = 0;
  for (int i = 0; i < ed.preloadCount; ++i) {
    if (ed.preloads[i].implicit && pathEq(ed.preloads[i].path, ed.path)) {
      continue;
    }
    if (w != i) {
      ed.preloads[w] = ed.preloads[i];
    }
    ++w;
  }
  ed.preloadCount = w;
}

static void
appendBootstrapPreloads(AssetEditor& ed)
{
  char resolved[512];
  if (global_settings == NULL) {
    return;
  }
  joinPath(resolved,
           (int)sizeof(resolved),
           global_settings->data_dir.cstr(),
           "engine_bootstrap_assets.json");
  appendImplicitPreload(ed, resolved);
  const structs::string& bootstrap = global_settings->bootstrap_assets;
  if (bootstrap != NULL_STR && bootstrap.getLength() > 0) {
    if (platf::fileExists(bootstrap.cstr())) {
      appendImplicitPreload(ed, bootstrap.cstr());
    } else {
      joinPath(resolved,
               (int)sizeof(resolved),
               global_settings->data_dir.cstr(),
               bootstrap.cstr());
      appendImplicitPreload(ed, resolved);
    }
  }
}

static bool
nameCombo(const char* label,
          char* value,
          int valueSize,
          const char** names,
          int count)
{
  bool changed = false;
  const char* preview = value[0] != '\0' ? value : "(none)";
  if (ImGui::BeginCombo(label, preview)) {
    if (ImGui::Selectable("(none)", value[0] == '\0')) {
      value[0] = '\0';
      changed = true;
    }
    for (int i = 0; i < count; ++i) {
      if (names[i] == NULL || names[i][0] == '\0') {
        continue;
      }
      const bool sel = strcmp(value, names[i]) == 0;
      if (ImGui::Selectable(names[i], sel)) {
        copyBounded(value, valueSize, names[i]);
        changed = true;
      }
    }
    ImGui::EndCombo();
  }
  return changed;
}

static void
collectCodeNames(const AssetEditor& ed, const char** names, int& count, int max)
{
  count = 0;
  for (int i = 0; i < ed.codeCount && count < max; ++i) {
    names[count++] = ed.codes[i].name;
  }
}

static void
collectProgNames(const AssetEditor& ed, const char** names, int& count, int max)
{
  count = 0;
  for (int i = 0; i < ed.progCount && count < max; ++i) {
    names[count++] = ed.progs[i].name;
  }
}

static void
collectShaderNames(const AssetEditor& ed, const char** names, int& count, int max)
{
  count = 0;
  for (int i = 0; i < ed.shaderCount && count < max; ++i) {
    if (ed.shaders[i].internal) {
      continue;
    }
    names[count++] = ed.shaders[i].name;
  }
}

static bool
drawTree(AssetEditor& ed)
{
  bool changed = false;
  ImGui::SetNextItemWidth(-1.0f);
  ImGui::InputTextWithHint("##asset_filter", ICON_SEARCH " Filter", ed.filter,
                           sizeof(ed.filter));
  ImGui::Checkbox("Hide system assets", &ed.hideSystem);
  if (ImGui::TreeNodeEx(ICON_LIST " Preloads", ImGuiTreeNodeFlags_DefaultOpen)) {
    for (int i = 0; i < ed.preloadCount; ++i) {
      if (ed.hideSystem && ed.preloads[i].implicit) {
        continue;
      }
      if (!passFilter(ed, ed.preloads[i].path, fileLabel(ed.preloads[i].path))) {
        continue;
      }
      ImGui::PushID(i);
      const bool sel =
        ed.selKind == ASSET_SEL_PRELOAD && ed.selIndex == i;
      char label[256];
      if (ed.preloads[i].implicit) {
        snprintf(label,
                 sizeof(label),
                 "%s  [bootstrap]",
                 fileLabel(ed.preloads[i].path));
      } else if (ed.path[0] != '\0') {
        char rel[512];
        pathToStoredImpl(&ed,
                         ed.path,
                         ed.browseDir,
                         NULL,
                         ed.preloads[i].path,
                         rel,
                         (int)sizeof(rel));
        copyBounded(label, (int)sizeof(label), rel[0] != '\0' ? rel : ed.preloads[i].path);
      } else {
        copyBounded(label, (int)sizeof(label), fileLabel(ed.preloads[i].path));
      }
      if (ImGui::Selectable(label, sel)) {
        ed.selKind = ASSET_SEL_PRELOAD;
        ed.selIndex = i;
      }
      ImGui::PopID();
    }
    ImGui::TreePop();
  }
  if (ImGui::TreeNodeEx(ICON_TEXTURE " Textures", ImGuiTreeNodeFlags_DefaultOpen)) {
    for (int i = 0; i < ed.textureCount; ++i) {
      if (ed.hideSystem && isSystemOrigin(ed, ed.textures[i].origin)) {
        continue;
      }
      if (!passFilter(ed, ed.textures[i].name, ed.textures[i].file) &&
          !passFilter(ed, ed.textures[i].origin, fileLabel(ed.textures[i].origin))) {
        continue;
      }
      ImGui::PushID(1000 + i);
      const bool sel =
        ed.selKind == ASSET_SEL_TEXTURE && ed.selIndex == i;
      char label[256];
      formatResourceLabelImpl(ed,
                              ed.textures[i].name,
                              ed.textures[i].origin,
                              ed.textures[i].file,
                              label,
                              (int)sizeof(label));
      if (ImGui::Selectable(label, sel)) {
        ed.selKind = ASSET_SEL_TEXTURE;
        ed.selIndex = i;
      }
      ImGui::PopID();
    }
    ImGui::TreePop();
  }
  if (ImGui::TreeNodeEx(ICON_MESH " Meshes", ImGuiTreeNodeFlags_DefaultOpen)) {
    for (int i = 0; i < ed.meshCount; ++i) {
      if (ed.hideSystem && isSystemOrigin(ed, ed.meshes[i].origin)) {
        continue;
      }
      if (!passFilter(ed, ed.meshes[i].name, ed.meshes[i].url) &&
          !passFilter(ed, ed.meshes[i].origin, fileLabel(ed.meshes[i].origin))) {
        continue;
      }
      ImGui::PushID(5000 + i);
      const bool sel = ed.selKind == ASSET_SEL_MESH && ed.selIndex == i;
      char label[256];
      const char* pathHint =
        ed.meshes[i].file[0] != '\0' ? ed.meshes[i].file : ed.meshes[i].url;
      formatResourceLabelImpl(ed,
                              ed.meshes[i].name,
                              ed.meshes[i].origin,
                              pathHint,
                              label,
                              (int)sizeof(label));
      if (ImGui::Selectable(label, sel)) {
        ed.selKind = ASSET_SEL_MESH;
        ed.selIndex = i;
      }
      ImGui::PopID();
    }
    ImGui::TreePop();
  }
  if (ImGui::TreeNodeEx(ICON_CODE " Shader codes", ImGuiTreeNodeFlags_DefaultOpen)) {
    for (int i = 0; i < ed.codeCount; ++i) {
      if (ed.hideSystem && isSystemOrigin(ed, ed.codes[i].origin)) {
        continue;
      }
      if (!passFilter(ed, ed.codes[i].name, ed.codes[i].file) &&
          !passFilter(ed, ed.codes[i].origin, fileLabel(ed.codes[i].origin))) {
        continue;
      }
      ImGui::PushID(2000 + i);
      const bool sel = ed.selKind == ASSET_SEL_CODE && ed.selIndex == i;
      char label[256];
      formatResourceLabelImpl(ed,
                              ed.codes[i].name,
                              ed.codes[i].origin,
                              ed.codes[i].file,
                              label,
                              (int)sizeof(label));
      if (ImGui::Selectable(label, sel)) {
        ed.selKind = ASSET_SEL_CODE;
        ed.selIndex = i;
      }
      ImGui::PopID();
    }
    ImGui::TreePop();
  }
  if (ImGui::TreeNodeEx(ICON_PROGRAM " Shader programs", ImGuiTreeNodeFlags_DefaultOpen)) {
    for (int i = 0; i < ed.progCount; ++i) {
      if (ed.hideSystem && isSystemOrigin(ed, ed.progs[i].origin)) {
        continue;
      }
      if (!passFilter(ed, ed.progs[i].name, ed.progs[i].origin) &&
          !passFilter(ed, fileLabel(ed.progs[i].origin), NULL)) {
        continue;
      }
      ImGui::PushID(3000 + i);
      const bool sel = ed.selKind == ASSET_SEL_PROG && ed.selIndex == i;
      char label[256];
      itemLabel(label, (int)sizeof(label), ed.progs[i].name, ed.progs[i].origin);
      if (ImGui::Selectable(label, sel)) {
        ed.selKind = ASSET_SEL_PROG;
        ed.selIndex = i;
      }
      ImGui::PopID();
    }
    ImGui::TreePop();
  }
  if (ImGui::TreeNodeEx(ICON_SHADER " Shaders", ImGuiTreeNodeFlags_DefaultOpen)) {
    for (int i = 0; i < ed.shaderCount; ++i) {
      if (ed.hideSystem &&
          (ed.shaders[i].internal || isSystemOrigin(ed, ed.shaders[i].origin))) {
        continue;
      }
      if (!passFilter(ed, ed.shaders[i].name, ed.shaders[i].origin) &&
          !passFilter(ed, fileLabel(ed.shaders[i].origin), NULL)) {
        continue;
      }
      ImGui::PushID(4000 + i);
      const bool sel = ed.selKind == ASSET_SEL_SHADER && ed.selIndex == i;
      char label[256];
      itemLabel(label, (int)sizeof(label), ed.shaders[i].name, ed.shaders[i].origin);
      if (ed.shaders[i].internal) {
        strncat(label, " [internal]", sizeof(label) - strlen(label) - 1);
      }
      if (ImGui::Selectable(label, sel)) {
        ed.selKind = ASSET_SEL_SHADER;
        ed.selIndex = i;
      }
      ImGui::PopID();
    }
    ImGui::TreePop();
  }
  if (ImGui::TreeNodeEx(ICON_MATERIAL " Materials", ImGuiTreeNodeFlags_DefaultOpen)) {
    for (int i = 0; i < ed.materials.materialCount; ++i) {
      if (ed.hideSystem &&
          isSystemOrigin(ed, ed.materials.materials[i].origin)) {
        continue;
      }
      if (!passFilter(ed, ed.materials.materials[i].name,
                      ed.materials.materials[i].origin) &&
          !passFilter(ed, fileLabel(ed.materials.materials[i].origin), NULL)) {
        continue;
      }
      ImGui::PushID(5000 + i);
      const bool sel =
        ed.selKind == ASSET_SEL_MATERIAL && ed.selIndex == i;
      char label[256];
      itemLabel(label,
                (int)sizeof(label),
                ed.materials.materials[i].name,
                ed.materials.materials[i].origin);
      if (ImGui::Selectable(label, sel)) {
        ed.selKind = ASSET_SEL_MATERIAL;
        ed.selIndex = i;
        ed.materials.selected = i;
      }
      ImGui::PopID();
    }
    ImGui::TreePop();
  }
  return changed;
}

static bool
drawMaterialSelector(AssetEditor& ed,
                     const char* label,
                     const char* currentName,
                     bool allowNone,
                     char* outName,
                     int outNameSize);

// The material of each part of a mesh. "(none)" is the one with the name the part
// has in the file.
static bool
drawMeshPartMaterials(AssetEditor& ed, AssetMeshEntry& e)
{
  const data::m3d_loader::mesh_metadata* meta =
    game_instance != NULL && game_instance->assets != NULL
      ? game_instance->assets->find_mesh_m3d_metadata(e.name)
      : NULL;
  if (meta == NULL || meta->materials.size() == 0) {
    return false;
  }
  ImGui::Separator();
  ImGui::TextUnformatted("Materials of the parts");
  bool changed = false;
  for (int pi = 0; pi < (int)meta->materials.size() &&
                   pi < data::ASSET_EDITOR_MAX_MESH_PARTS;
       ++pi) {
    ImGui::PushID(pi);
    const structs::string& inFile = meta->materials[pi].name;
    char picked[128];
    if (drawMaterialSelector(ed,
                             inFile.is_empty() ? "part" : inFile.cstr(),
                             e.materials[pi],
                             true,
                             picked,
                             (int)sizeof(picked))) {
      copyBounded(e.materials[pi], (int)sizeof(e.materials[pi]), picked);
      changed = true;
    }
    ImGui::PopID();
  }
  return changed;
}

static bool
drawInspector(AssetEditor& ed)
{
  bool changed = false;
  if (ed.selKind == ASSET_SEL_PRELOAD && ed.selIndex >= 0 &&
      ed.selIndex < ed.preloadCount) {
    AssetPreloadEntry& e = ed.preloads[ed.selIndex];
    ImGui::TextUnformatted("Preload");
    if (e.implicit) {
      ImGui::TextDisabled("Bootstrap (always loaded)");
      ImGui::TextWrapped("%s", e.path);
    } else {
      if (ImGui::InputText("Path", e.path, sizeof(e.path))) {
        changed = true;
      }
      if (ed.path[0] != '\0' && e.path[0] != '\0') {
        char rel[512];
        pathToStoredImpl(
          &ed, ed.path, ed.browseDir, NULL, e.path, rel, (int)sizeof(rel));
        ImGui::TextDisabled("Stored: %s", rel);
      }
      if (ImGui::Button(ICON_SEARCH " Browse")) {
        openBrowser(ed, 3, ".json,.og", "Preload file");
      }
      ImGui::SameLine();
      if (ImGui::Button(ICON_DELETE " Delete")) {
        for (int i = ed.selIndex; i < ed.preloadCount - 1; ++i) {
          ed.preloads[i] = ed.preloads[i + 1];
        }
        --ed.preloadCount;
        ed.selKind = ASSET_SEL_NONE;
        refreshImported(ed);
        changed = true;
      }
    }
  } else if (ed.selKind == ASSET_SEL_TEXTURE && ed.selIndex >= 0 &&
             ed.selIndex < ed.textureCount) {
    AssetTextureEntry& e = ed.textures[ed.selIndex];
    const bool imported = e.origin[0] != '\0';
    ImGui::TextUnformatted("Texture");
    ImGui::Checkbox("Show unused", &ed.showUnused);
    if (imported) {
      ImGui::TextDisabled("From %s", fileLabel(e.origin));
      ImGui::Text("Name: %s", e.name);
      ImGui::Text("File: %s", e.file);
      if (e.nframes > 1 || e.ncols > 0) {
        ImGui::Text("Frames: %d  Columns: %d", e.nframes, e.ncols);
      }
      drawTextureExtras(e, false);
    } else {
      trackRenameName(ed, ASSET_SEL_TEXTURE, ed.selIndex, e.name);
      if (ImGui::InputText("Name", e.name, sizeof(e.name))) {
        applyRenameIfChanged(ed, ASSET_SEL_TEXTURE, e.name, NULL);
        changed = true;
      }
      if (ImGui::InputText("File", e.file, sizeof(e.file))) {
        changed = true;
      }
      if (ed.path[0] != '\0' && e.file[0] != '\0') {
        char rel[512];
        pathToStoredImpl(
          &ed, ed.path, ed.browseDir, e.origin, e.file, rel, (int)sizeof(rel));
        ImGui::TextDisabled("Stored: %s", rel);
      }
      if (ImGui::Button(ICON_SEARCH " Browse")) {
        openBrowser(ed, 4, ".png,.jpg,.jpeg,.tga,.bmp", "Texture file");
      }
      if (ed.showUnused || e.nframes > 1 || e.ncols > 0) {
        if (ImGui::DragInt("Frames", &e.nframes, 1.0f, 1, 256)) {
          changed = true;
        }
        if (ImGui::DragInt("Columns", &e.ncols, 1.0f, 0, 256)) {
          changed = true;
        }
      }
      if (drawTextureExtras(e, true)) {
        changed = true;
      }
      if (drawDeleteUnused(false, ed.resource_is_used( ASSET_SEL_TEXTURE, e.name))) {
        for (int i = ed.selIndex; i < ed.textureCount - 1; ++i) {
          ed.textures[i] = ed.textures[i + 1];
        }
        --ed.textureCount;
        ed.selKind = ASSET_SEL_NONE;
        changed = true;
      }
    }
    if (e.file[0] != '\0') {
      char resolved[512];
      resolveEntryFile(ed, e.origin, e.file, resolved, (int)sizeof(resolved));
      ::gl::texture* gltex = previewTexture2D(resolved, e.name);
      if (gltex != NULL) {
        drawImagePreview(gltex, e.crop);
      } else {
        ImGui::TextDisabled("Preview unavailable: %s", resolved);
      }
    }
  } else if (ed.selKind == ASSET_SEL_MESH && ed.selIndex >= 0 &&
             ed.selIndex < ed.meshCount) {
    AssetMeshEntry& e = ed.meshes[ed.selIndex];
    const bool imported = e.origin[0] != '\0';
    ImGui::TextUnformatted("Mesh");
    if (imported) {
      ImGui::TextDisabled("From %s", fileLabel(e.origin));
      ImGui::Text("Name: %s", e.name);
      ImGui::Text("Resource: %s", e.url);
    } else {
      trackRenameName(ed, ASSET_SEL_MESH, ed.selIndex, e.name);
      if (ImGui::InputText("Name", e.name, sizeof(e.name))) {
        applyRenameIfChanged(ed, ASSET_SEL_MESH, e.name, syncMeshAfterRename);
        changed = true;
      }
      if (ImGui::InputText("File", e.file, sizeof(e.file))) {
        changed = true;
      }
      if (ImGui::Checkbox("Fix up axis", &e.fix_up_axis)) {
        changed = true;
      }
      ImGui::Text("Resource: %s", e.url);
      if (ed.path[0] != '\0' && e.file[0] != '\0') {
        char rel[512];
        pathToStoredImpl(
          &ed, ed.path, ed.browseDir, e.origin, e.file, rel, (int)sizeof(rel));
        ImGui::TextDisabled("Stored: %s", rel);
      }
      if (ImGui::Button(ICON_SEARCH " Browse")) {
        openBrowser(ed, 6, ".m3d", "Mesh file");
      }
      if (drawMeshPartMaterials(ed, e)) {
        changed = true;
      }
      if (drawDeleteUnused(false, meshIsUsed(ed, e.name))) {
        for (int i = ed.selIndex; i < ed.meshCount - 1; ++i) {
          ed.meshes[i] = ed.meshes[i + 1];
        }
        --ed.meshCount;
        ed.selKind = ASSET_SEL_NONE;
        changed = true;
      }
    }
  } else if (ed.selKind == ASSET_SEL_CODE && ed.selIndex >= 0 &&
             ed.selIndex < ed.codeCount) {
    AssetShaderCodeEntry& e = ed.codes[ed.selIndex];
    const bool imported = e.origin[0] != '\0';
    ImGui::TextUnformatted("Shader code");
    if (imported) {
      ImGui::TextDisabled("From %s", fileLabel(e.origin));
      ImGui::Text("Name: %s", e.name);
      ImGui::Text("File: %s", e.file);
      ImGui::Text("Type: %s", e.type);
      ImGui::Text("Instanced: %s", e.instancedRendering ? "yes" : "no");
      drawCodeDefines(e, false);
    } else {
      trackRenameName(ed, ASSET_SEL_CODE, ed.selIndex, e.name);
      if (ImGui::InputText("Name", e.name, sizeof(e.name))) {
        applyRenameIfChanged(ed, ASSET_SEL_CODE, e.name, NULL);
        changed = true;
      }
      if (ImGui::InputText("File", e.file, sizeof(e.file))) {
        changed = true;
      }
      if (ed.path[0] != '\0' && e.file[0] != '\0') {
        char rel[512];
        pathToStoredImpl(
          &ed, ed.path, ed.browseDir, e.origin, e.file, rel, (int)sizeof(rel));
        ImGui::TextDisabled("Stored: %s", rel);
      }
      ImGui::SameLine();
      if (ImGui::Button(ICON_SEARCH " Browse")) {
        openBrowser(ed, 5, ".vert,.frag,.glsl", "Shader file");
      }
      const char* types[] = {"vert", "frag"};
      int typeIdx = strcmp(e.type, "vert") == 0 ? 0 : 1;
      if (ImGui::Combo("Type", &typeIdx, types, 2)) {
        copyBounded(e.type, (int)sizeof(e.type), types[typeIdx]);
        changed = true;
      }
      if (ImGui::Checkbox("Instanced rendering", &e.instancedRendering)) {
        changed = true;
      }
      if (drawCodeDefines(e, true)) {
        changed = true;
      }
      if (drawDeleteUnused(false, ed.resource_is_used( ASSET_SEL_CODE, e.name))) {
        for (int i = ed.selIndex; i < ed.codeCount - 1; ++i) {
          ed.codes[i] = ed.codes[i + 1];
        }
        --ed.codeCount;
        ed.selKind = ASSET_SEL_NONE;
        changed = true;
      }
    }
    drawShaderSourcePreview(ed, e);
  } else if (ed.selKind == ASSET_SEL_PROG && ed.selIndex >= 0 &&
             ed.selIndex < ed.progCount) {
    AssetShaderProgEntry& e = ed.progs[ed.selIndex];
    const bool imported = e.origin[0] != '\0';
    ImGui::TextUnformatted("Shader program");
    ImGui::Checkbox("Show unused", &ed.showUnused);
    if (imported) {
      ImGui::TextDisabled("From %s", fileLabel(e.origin));
      ImGui::Text("Name: %s", e.name);
      ImGui::Text("Vertex: %s", e.vertcode);
      ImGui::Text("Frag render: %s", e.fragRender);
      if (ed.showUnused || e.fragShadow[0] != '\0') {
        ImGui::Text("Frag shadow: %s", e.fragShadow);
      }
      if (ed.showUnused || e.shadowVert[0] != '\0') {
        ImGui::Text("Shadow vert: %s", e.shadowVert);
      }
    } else {
      trackRenameName(ed, ASSET_SEL_PROG, ed.selIndex, e.name);
      if (ImGui::InputText("Name", e.name, sizeof(e.name))) {
        applyRenameIfChanged(ed, ASSET_SEL_PROG, e.name, NULL);
        changed = true;
      }
      const char* names[256];
      int n = 0;
      collectCodeNames(ed, names, n, 256);
      if (nameCombo("Vertex code", e.vertcode, (int)sizeof(e.vertcode), names, n)) {
        changed = true;
      }
      if (nameCombo("Frag render", e.fragRender, (int)sizeof(e.fragRender), names, n)) {
        changed = true;
      }
      if (ed.showUnused || e.fragShadow[0] != '\0') {
        if (nameCombo("Frag shadow", e.fragShadow, (int)sizeof(e.fragShadow), names, n)) {
          changed = true;
        }
      }
      if (ed.showUnused || e.shadowVert[0] != '\0') {
        if (nameCombo("Shadow vert", e.shadowVert, (int)sizeof(e.shadowVert), names, n)) {
          changed = true;
        }
      }
      if (drawDeleteUnused(false, ed.resource_is_used( ASSET_SEL_PROG, e.name))) {
        for (int i = ed.selIndex; i < ed.progCount - 1; ++i) {
          ed.progs[i] = ed.progs[i + 1];
        }
        --ed.progCount;
        ed.selKind = ASSET_SEL_NONE;
        changed = true;
      }
    }
  } else if (ed.selKind == ASSET_SEL_SHADER && ed.selIndex >= 0 &&
             ed.selIndex < ed.shaderCount) {
    AssetShaderEntry& e = ed.shaders[ed.selIndex];
    const bool imported = e.origin[0] != '\0';
    ImGui::TextUnformatted("Shader");
    ImGui::Checkbox("Show unused", &ed.showUnused);
    if (imported) {
      ImGui::TextDisabled("From %s", fileLabel(e.origin));
      ImGui::Text("Name: %s", e.name);
      ImGui::Text("Render program: %s", e.renderprog);
      if (ed.showUnused || e.shadowprog[0] != '\0') {
        ImGui::Text("Shadow program: %s", e.shadowprog);
      }
      if (ed.showUnused || e.skinned_renderprog[0] != '\0') {
        ImGui::Text("Skinned render program: %s", e.skinned_renderprog);
      }
      if (ed.showUnused || e.skinned_shadowprog[0] != '\0') {
        ImGui::Text("Skinned shadow program: %s", e.skinned_shadowprog);
      }
    } else {
      trackRenameName(ed, ASSET_SEL_SHADER, ed.selIndex, e.name);
      if (ImGui::InputText("Name", e.name, sizeof(e.name))) {
        applyRenameIfChanged(ed, ASSET_SEL_SHADER, e.name, NULL);
        changed = true;
      }
      const char* names[256];
      int n = 0;
      collectProgNames(ed, names, n, 256);
      if (nameCombo("Render program", e.renderprog, (int)sizeof(e.renderprog), names, n)) {
        changed = true;
      }
      if (ed.showUnused || e.shadowprog[0] != '\0') {
        if (nameCombo("Shadow program", e.shadowprog, (int)sizeof(e.shadowprog), names, n)) {
          changed = true;
        }
      }
      if (nameCombo("Skinned render program",
                    e.skinned_renderprog,
                    (int)sizeof(e.skinned_renderprog),
                    names,
                    n)) {
        changed = true;
      }
      if (nameCombo("Skinned shadow program",
                    e.skinned_shadowprog,
                    (int)sizeof(e.skinned_shadowprog),
                    names,
                    n)) {
        changed = true;
      }
      if (ImGui::Checkbox("Internal (hidden from lists)", &e.internal)) {
        changed = true;
      }
      if (drawDeleteUnused(false, ed.resource_is_used( ASSET_SEL_SHADER, e.name))) {
        for (int i = ed.selIndex; i < ed.shaderCount - 1; ++i) {
          ed.shaders[i] = ed.shaders[i + 1];
        }
        --ed.shaderCount;
        ed.selKind = ASSET_SEL_NONE;
        changed = true;
      }
    }
  } else if (ed.selKind == ASSET_SEL_MATERIAL) {
    if (ed.selIndex >= 0 && ed.selIndex < ed.materials.materialCount) {
      ed.materials.selected = ed.selIndex;
      trackRenameName(
        ed, ASSET_SEL_MATERIAL, ed.selIndex, ed.materials.materials[ed.selIndex].name);
    }
    const char* extra[256];
    int extraN = 0;
    collectShaderNames(ed, extra, extraN, 256);
    ed.materials.extraShaderNames = extra;
    ed.materials.extraShaderCount = extraN;
    ed.materials.showUnused = ed.showUnused;
    ed.materials.textureLookup = assetEditorTextureLookup;
    ed.materials.textureLookupUser = &ed;
    if (materialEditorDraw(ed.materials, false)) {
      changed = true;
      if (ed.selIndex >= 0 && ed.selIndex < ed.materials.materialCount) {
        applyRenameIfChanged(
          ed, ASSET_SEL_MATERIAL, ed.materials.materials[ed.selIndex].name, NULL);
      }
    }
    ed.materials.textureLookup = NULL;
    ed.materials.textureLookupUser = NULL;
    ed.showUnused = ed.materials.showUnused;
    ed.materials.extraShaderNames = NULL;
    ed.materials.extraShaderCount = 0;
    ed.selIndex = ed.materials.selected;
    if (ed.selKind == ASSET_SEL_MATERIAL && ed.selIndex >= 0 &&
        ed.selIndex < ed.materials.materialCount &&
        ed.materials.materials[ed.selIndex].origin[0] == '\0' &&
        drawDeleteUnused(
          false, materialIsUsed(ed, ed.materials.materials[ed.selIndex].name))) {
      materialEditorRemoveAt(ed.materials, ed.selIndex);
      ed.selKind = ASSET_SEL_NONE;
      changed = true;
    }
  } else {
    ImGui::TextDisabled("Select an asset.");
  }
  return changed;
}

static bool
drawBrowser(AssetEditor& ed)
{
  if (!sBrowser.open) {
    return false;
  }
  bool changed = false;
  if (fileBrowserDraw(sBrowser, false)) {
    copyBounded(ed.browseDir, (int)sizeof(ed.browseDir), sBrowser.directory);
    if (sBrowserMode == 1) {
      changed = assetEditorLoad(ed, sBrowser.selectedPath);
    } else if (sBrowserMode == 2) {
      char path[512];
      copyBounded(path, (int)sizeof(path), sBrowser.selectedPath);
      if (strrchr(path, '.') == NULL) {
        strncat(path, ".json", sizeof(path) - strlen(path) - 1);
      }
      assetEditorSave(ed, path);
    } else if (sBrowserMode == 3) {
      char stored[512];
      pathToStoredImpl(
        &ed, ed.path, ed.browseDir, NULL, sBrowser.selectedPath, stored, (int)sizeof(stored));
      changed = assetEditorAddPreload(ed, stored);
    } else if (sBrowserMode == 4 && ed.selKind == ASSET_SEL_TEXTURE &&
               ed.selIndex >= 0 && ed.selIndex < ed.textureCount) {
      char stored[512];
      pathToStoredImpl(&ed,
                       ed.path,
                       ed.browseDir,
                       NULL,
                       sBrowser.selectedPath,
                       stored,
                       (int)sizeof(stored));
      copyBounded(ed.textures[ed.selIndex].file,
                  (int)sizeof(ed.textures[ed.selIndex].file),
                  stored);
      changed = true;
    } else if (sBrowserMode == 5 && ed.selKind == ASSET_SEL_CODE &&
               ed.selIndex >= 0 && ed.selIndex < ed.codeCount) {
      char stored[512];
      pathToStoredImpl(&ed,
                       ed.path,
                       ed.browseDir,
                       NULL,
                       sBrowser.selectedPath,
                       stored,
                       (int)sizeof(stored));
      copyBounded(ed.codes[ed.selIndex].file,
                  (int)sizeof(ed.codes[ed.selIndex].file),
                  stored);
      changed = true;
    } else if (sBrowserMode == 6 && ed.selKind == ASSET_SEL_MESH &&
               ed.selIndex >= 0 && ed.selIndex < ed.meshCount) {
      AssetMeshEntry& meshEntry = ed.meshes[ed.selIndex];
      char stored[512];
      pathToStoredImpl(&ed,
                       ed.path,
                       ed.browseDir,
                       NULL,
                       sBrowser.selectedPath,
                       stored,
                       (int)sizeof(stored));
      copyBounded(meshEntry.file, (int)sizeof(meshEntry.file), stored);
      syncMeshEntryUrl(ed, meshEntry);
      changed = true;
    } else if (sBrowserMode == 7) {
      changed = assetEditorImportMesh(ed, sBrowser.selectedPath);
    }
    sBrowser.open = false;
  }
  return changed;
}

static void
appendRuntimeDataDir(const AssetEditor& ed, data::asset_load_args& largs)
{
  if (ed.browseDir[0] != '\0') {
    largs.data_dirs.push_back(structs::string(ed.browseDir));
  }
  if (ed.path[0] != '\0') {
    char ogDir[512];
    parentDir(ed.path, ogDir, (int)sizeof(ogDir));
    if (ogDir[0] != '\0') {
      largs.data_dirs.push_back(structs::string(ogDir));
    }
  }
}

static void
applyRuntimeAssets(AssetEditor& ed)
{
  if (game_instance == NULL || game_instance->assets == NULL) {
    return;
  }

  data::json::object root;
  assetEditorWriteToObject(ed, root);
  root.map().remove("preloads");

  data::asset_load_args largs;
  largs.store = game_instance->assets;
  largs.is_reload = true;
  if (ed.path[0] != '\0') {
    largs.parent_filename = ed.path;
  } else if (ed.browseDir[0] != '\0') {
    largs.parent_filename = ed.browseDir;
  }
  appendRuntimeDataDir(ed, largs);

  structs::list<structs::string> circ;
  if (ed.path[0] != '\0') {
    circ.push_back(structs::string(ed.path));
  }
  data::load_assets_object(root, largs.parent_filename, circ, largs, true);
}

static ::gl::texture*
previewCatalogTexture(AssetEditor& ed, const char* textureName)
{
  if (textureName == NULL || textureName[0] == '\0') {
    return NULL;
  }
  const int handle = gdk::texture::findTexture(textureName);
  if (handle > 0) {
    ::gl::texture* tex = gdk_rt::texture_for(handle);
    if (tex != NULL && tex->id() != 0 && tex->texture_type() == GL_TEXTURE_2D) {
      return tex;
    }
  }
  char file[512];
  char origin[512];
  if (!assetEditorTextureLookup(textureName,
                                file,
                                (int)sizeof(file),
                                origin,
                                (int)sizeof(origin),
                                &ed)) {
    return NULL;
  }
  char resolved[512];
  resolveEntryFile(ed, origin, file, resolved, (int)sizeof(resolved));
  return previewTexture2D(resolved, textureName);
}

static void
drawSelectorThumb(::gl::texture* tex, float size)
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

static bool
drawTextureSelector(AssetEditor& ed,
                    const char* label,
                    const char* currentName,
                    bool allowNone,
                    char* outName,
                    int outNameSize)
{
  if (outName == NULL || outNameSize <= 0) {
    return false;
  }
  copyBounded(outName, outNameSize, currentName);

  const AssetTextureEntry* currentEntry = findTextureByName(ed, currentName);
  char previewBuf[512];
  if (currentEntry != NULL) {
    formatResourceLabelImpl(ed,
                            currentEntry->name,
                            currentEntry->origin,
                            currentEntry->file,
                            previewBuf,
                            (int)sizeof(previewBuf));
  } else if (currentName != NULL && currentName[0] != '\0') {
    copyBounded(previewBuf, (int)sizeof(previewBuf), currentName);
  } else {
    copyBounded(previewBuf, (int)sizeof(previewBuf), "(none)");
  }
  const char* preview = previewBuf;
  bool changed = false;
  if (ImGui::BeginCombo(label, preview)) {
    if (allowNone &&
        ImGui::Selectable("(none)", currentName == NULL || currentName[0] == '\0')) {
      outName[0] = '\0';
      changed = true;
    }
    for (int i = 0; i < ed.textureCount; ++i) {
      const AssetTextureEntry& entry = ed.textures[i];
      if (entry.name[0] == '\0') {
        continue;
      }
      const bool selected =
        currentName != NULL && strcmp(currentName, entry.name) == 0;
      ::gl::texture* tex = previewCatalogTexture(ed, entry.name);
      drawSelectorThumb(tex, 20.0f);
      ImGui::SameLine();
      char line[512];
      formatResourceLabelImpl(
        ed, entry.name, entry.origin, entry.file, line, (int)sizeof(line));
      if (ImGui::Selectable(line, selected)) {
        copyBounded(outName, outNameSize, entry.name);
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
drawMaterialSelector(AssetEditor& ed,
                     const char* label,
                     const char* currentName,
                     bool allowNone,
                     char* outName,
                     int outNameSize)
{
  if (outName == NULL || outNameSize <= 0) {
    return false;
  }
  copyBounded(outName, outNameSize, currentName);

  const char* preview =
    (currentName != NULL && currentName[0] != '\0') ? currentName : "(none)";
  bool changed = false;
  if (ImGui::BeginCombo(label, preview)) {
    if (allowNone &&
        ImGui::Selectable("(none)", currentName == NULL || currentName[0] == '\0')) {
      outName[0] = '\0';
      changed = true;
    }
    for (int i = 0; i < ed.materials.materialCount; ++i) {
      const MaterialDesc& mat = ed.materials.materials[i];
      if (mat.name[0] == '\0') {
        continue;
      }
      const bool selected =
        currentName != NULL && strcmp(currentName, mat.name) == 0;
      if (ImGui::Selectable(mat.name, selected)) {
        copyBounded(outName, outNameSize, mat.name);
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
meshLoadPathMatches(const AssetMeshEntry& entry,
                    const AssetEditor& ed,
                    const char* loadPath)
{
  if (loadPath == NULL || loadPath[0] == '\0') {
    return false;
  }
  if (strcmp(entry.url, loadPath) == 0) {
    return true;
  }
  if (entry.name[0] != '\0') {
    char assetUrl[512];
    snprintf(assetUrl, (int)sizeof(assetUrl), "mesh/%s", entry.name);
    if (strcmp(assetUrl, loadPath) == 0) {
      return true;
    }
  }
  if (entry.file[0] != '\0') {
    char resolved[512];
    resolveEntryFile(ed, entry.origin, entry.file, resolved, (int)sizeof(resolved));
    if (resolved[0] != '\0' && strcmp(resolved, loadPath) == 0) {
      return true;
    }
    if (strcmp(entry.file, loadPath) == 0) {
      return true;
    }
  }
  return strcmp(entry.name, loadPath) == 0;
}

static const AssetMeshEntry*
findMeshByLoadPath(const AssetEditor& ed, const char* loadPath)
{
  for (int i = 0; i < ed.meshCount; ++i) {
    if (meshLoadPathMatches(ed.meshes[i], ed, loadPath)) {
      return &ed.meshes[i];
    }
  }
  return NULL;
}

static bool
resolveMeshLoadPathImpl(const AssetEditor& ed,
                        const char* nameOrPath,
                        char* outPath,
                        int outPathSize)
{
  if (outPath == NULL || outPathSize <= 0) {
    return false;
  }
  outPath[0] = '\0';
  if (nameOrPath == NULL || nameOrPath[0] == '\0') {
    return false;
  }
  for (int i = 0; i < ed.meshCount; ++i) {
    const AssetMeshEntry& entry = ed.meshes[i];
    if (strcmp(entry.name, nameOrPath) != 0 &&
        !meshLoadPathMatches(entry, ed, nameOrPath)) {
      continue;
    }
    if (entry.url[0] != '\0') {
      copyBounded(outPath, outPathSize, entry.url);
      return outPath[0] != '\0';
    }
    if (entry.file[0] != '\0') {
      char resolved[512];
      resolveEntryFile(
        ed, entry.origin, entry.file, resolved, (int)sizeof(resolved));
      copyBounded(outPath, outPathSize, resolved[0] != '\0' ? resolved : entry.file);
      return outPath[0] != '\0';
    }
  }
  copyBounded(outPath, outPathSize, nameOrPath);
  return outPath[0] != '\0';
}

static bool
drawMeshSelector(AssetEditor& ed,
                 const char* label,
                 const char* currentLoadPath,
                 bool allowNone,
                 char* outLoadPath,
                 int outLoadPathSize)
{
  if (outLoadPath == NULL || outLoadPathSize <= 0) {
    return false;
  }
  copyBounded(outLoadPath, outLoadPathSize, currentLoadPath);

  const AssetMeshEntry* current = findMeshByLoadPath(ed, currentLoadPath);
  char previewBuf[512];
  if (current != NULL) {
    const char* pathHint =
      current->file[0] != '\0' ? current->file : current->url;
    formatResourceLabelImpl(ed,
                            current->name,
                            current->origin,
                            pathHint,
                            previewBuf,
                            (int)sizeof(previewBuf));
  } else if (currentLoadPath != NULL && currentLoadPath[0] != '\0') {
    copyBounded(previewBuf, (int)sizeof(previewBuf), currentLoadPath);
  } else {
    copyBounded(previewBuf, (int)sizeof(previewBuf), "(none)");
  }
  const char* preview = previewBuf;
  bool changed = false;
  if (ImGui::BeginCombo(label, preview)) {
    if (allowNone &&
        ImGui::Selectable("(none)",
                          currentLoadPath == NULL || currentLoadPath[0] == '\0')) {
      outLoadPath[0] = '\0';
      changed = true;
    }
    for (int i = 0; i < ed.meshCount; ++i) {
      const AssetMeshEntry& entry = ed.meshes[i];
      if (entry.name[0] == '\0' || entry.url[0] == '\0') {
        continue;
      }
      const bool selected = meshLoadPathMatches(entry, ed, currentLoadPath);
      char line[512];
      const char* pathHint = entry.file[0] != '\0' ? entry.file : entry.url;
      formatResourceLabelImpl(
        ed, entry.name, entry.origin, pathHint, line, (int)sizeof(line));
      if (ImGui::Selectable(line, selected)) {
        copyBounded(outLoadPath, outLoadPathSize, entry.url);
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


static void
assetEditorMatRead(void* user, data::json::object& root)
{
  AssetEditor& ed = *(AssetEditor*)user;
  materialEditorReadFromObject(ed.materials, root);
  if (root["materials"].type() != data::json::value::TYPE_ARRAY ||
      root["materials"].unwrap<data::json::array>().size() == 0) {
    // it makes an empty one when there is none, a scene does not need that
    materialEditorRemoveAt(ed.materials, 0);
  }
}

static void
assetEditorMatWrite(void* user, data::json::object& root)
{
  const AssetEditor& ed = *(const AssetEditor*)user;
  materialEditorWriteToObject(ed.materials, root);
}

static void
assetEditorMatStrip(void* user)
{
  AssetEditor& ed = *(AssetEditor*)user;
  for (int i = ed.materials.materialCount - 1; i >= 0; --i) {
    if (ed.materials.materials[i].origin[0] != '\0') {
      materialEditorRemoveAt(ed.materials, i);
    }
  }
}

static void
assetEditorMatAppend(void* user, data::json::object& o, const char* origin)
{
  AssetEditor& ed = *(AssetEditor*)user;
  materialEditorAppendFromObject(ed.materials, o, origin);
}

static void
assetEditorMatSyncPath(void* user, const char* path)
{
  AssetEditor& ed = *(AssetEditor*)user;
  copyBounded(ed.materials.jsonPath, (int)sizeof(ed.materials.jsonPath), path);
}

static void
assetEditorMatPropagateRename(void* user,
                              int selKind,
                              const char* oldName,
                              const char* newName)
{
  AssetEditor& ed = *(AssetEditor*)user;
  if (selKind == ASSET_SEL_SHADER) {
    for (int i = 0; i < ed.materials.materialCount; ++i) {
      if (strcmp(ed.materials.materials[i].shader, oldName) == 0) {
        copyBounded(ed.materials.materials[i].shader,
                    (int)sizeof(ed.materials.materials[i].shader),
                    newName);
      }
    }
  } else if (selKind == ASSET_SEL_TEXTURE) {
    for (int i = 0; i < ed.materials.materialCount; ++i) {
      MaterialDesc& mat = ed.materials.materials[i];
      for (int m = 0; m < mat.mapCount; ++m) {
        if (strcmp(mat.maps[m].path, oldName) == 0) {
          copyBounded(mat.maps[m].path, (int)sizeof(mat.maps[m].path), newName);
        }
      }
    }
  }
}

static bool
assetEditorMatTextureUsed(void* user, const char* name)
{
  const AssetEditor& ed = *(const AssetEditor*)user;
  for (int i = 0; i < ed.materials.materialCount; ++i) {
    const MaterialDesc& mat = ed.materials.materials[i];
    for (int m = 0; m < mat.mapCount; ++m) {
      if (strcmp(mat.maps[m].path, name) == 0) {
        return true;
      }
    }
  }
  return false;
}

static bool
assetEditorMatShaderUsed(void* user, const char* name)
{
  const AssetEditor& ed = *(const AssetEditor*)user;
  for (int i = 0; i < ed.materials.materialCount; ++i) {
    if (strcmp(ed.materials.materials[i].shader, name) == 0) {
      return true;
    }
  }
  return false;
}

static bool
assetEditorMatNameExists(void* user, const char* name)
{
  const AssetEditor& ed = *(const AssetEditor*)user;
  for (int i = 0; i < ed.materials.materialCount; ++i) {
    if (strcmp(ed.materials.materials[i].name, name) == 0) {
      return true;
    }
  }
  return false;
}

static void
assetEditorBindMaterialsIface(AssetEditor& ed)
{
  ed.materials_iface.user = &ed;
  ed.materials_iface.read_from_object = assetEditorMatRead;
  ed.materials_iface.write_to_object = assetEditorMatWrite;
  ed.materials_iface.strip_imported = assetEditorMatStrip;
  ed.materials_iface.append_from_object = assetEditorMatAppend;
  ed.materials_iface.sync_doc_path = assetEditorMatSyncPath;
  ed.materials_iface.propagate_resource_rename = assetEditorMatPropagateRename;
  ed.materials_iface.texture_is_used = assetEditorMatTextureUsed;
  ed.materials_iface.shader_is_used = assetEditorMatShaderUsed;
  ed.materials_iface.name_exists = assetEditorMatNameExists;
}

} // namespace

bool
assetEditorImportMesh(AssetEditor& ed, const char* filepath)
{
  if (filepath == NULL || filepath[0] == '\0') {
    copyBounded(ed.status, (int)sizeof(ed.status), "No mesh file selected.");
    return false;
  }
  if (ed.meshCount >= data::ASSET_EDITOR_MAX_MESHES) {
    copyBounded(ed.status, (int)sizeof(ed.status), "Mesh catalog is full.");
    return false;
  }

  char resolved[512];
  copyBounded(resolved, (int)sizeof(resolved), filepath);
  if (!platf::fileExists(resolved) && ed.browseDir[0] != '\0') {
    char joined[512];
    joinPath(joined, (int)sizeof(joined), ed.browseDir, filepath);
    if (platf::fileExists(joined)) {
      copyBounded(resolved, (int)sizeof(resolved), joined);
    }
  }
  if (!platf::fileExists(resolved)) {
    copyBounded(ed.status, (int)sizeof(ed.status), "Mesh file not found.");
    return false;
  }

  data::m3d_loader::load_options options;
  options.fix_up_axis = ed.importFixUpAxis;
  data::m3d_loader::load_result loaded =
    data::m3d_loader::load_file(resolved, 0, options);
  if (!loaded.ok || loaded.mesh == NULL) {
    data::m3d_loader::free_result(loaded);
    copyBounded(ed.status, (int)sizeof(ed.status), "Failed to import M3D mesh.");
    return false;
  }

  char meshBase[128];
  fileBaseNameNoExt(resolved, meshBase, (int)sizeof(meshBase));
  char meshName[128];
  makeUniqueMeshName(ed, meshBase, meshName, (int)sizeof(meshName));

  char storedFile[512];
  pathToStoredImpl(
    &ed, ed.path, ed.browseDir, NULL, resolved, storedFile, (int)sizeof(storedFile));

  char url[512];
  snprintf(url, (int)sizeof(url), "mesh/%s", meshName);
  AssetMeshEntry& meshEntry = ed.meshes[ed.meshCount];
  initMeshEntry(meshEntry);
  copyBounded(meshEntry.name, (int)sizeof(meshEntry.name), meshName);
  copyBounded(meshEntry.url, (int)sizeof(meshEntry.url), url);
  copyBounded(meshEntry.file, (int)sizeof(meshEntry.file), storedFile);
  meshEntry.fix_up_axis = ed.importFixUpAxis;
  syncMeshEntryUrl(ed, meshEntry);
  const int meshIndex = ed.meshCount++;

  const int textureCountBefore = ed.textureCount;
  const char* textureCatalogNames[256];
  for (int ti = 0; ti < 256; ++ti) {
    textureCatalogNames[ti] = NULL;
  }
  char textureNameBuf[256][128];
  int textureCatalogCount = 0;
  for (int ti = 0; ti < loaded.metadata.textures.size(); ++ti) {
    if (ti >= 256 || ed.textureCount >= data::ASSET_EDITOR_MAX_TEXTURES) {
      break;
    }
    const data::m3d_loader::texture_desc& tex = loaded.metadata.textures[ti];
    const char* srcName =
      tex.name.getLength() > 0 ? tex.name.cstr() : "texture";
    char texBase[128];
    copyBounded(texBase, (int)sizeof(texBase), srcName);

    const int texIndex = tex.index >= 0 ? tex.index : ti;
    if (texIndex < 0 || texIndex >= 256) {
      continue;
    }
    char texFile[512];
    texFile[0] = '\0';
    if (tex.pixels != NULL) {
      snprintf(texFile, (int)sizeof(texFile), "embedded:%s/%d", meshName, texIndex);
    } else if (tex.name.getLength() > 0) {
      char resolvedTex[512];
      resolveEntryFile(ed, resolved, tex.name.cstr(), resolvedTex, (int)sizeof(resolvedTex));
      if (resolvedTex[0] != '\0' && platf::fileExists(resolvedTex)) {
        pathToStoredImpl(&ed,
                         ed.path,
                         ed.browseDir,
                         resolved,
                         resolvedTex,
                         texFile,
                         (int)sizeof(texFile));
        if (texFile[0] == '\0') {
          copyBounded(texFile, (int)sizeof(texFile), resolvedTex);
        }
      }
    }
    if (texFile[0] == '\0') {
      continue;
    }
    makeUniqueTextureName(
      ed, texBase, textureNameBuf[texIndex], (int)sizeof(textureNameBuf[texIndex]));
    if (appendTextureCatalogEntry(ed, textureNameBuf[texIndex], texFile)) {
      textureCatalogNames[texIndex] = textureNameBuf[texIndex];
      if (texIndex + 1 > textureCatalogCount) {
        textureCatalogCount = texIndex + 1;
      }
    }
  }
  const int texturesAdded = ed.textureCount - textureCountBefore;

  int materialsAdded = 0;
  for (int mi = 0; mi < loaded.metadata.materials.size(); ++mi) {
    if (ed.materials.materialCount >= MATERIAL_EDITOR_MAX_MATERIALS) {
      break;
    }
    const data::m3d_loader::material_desc& src = loaded.metadata.materials[mi];
    const char* srcName =
      src.name.getLength() > 0 ? src.name.cstr() : "material";
    char matName[128];
    makeUniqueMaterialName(ed, srcName, matName, (int)sizeof(matName));
    data::m3d_loader::material_desc matCopy = src;
    matCopy.name = structs::string(matName);
    if (materialEditorAppendFromM3dDesc(ed.materials,
                                        matCopy,
                                        textureCatalogNames,
                                        textureCatalogCount)) {
      ++materialsAdded;
      if (mi < data::ASSET_EDITOR_MAX_MESH_PARTS) {
        copyBounded(
          meshEntry.materials[mi], (int)sizeof(meshEntry.materials[mi]), matName);
      }
    }
  }

  data::m3d_loader::free_result(loaded);

  ed.selKind = ASSET_SEL_MESH;
  ed.selIndex = meshIndex;
  ed.dirty = true;
  applyRuntimeAssets(ed);
  snprintf(ed.status,
           (int)sizeof(ed.status),
           "Imported mesh '%s' with %d texture(s) and %d material(s).",
           meshName,
           texturesAdded,
           materialsAdded);
  return true;
}

void
assetEditorInit(AssetEditor& ed, const char* browseDir)
{
  memset(&ed, 0, sizeof(ed));
  materialEditorInit(ed.materials, browseDir);
  materialPreviewInit();
  ed.materials.materialCount = 0;
  ed.init(browseDir);
  // after init, it clears the document and this with it
  assetEditorBindMaterialsIface(ed);
  refreshImported(ed);
  ed.hideSystem = true;
  ed.treeWidth = 220.0f;
  ed.importFixUpAxis = true;
}

void
assetEditorShutdown(AssetEditor& ed)
{
  clearFilePreview();
  materialPreviewShutdown();
  materialEditorShutdown(ed.materials);
  memset(&ed, 0, sizeof(ed));
}

void
assetEditorClear(AssetEditor& ed)
{
  clearFilePreview();
  const bool embedded = ed.embedded;
  char dir[512];
  char filter[128];
  const bool showUnused = ed.showUnused;
  const bool hideSystem = ed.hideSystem;
  const float treeWidth = ed.treeWidth > 0.0f ? ed.treeWidth : 220.0f;
  copyBounded(dir, (int)sizeof(dir), ed.browseDir);
  copyBounded(filter, (int)sizeof(filter), ed.filter);
  materialEditorShutdown(ed.materials);
  memset(&ed, 0, sizeof(ed));
  ed.embedded = embedded;
  ed.showUnused = showUnused;
  ed.hideSystem = hideSystem;
  ed.treeWidth = treeWidth;
  copyBounded(ed.browseDir, (int)sizeof(ed.browseDir), dir);
  copyBounded(ed.filter, (int)sizeof(ed.filter), filter);
  materialEditorInit(ed.materials, dir);
  ed.materials.showUnused = showUnused;
  ed.materials.materialCount = 0;
  assetEditorBindMaterialsIface(ed);
  ed.importFixUpAxis = true;
  ed.clear_catalog();
  refreshImported(ed);
}

bool
assetEditorHasPreload(const AssetEditor& ed, const char* path)
{
  return ed.has_preload(path);
}

bool
assetEditorPreloadWouldCycle(const AssetEditor& ed, const char* path)
{
  return ed.preload_would_cycle(path);
}

bool
assetEditorAddPreload(AssetEditor& ed, const char* path)
{
  if (!ed.add_preload(path)) {
    if (path == NULL || path[0] == '\0') {
      setStatus(ed, "Cannot add preload.");
    } else if (ed.has_preload(path)) {
      setStatus(ed, "Already preloaded.");
    } else {
      setStatus(ed, "Circular preload dependency.");
    }
    return false;
  }
  setStatus(ed, "Preload added.");
  return true;
}

bool
assetEditorReadFromObject(AssetEditor& ed, data::json::object& root)
{
  const structs::string path = ed.path; // what is in it is relative to it
  assetEditorClear(ed);
  copyBounded(ed.path, (int)sizeof(ed.path), path.cstr());
  ed.sync_doc_path();
  return ed.read_from_object(root);
}

void
assetEditorRefreshImports(AssetEditor& ed)
{
  ed.refresh_imports();
}

void
assetEditorWriteToObject(const AssetEditor& ed, data::json::object& root)
{
  ed.write_to_object(root);
}

bool
assetEditorLoad(AssetEditor& ed, const char* path)
{
  if (!ed.load_file(path)) {
    setStatus(ed, (path != NULL && path[0] != '\0' && platf::fileExists(path))
                      ? "Failed to parse asset file."
                      : "Failed to load asset file.");
    return false;
  }
  const bool embedded = ed.embedded;
  copyBounded(ed.materials.browseDir, (int)sizeof(ed.materials.browseDir), ed.browseDir);
  ed.embedded = embedded;
  setStatus(ed, "Loaded asset file.");
  return true;
}

bool
assetEditorSave(AssetEditor& ed, const char* path)
{
  if (!ed.save_file(path)) {
    setStatus(ed, (path == NULL || path[0] == '\0') ? "No asset path." : "Failed to write asset file.");
    return false;
  }
  setStatus(ed, "Saved asset file.");
  return true;
}

bool
assetEditorHasDocPath(const AssetEditor& ed)
{
  return ed.has_doc_path();
}

void
assetEditorPathToStored(const char* docPath,
                        const char* browseDir,
                        const char* origin,
                        const char* inPath,
                        char* out,
                        int outSize)
{
  pathToStoredImpl(NULL, docPath, browseDir, origin, inPath, out, outSize);
}

void
assetEditorToStoredPath(const AssetEditor& ed,
                        const char* origin,
                        const char* inPath,
                        char* out,
                        int outSize)
{
  pathToStoredImpl(&ed, ed.path, ed.browseDir, origin, inPath, out, outSize);
}

void
assetEditorFormatResourceLabel(const AssetEditor& ed,
                               const char* name,
                               const char* origin,
                               const char* storedPath,
                               char* out,
                               int outSize)
{
  formatResourceLabelImpl(ed, name, origin, storedPath, out, outSize);
}

void
assetEditorSyncDocPath(AssetEditor& ed)
{
  ed.sync_doc_path();
}

bool
assetEditorDraw(AssetEditor& ed)
{
  bool changed = false;
  ImGui::PushID(&ed);

  if (ed.path[0] != '\0') {
    copyBounded(ed.materials.jsonPath,
                (int)sizeof(ed.materials.jsonPath),
                ed.path);
  }

  if (!ed.embedded) {
    if (ImGui::Button(ICON_OPEN " Load")) {
      openBrowser(ed, 1, ".json", "Load asset file");
    }
    ImGui::SameLine();
    if (ImGui::Button(ICON_SAVE " Save")) {
      openBrowser(ed, 2, ".json", "Save asset file");
    }
    ImGui::SameLine();
    if (ImGui::Button(ICON_NEW " New")) {
      assetEditorClear(ed);
      refreshImported(ed);
      changed = true;
    }
    if (ed.path[0] != '\0') {
      ImGui::TextWrapped("%s", ed.path);
    }
  }

  if (ImGui::Button(ICON_ADD " Add preload")) {
    openBrowser(ed, 3, ".json,.og", "Preload file");
  }
  if (theme::wrappedButton(ICON_TEXTURE " Add texture") &&
      ed.textureCount < data::ASSET_EDITOR_MAX_TEXTURES) {
    AssetTextureEntry& e = ed.textures[ed.textureCount++];
    initTextureEntry(e);
    copyBounded(e.name, (int)sizeof(e.name), "texture");
    ed.selKind = ASSET_SEL_TEXTURE;
    ed.selIndex = ed.textureCount - 1;
    changed = true;
  }
  if (theme::wrappedButton(ICON_CODE " Add code") && ed.codeCount < data::ASSET_EDITOR_MAX_CODES) {
    AssetShaderCodeEntry& e = ed.codes[ed.codeCount++];
    initCodeEntry(e);
    copyBounded(e.name, (int)sizeof(e.name), "code");
    ed.selKind = ASSET_SEL_CODE;
    ed.selIndex = ed.codeCount - 1;
    changed = true;
  }
  if (ImGui::Button(ICON_IMPORT " Import mesh") && ed.meshCount < data::ASSET_EDITOR_MAX_MESHES) {
    openBrowser(ed, 7, ".m3d", "Import mesh file");
  }
  theme::sameLineIfFits("Fix up axis    ");
  ImGui::Checkbox("Fix up axis##import", &ed.importFixUpAxis);
  if (ImGui::Button(ICON_PROGRAM " Add program") && ed.progCount < data::ASSET_EDITOR_MAX_PROGS) {
    AssetShaderProgEntry& e = ed.progs[ed.progCount++];
    memset(&e, 0, sizeof(e));
    copyBounded(e.name, (int)sizeof(e.name), "program");
    ed.selKind = ASSET_SEL_PROG;
    ed.selIndex = ed.progCount - 1;
    changed = true;
  }
  if (theme::wrappedButton(ICON_SHADER " Add shader") &&
      ed.shaderCount < data::ASSET_EDITOR_MAX_SHADERS) {
    AssetShaderEntry& e = ed.shaders[ed.shaderCount++];
    memset(&e, 0, sizeof(e));
    copyBounded(e.name, (int)sizeof(e.name), "shader");
    ed.selKind = ASSET_SEL_SHADER;
    ed.selIndex = ed.shaderCount - 1;
    changed = true;
  }
  if (theme::wrappedButton(ICON_MATERIAL " Add material") && materialEditorAddNew(ed.materials)) {
    ed.selKind = ASSET_SEL_MATERIAL;
    ed.selIndex = ed.materials.selected;
    changed = true;
  }

  ImGui::Separator();
  if (ed.treeWidth < 120.0f) {
    ed.treeWidth = 220.0f;
  }
  ImGui::BeginChild("asset_tree", ImVec2(ed.treeWidth, 0.0f), true);
  drawTree(ed);
  ImGui::EndChild();
  drawTreeSplitter(ed);
  ImGui::SameLine();
  ImGui::BeginChild("asset_insp", ImVec2(0.0f, 0.0f), true);
  if (drawInspector(ed)) {
    changed = true;
  }
  ImGui::EndChild();

  if (ed.status[0] != '\0') {
    ImGui::TextWrapped("%s", ed.status);
  }
  if (drawBrowser(ed)) {
    changed = true;
  }
  ImGui::PopID();
  if (changed) {
    ed.dirty = true;
  }
  return changed;
}

void
assetEditorApplyRuntime(AssetEditor& ed)
{
  ed.apply_runtime();
}

::gl::texture*
assetEditorPreviewTexture(AssetEditor& ed, const char* textureName)
{
  return previewCatalogTexture(ed, textureName);
}

bool
assetEditorDrawTextureSelector(AssetEditor& ed,
                               const char* label,
                               const char* currentName,
                               bool allowNone,
                               char* outName,
                               int outNameSize)
{
  return drawTextureSelector(
    ed, label, currentName, allowNone, outName, outNameSize);
}

bool
assetEditorDrawMaterialSelector(AssetEditor& ed,
                                const char* label,
                                const char* currentName,
                                bool allowNone,
                                char* outName,
                                int outNameSize)
{
  return drawMaterialSelector(
    ed, label, currentName, allowNone, outName, outNameSize);
}

bool
assetEditorDrawMeshSelector(AssetEditor& ed,
                            const char* label,
                            const char* currentLoadPath,
                            bool allowNone,
                            char* outLoadPath,
                            int outLoadPathSize)
{
  return drawMeshSelector(
    ed, label, currentLoadPath, allowNone, outLoadPath, outLoadPathSize);
}

bool
assetEditorResolveMeshLoadPath(const AssetEditor& ed,
                               const char* nameOrPath,
                               char* outPath,
                               int outPathSize)
{
  return resolveMeshLoadPathImpl(ed, nameOrPath, outPath, outPathSize);
}

static bool
resolveMeshFilePathImpl(const AssetEditor& ed,
                        const char* nameOrPath,
                        char* outPath,
                        int outPathSize)
{
  if (outPath == NULL || outPathSize <= 0) {
    return false;
  }
  outPath[0] = '\0';
  if (nameOrPath == NULL || nameOrPath[0] == '\0') {
    return false;
  }
  for (int i = 0; i < ed.meshCount; ++i) {
    const AssetMeshEntry& entry = ed.meshes[i];
    if (strcmp(entry.name, nameOrPath) != 0 &&
        !meshLoadPathMatches(entry, ed, nameOrPath)) {
      continue;
    }
    if (entry.file[0] != '\0') {
      char resolved[512];
      resolveEntryFile(
        ed, entry.origin, entry.file, resolved, (int)sizeof(resolved));
      copyBounded(outPath, outPathSize, resolved[0] != '\0' ? resolved : entry.file);
      return outPath[0] != '\0';
    }
  }
  copyBounded(outPath, outPathSize, nameOrPath);
  return outPath[0] != '\0';
}

bool
assetEditorResolveMeshFilePath(const AssetEditor& ed,
                               const char* nameOrPath,
                               char* outPath,
                               int outPathSize)
{
  return resolveMeshFilePathImpl(ed, nameOrPath, outPath, outPathSize);
}

bool
assetEditorMeshFixUpAxis(const AssetEditor& ed,
                         const char* nameOrLoadPath,
                         bool defaultValue)
{
  const AssetMeshEntry* entry = findMeshByLoadPath(ed, nameOrLoadPath);
  if (entry != NULL) {
    return entry->fix_up_axis;
  }
  return defaultValue;
}

} // namespace editorCore
