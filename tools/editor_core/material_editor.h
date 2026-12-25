#ifndef TOOLS_EDITOR_CORE_MATERIAL_EDITOR_H_
#define TOOLS_EDITOR_CORE_MATERIAL_EDITOR_H_

#include <stddef.h>

namespace data {
namespace json {
class object;
}
namespace m3d_loader {
struct material_desc;
}
}

namespace editorCore {

enum
{
  MATERIAL_MODEL_GENERIC = 0,
  MATERIAL_MODEL_M3D = 1,
  MATERIAL_MODEL_COUNT
};

enum
{
  MATERIAL_PROP_FLOAT = 0,
  MATERIAL_PROP_VEC3 = 1,
  MATERIAL_PROP_VEC4 = 2,
  MATERIAL_PROP_COLOR = 3
};

enum
{
  MATERIAL_EDITOR_MAX_MATERIALS = 256,
  MATERIAL_EDITOR_MAX_MAPS = 16,
  MATERIAL_EDITOR_MAX_PROPS = 32
};

struct MaterialTexMap
{
  char key[64];
  char path[512];
  int texture;
  bool owned;
  bool fromModel;
};

struct MaterialProperty
{
  char key[64];
  int kind;
  float v[4];
  bool fromModel;
  bool filled;
};

struct MaterialDesc
{
  char name[128];
  char shader[64];
  char origin[512];
  int model;
  bool translucent;
  float priority;
  MaterialTexMap maps[MATERIAL_EDITOR_MAX_MAPS];
  int mapCount;
  MaterialProperty props[MATERIAL_EDITOR_MAX_PROPS];
  int propCount;
};

struct MaterialEditor
{
  char jsonPath[512];
  char browseDir[512];
  char status[256];
  int selected;
  int materialCount;
  MaterialDesc materials[MATERIAL_EDITOR_MAX_MATERIALS];
  int gdkMaterial;
  bool gdkMaterialOwned;
  bool dirty;
  bool showUnused;
  bool showPreview;
  int previewShape;
  const char** extraShaderNames;
  int extraShaderCount;
  bool (*textureLookup)(const char* name,
                        char* fileOut,
                        int fileOutSize,
                        char* originOut,
                        int originOutSize,
                        void* user);
  void* textureLookupUser;
};

int materialEditorModelCount();
const char* materialEditorModelId(int model);
const char* materialEditorModelLabel(int model);
int materialEditorModelFromId(const char* id);

void materialEditorInit(MaterialEditor& ed, const char* browseDir = NULL);
void materialEditorShutdown(MaterialEditor& ed);
void materialEditorReset(MaterialEditor& ed, int model);
void materialEditorSetModel(MaterialEditor& ed, int model);
MaterialDesc* materialEditorCurrent(MaterialEditor& ed);
const MaterialDesc* materialEditorCurrent(const MaterialEditor& ed);

bool materialEditorDraw(MaterialEditor& ed, bool showList = true);
bool materialEditorAddNew(MaterialEditor& ed);
void materialEditorRemoveAt(MaterialEditor& ed, int index);
bool materialEditorAppendFromObject(MaterialEditor& ed,
                                    data::json::object& matobj,
                                    const char* origin);
bool materialEditorAppendFromM3dDesc(
  MaterialEditor& ed,
  const data::m3d_loader::material_desc& src,
  const char* const* textureCatalogNames,
  int textureCatalogCount);
bool materialEditorApply(MaterialEditor& ed);
// one of the editor's materials into any gdk material
bool materialEditorApplyTo(MaterialEditor& ed, int index, int gdkMaterial);
void materialEditorBindMesh(MaterialEditor& ed, int mesh);
bool materialEditorHasFileTexture(const MaterialEditor& ed);

bool materialEditorReadFromObject(MaterialEditor& ed, data::json::object& root);
void materialEditorWriteToObject(const MaterialEditor& ed,
                                 data::json::object& root);
bool materialEditorLoadJson(MaterialEditor& ed, const char* path);
bool materialEditorSaveJson(MaterialEditor& ed, const char* path);
void materialEditorUnload(MaterialEditor& ed);
bool materialEditorImportM3d(MaterialEditor& ed, int mesh, int matIndex = -1);

} // namespace editorCore

#endif
