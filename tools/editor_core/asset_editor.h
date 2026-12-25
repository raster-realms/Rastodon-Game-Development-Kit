#ifndef TOOLS_EDITOR_CORE_ASSET_EDITOR_H_
#define TOOLS_EDITOR_CORE_ASSET_EDITOR_H_

#include <engine/data/asset_document/asset_document.h>
#include "./material_editor.h"

namespace gl {
class texture;
}

namespace editorCore {

enum
{
  ASSET_SEL_NONE = data::ASSET_DOC_SEL_NONE,
  ASSET_SEL_PRELOAD = data::ASSET_DOC_SEL_PRELOAD,
  ASSET_SEL_TEXTURE = data::ASSET_DOC_SEL_TEXTURE,
  ASSET_SEL_CODE = data::ASSET_DOC_SEL_CODE,
  ASSET_SEL_PROG = data::ASSET_DOC_SEL_PROG,
  ASSET_SEL_SHADER = data::ASSET_DOC_SEL_SHADER,
  ASSET_SEL_MATERIAL = data::ASSET_DOC_SEL_MATERIAL,
  ASSET_SEL_MESH = data::ASSET_DOC_SEL_MESH
};

typedef data::asset_preload_entry AssetPreloadEntry;
typedef data::asset_mesh_entry AssetMeshEntry;
typedef data::asset_texture_entry AssetTextureEntry;
typedef data::asset_shader_define_entry AssetShaderDefineEntry;
typedef data::asset_shader_code_entry AssetShaderCodeEntry;
typedef data::asset_shader_prog_entry AssetShaderProgEntry;
typedef data::asset_shader_entry AssetShaderEntry;

struct AssetEditor : data::asset_document
{
  char status[256];
  char filter[128];
  bool showUnused;
  bool hideSystem;
  bool embedded;
  bool importFixUpAxis;
  float treeWidth;
  int selKind;
  int selIndex;
  MaterialEditor materials;
};

void assetEditorInit(AssetEditor& ed, const char* browseDir = NULL);
void assetEditorShutdown(AssetEditor& ed);
void assetEditorClear(AssetEditor& ed);
bool assetEditorDraw(AssetEditor& ed);

bool assetEditorLoad(AssetEditor& ed, const char* path);
bool assetEditorSave(AssetEditor& ed, const char* path);
bool assetEditorReadFromObject(AssetEditor& ed, data::json::object& root);
void assetEditorWriteToObject(const AssetEditor& ed, data::json::object& root);
void assetEditorRefreshImports(AssetEditor& ed);

bool assetEditorAddPreload(AssetEditor& ed, const char* path);
bool assetEditorImportMesh(AssetEditor& ed, const char* filepath);
bool assetEditorHasPreload(const AssetEditor& ed, const char* path);
bool assetEditorPreloadWouldCycle(const AssetEditor& ed, const char* path);

void assetEditorApplyRuntime(AssetEditor& ed);
::gl::texture* assetEditorPreviewTexture(AssetEditor& ed, const char* textureName);
bool assetEditorDrawTextureSelector(AssetEditor& ed,
                                    const char* label,
                                    const char* currentName,
                                    bool allowNone,
                                    char* outName,
                                    int outNameSize);
bool assetEditorDrawMaterialSelector(AssetEditor& ed,
                                     const char* label,
                                     const char* currentName,
                                     bool allowNone,
                                     char* outName,
                                     int outNameSize);
bool assetEditorDrawMeshSelector(AssetEditor& ed,
                                 const char* label,
                                 const char* currentLoadPath,
                                 bool allowNone,
                                 char* outLoadPath,
                                 int outLoadPathSize);
bool assetEditorResolveMeshLoadPath(const AssetEditor& ed,
                                    const char* nameOrPath,
                                    char* outPath,
                                    int outPathSize);
bool assetEditorResolveMeshFilePath(const AssetEditor& ed,
                                    const char* nameOrPath,
                                    char* outPath,
                                    int outPathSize);
bool assetEditorMeshFixUpAxis(const AssetEditor& ed,
                              const char* nameOrLoadPath,
                              bool defaultValue);

bool assetEditorHasDocPath(const AssetEditor& ed);
void assetEditorPathToStored(const char* docPath,
                             const char* browseDir,
                             const char* origin,
                             const char* inPath,
                             char* out,
                             int outSize);
void assetEditorToStoredPath(const AssetEditor& ed,
                             const char* origin,
                             const char* inPath,
                             char* out,
                             int outSize);
void assetEditorFormatResourceLabel(const AssetEditor& ed,
                                     const char* name,
                                     const char* origin,
                                     const char* storedPath,
                                     char* out,
                                     int outSize);
void assetEditorSyncDocPath(AssetEditor& ed);

} // namespace editorCore

#endif
