#ifndef TOOLS_M3D_VIEWER_VIEWER_H_
#define TOOLS_M3D_VIEWER_VIEWER_H_

#include <engine/math/vec3.h>
#include "../editor_core/file_browser.h"
#include "../editor_core/material_editor.h"

struct M3dViewerTextureReport
{
  int fileEmbeddedChunks;
  int catalogEntries;
  int decodedEmbedded;
  int viewerTextureHandle;
};

struct M3dViewerMeshInfo
{
  bool valid;
  bool hasGeometry;
  int vertices;
  int triangles;
  int indexCount;
  int bones;
  int skinWeights;
  int gpuReady;
  math::vec3 boundsMin;
  math::vec3 boundsMax;
  math::vec3 boundsSize;
  float boundsRadius;
};

struct M3dViewerState
{
  static const int OBJECT_ID = 1;

  int mesh;
  // one for each part of the mesh that has its own material
  int partMaterials[editorCore::MATERIAL_EDITOR_MAX_MATERIALS];
  int partMaterialCount;
  int texture;
  int object;
  int selectedAction;
  char filepath[512];
  bool animLoop;
  bool animPlaying;
  bool showBrowseWindow;
  bool showDebugBounds;
  bool showDebugNormals;
  bool showDebugSkeleton;
  bool showLightDebug;
  bool showXyGrid;
  bool importFixUpAxis;
  char pathInput[512];
  char browseDir[512];
  // the open folder and the models in it; no folder: ""
  char folder[512];
  char folderFilter[128];
  ImVector<editorCore::ListedFile> folderModels;
  char status[768];
  math::vec3 camTarget;
  float camDistance;
  int keyLight;
  float lightYaw;
  float lightPitch;
  float lightDistance;
  float lightIntensity;
  bool lightCastShadows;
  editorCore::MaterialEditor matEd;
};

void m3dViewerInit(M3dViewerState& state);
void m3dViewerShutdown(M3dViewerState& state);
void m3dViewerSetupScene(M3dViewerState& state);
void m3dViewerUnload(M3dViewerState& state);
bool m3dViewerLoad(M3dViewerState& state, const char* path, int actionIndex);
// the models of a folder and of those inside it, for the list to choose from
void m3dViewerOpenFolder(M3dViewerState& state, const char* path);
void m3dViewerSetPlaying(M3dViewerState& state, bool playing);
float m3dViewerMaxCameraDistance(const M3dViewerState& state);
// the materials as they are in the editor onto the mesh
void m3dViewerApplyMaterials(M3dViewerState& state);
bool m3dViewerSetAction(M3dViewerState& state, int actionIndex);
void m3dViewerSetStatus(M3dViewerState& state, const char* message);
void m3dViewerFrameModel(M3dViewerState& state);
void m3dViewerResetCamera(M3dViewerState& state);
void m3dViewerSetCameraDistance(M3dViewerState& state, float distance);
void m3dViewerHandleCamera(M3dViewerState& state);
// `top`: the height of the menu bar
void m3dViewerDrawViewGizmos(M3dViewerState& state, float top);
void m3dViewerApplyLight(const M3dViewerState& state);
float m3dViewerLightOrbitDistance(const M3dViewerState& state);
void m3dViewerTick(M3dViewerState& state, float dt);
bool m3dViewerGetMeshInfo(int mesh, M3dViewerMeshInfo& out);
bool m3dViewerGetTextureReport(const M3dViewerState& state,
                                   M3dViewerTextureReport& out);
void m3dViewerFormatLoadStatus(int mesh, char* out, int outSize);
void m3dViewerFormatTextureReport(const M3dViewerState& state,
                                      char* out,
                                      int outSize);

#endif
