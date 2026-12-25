#include "./viewer_ui.h"
#include "../editor_core/editor_icons.h"
#include "../editor_core/editor_theme.h"
#include "../editor_core/file_browser.h"
#include "../editor_core/material_editor.h"
#include "./viewer.h"

#include <engine/data/m3d/m3d_loader.h>
#include <engine/data/objects/object.h>
#include <engine/platf.h>
#include <engine/scene/scene.h>
#include <engine/scene/visual/core/drawlist.h>
#include <engine/scene/visual/meshes/meshinstance.h>
#include <gdk/gdk.h>
#include <gdk/gdk_internal.h>

#include <imgui.h>
#include <stdio.h>
#include <string.h>

static editorCore::FileBrowser sFileBrowser;
static bool sFileBrowserInited = false;

static void
drawBrowseWindow(M3dViewerState& state)
{
  if (!sFileBrowserInited) {
    editorCore::fileBrowserInit(sFileBrowser, state.browseDir, ".m3d", "Browse files");
    sFileBrowser.offersFolder = true;
    sFileBrowserInited = true;
  }

  sFileBrowser.open = state.showBrowseWindow;
  if (sFileBrowser.open && sFileBrowser.directory[0] == '\0' &&
      state.browseDir[0] != '\0') {
    strncpy(sFileBrowser.directory,
            state.browseDir,
            sizeof(sFileBrowser.directory) - 1);
    sFileBrowser.directory[sizeof(sFileBrowser.directory) - 1] = '\0';
  }

  if (editorCore::fileBrowserDraw(sFileBrowser)) {
    strncpy(state.pathInput,
            sFileBrowser.selectedPath,
            sizeof(state.pathInput) - 1);
    state.pathInput[sizeof(state.pathInput) - 1] = '\0';
    strncpy(state.browseDir,
            sFileBrowser.directory,
            sizeof(state.browseDir) - 1);
    state.browseDir[sizeof(state.browseDir) - 1] = '\0';
    if (sFileBrowser.folderChosen) {
      m3dViewerOpenFolder(state, sFileBrowser.selectedPath);
      sFileBrowser.open = false;
    } else if (m3dViewerLoad(state, sFileBrowser.selectedPath, 0)) {
      sFileBrowser.open = false;
    }
  }

  state.showBrowseWindow = sFileBrowser.open;
}

namespace {

static void
drawMaterialProperty(int mesh, const gdk::m3d::Property& prop)
{
  switch (prop.kind) {
    case gdk::m3d::PROPERTY_COLOR:
      ImGui::Text("%s: (%.3f, %.3f, %.3f, %.3f)",
                  prop.key,
                  prop.color.x,
                  prop.color.y,
                  prop.color.z,
                  prop.color.w);
      break;
    case gdk::m3d::PROPERTY_FLOAT:
      ImGui::Text("%s: %.4f", prop.key, prop.number);
      break;
    case gdk::m3d::PROPERTY_INT:
      ImGui::Text("%s: %.0f", prop.key, prop.number);
      break;
    case gdk::m3d::PROPERTY_TEXTURE: {
      gdk::m3d::Texture tex;
      if (gdk::m3d::getTexture(mesh, prop.texture, tex)) {
        ImGui::Text("%s: texture[%d] %s (%dx%d) decoded:%s",
                    prop.key,
                    prop.texture,
                    tex.name,
                    tex.width,
                    tex.height,
                    tex.pixels != NULL ? "yes" : "NO");
      } else {
        ImGui::Text("%s: a texture that is not in the file", prop.key);
      }
      break;
    }
    default:
      ImGui::Text("%s", prop.key);
      break;
  }
}

static void
drawMaterialsPanel(int mesh)
{
  if (gdk::m3d::materialCount(mesh) == 0) {
    ImGui::TextUnformatted("No materials.");
    return;
  }

  gdk::m3d::Material mat;
  for (int mi = 0; gdk::m3d::getMaterial(mesh, mi, mat); ++mi) {
    char label[128];
    snprintf(label, sizeof(label), "[%d] %s##mat_%d", mi, mat.name, mi);
    if (ImGui::TreeNode(label)) {
      ImGui::Text("Index: %d", mi);
      gdk::m3d::Property prop;
      for (int pi = 0; gdk::m3d::getMaterialProperty(mesh, mi, pi, prop); ++pi) {
        drawMaterialProperty(mesh, prop);
      }
      ImGui::TreePop();
    }
  }
}

static void
drawTexturesPanel(int mesh)
{
  if (gdk::m3d::textureCount(mesh) == 0) {
    ImGui::TextUnformatted("No textures in file.");
    return;
  }

  if (ImGui::BeginTable("m3d_textures", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
    ImGui::TableSetupColumn("Index");
    ImGui::TableSetupColumn("Name");
    ImGui::TableSetupColumn("Size");
    ImGui::TableSetupColumn("Channels");
    ImGui::TableSetupColumn("Decoded");
    ImGui::TableHeadersRow();

    gdk::m3d::Texture tex;
    for (int ti = 0; gdk::m3d::getTexture(mesh, ti, tex); ++ti) {
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      ImGui::Text("%d", ti);
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(tex.name);
      ImGui::TableNextColumn();
      ImGui::Text("%dx%d", tex.width, tex.height);
      ImGui::TableNextColumn();
      ImGui::Text("%d", tex.channels);
      ImGui::TableNextColumn();
      if (tex.pixels != NULL) {
        ImGui::TextColored(ImVec4(0.35f, 0.95f, 0.45f, 1.0f), "yes");
      } else {
        ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.3f, 1.0f), "NO");
      }
    }
    ImGui::EndTable();
  }
}

static void
drawActionsPanel(M3dViewerState& state)
{
  if (gdk::anim::clipCount(state.mesh) == 0) {
    ImGui::TextUnformatted("No animation clips.");
    return;
  }

  gdk::anim::Clip selectedAct;
  const bool hasAction =
    gdk::anim::getClip(state.mesh, state.selectedAction, selectedAct) != 0;
  const char* preview = hasAction ? selectedAct.name : "None";

  if (ImGui::BeginCombo("Clip", preview)) {
    gdk::anim::Clip act;
    for (int ai = 0; gdk::anim::getClip(state.mesh, ai, act); ++ai) {
      char item[160];
      snprintf(item,
               sizeof(item),
               "[%d] %s (%d frames, %.2f s)",
               ai,
               act.name,
               act.frames,
               act.seconds);
      const bool selected = ai == state.selectedAction;
      if (ImGui::Selectable(item, selected)) {
        m3dViewerSetAction(state, ai);
      }
      if (selected) {
        ImGui::SetItemDefaultFocus();
      }
    }
    ImGui::EndCombo();
  }

  const int totalFrames = hasAction ? selectedAct.frames : 0;
  ImGui::Text("Frames: %d", totalFrames);
  if (hasAction) {
    ImGui::Text("Duration: %.2f s", selectedAct.seconds);
  }

  if (ImGui::Button(state.animPlaying ? ICON_PAUSE " Pause" : ICON_PLAY " Play")) {
    m3dViewerSetPlaying(state, !state.animPlaying);
  }
  ImGui::SameLine();
  if (ImGui::Button(ICON_STOP " Stop")) {
    state.animPlaying = false;
    gdk::anim::setClipFrame(state.object, { state.selectedAction, 0.0f });
  }
  ImGui::SameLine();
  if (ImGui::Checkbox("Loop", &state.animLoop)) {
    if (state.animPlaying) {
      m3dViewerSetPlaying(state, true);
    }
  }

  if (totalFrames > 1) {
    float frame = gdk::anim::objectClipFrame(state.object).frame;
    if (ImGui::SliderFloat("Frame", &frame, 0.0f, (float)(totalFrames - 1), "%.2f")) {
      state.animPlaying = false;
      gdk::anim::setClipFrame(state.object, { state.selectedAction, frame });
    }
  }
}

static int
gdkIdForObject(const data::game_object* obj)
{
  if (obj == NULL) {
    return -1;
  }
  const gdk_rt::runtime_state& rs = gdk_rt::state();
  for (int i = 1; i < gdk_rt::MAX_GDK_OBJECTS; ++i) {
    if (rs.objects[i] == obj) {
      return i;
    }
  }
  return -1;
}

static void
countSceneObjects(const ::scene::scene* scene, int& total, int& alive)
{
  total = 0;
  alive = 0;
  if (scene == NULL) {
    return;
  }

  const structs::list<data::game_object*>& objs = scene->objects();
  for (int oi = 0; oi < objs.size(); ++oi) {
    if (objs[oi] == NULL) {
      continue;
    }
    total++;
    if (objs[oi]->is_alive()) {
      alive++;
    }
  }
}

static int
countGdkObjects()
{
  int count = 0;
  const gdk_rt::runtime_state& rs = gdk_rt::state();
  for (int i = 1; i < gdk_rt::MAX_GDK_OBJECTS; ++i) {
    if (rs.objects[i] != NULL) {
      count++;
    }
  }
  return count;
}

static int
countGdkMeshes()
{
  int count = 0;
  const gdk_rt::runtime_state& rs = gdk_rt::state();
  for (int i = 1; i < gdk_rt::MAX_GDK_MESHES; ++i) {
    if (rs.meshes[i] != NULL) {
      count++;
    }
  }
  return count;
}

static void
drawComponentLeaf(const char* name)
{
  ImGui::TreeNodeEx(name,
                    ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen);
}

static bool
objectHasComponents(data::game_object* obj)
{
  if (obj == NULL) {
    return false;
  }
  return !obj->is_alive() || obj->transform().ref() != NULL ||
         obj->drawable_inst().ref() != NULL || obj->light_ctl().ref() != NULL ||
         obj->collider().ref() != NULL || obj->animator().ref() != NULL ||
         obj->sound_ctl().ref() != NULL || obj->trigger().ref() != NULL;
}

static void
drawObjectComponents(data::game_object* obj)
{
  if (obj == NULL) {
    return;
  }
  if (!obj->is_alive()) {
    drawComponentLeaf("dead");
  }
  if (obj->transform().ref() != NULL) {
    drawComponentLeaf("transform");
  }
  if (obj->drawable_inst().ref() != NULL) {
    drawComponentLeaf("drawable");
  }
  if (obj->light_ctl().ref() != NULL) {
    drawComponentLeaf("light");
  }
  if (obj->collider().ref() != NULL) {
    drawComponentLeaf("collider");
  }
  if (obj->animator().ref() != NULL) {
    drawComponentLeaf("animator");
  }
  if (obj->sound_ctl().ref() != NULL) {
    drawComponentLeaf("sound");
  }
  if (obj->trigger().ref() != NULL) {
    drawComponentLeaf("trigger");
  }
}

static void
formatObjectTreeLabel(data::game_object* obj, char* out, int outSize)
{
  if (obj == NULL || out == NULL || outSize <= 0) {
    return;
  }

  const char* objName = obj->name().cstr();
  if (objName == NULL || objName[0] == '\0') {
    objName = "(unnamed)";
  }

  const int gdkId = gdkIdForObject(obj);
  if (gdkId > 0) {
    snprintf(out, (size_t)outSize, ICON_OBJECT " %s (gdk:%d)", objName, gdkId);
  } else {
    snprintf(out, (size_t)outSize, ICON_OBJECT " %s", objName);
  }
}

static void
drawSceneTreeNode(data::game_object* obj, int depth)
{
  if (obj == NULL) {
    return;
  }

  char label[256] = {};
  formatObjectTreeLabel(obj, label, (int)sizeof(label));

  const bool hasComponents = objectHasComponents(obj);
  const bool hasChildren = obj->child_objects().size() > 0;

  ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow;
  if (!hasComponents && !hasChildren) {
    flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
  } else if (depth < 1) {
    flags |= ImGuiTreeNodeFlags_DefaultOpen;
  }

  const bool open = ImGui::TreeNodeEx(label, flags);
  if (hasComponents || hasChildren) {
    if (open) {
      if (hasComponents) {
        drawObjectComponents(obj);
      }
      for (int ci = 0; ci < obj->child_objects().size(); ++ci) {
        drawSceneTreeNode(obj->child_objects()[ci], depth + 1);
      }
      ImGui::TreePop();
    }
  }
}

static void
drawScenePanel(const M3dViewerState& state)
{
  ::scene::scene* scene = gdk_rt::state().scene;
  if (scene == NULL) {
    ImGui::TextUnformatted("Scene not ready.");
    return;
  }

  int sceneTotal = 0;
  int sceneAlive = 0;
  countSceneObjects(scene, sceneTotal, sceneAlive);

  const structs::string sceneId = scene->get_id();
  const char* sceneName = sceneId.cstr();
  if (sceneName == NULL || sceneName[0] == '\0') {
    sceneName = "(unnamed scene)";
  }

  ImGui::Text("Scene: %s", sceneName);
  ImGui::Text("Game objects: %d (%d alive)", sceneTotal, sceneAlive);
  ImGui::Text("GDK objects: %d", countGdkObjects());
  ImGui::Text("GDK meshes: %d", countGdkMeshes());
  if (state.mesh > 0) {
    ImGui::Text("Viewer mesh handle: %d", state.mesh);
  }
  if (gdk::object::objectExist(state.object)) {
    ImGui::Text("Viewer object handle: %d", state.object);
    data::game_object* obj = gdk_rt::object_for(state.object);
    if (obj != NULL) {
      ::scene::visual::drawable_instance* drawable = obj->drawable_inst().ref();
      if (drawable != NULL && drawable->drawlist->ref != NULL) {
        ::scene::visual::drawlist* dl = drawable->drawlist->ref;
        ImGui::Text("Drawlist visible: %d / %d",
                    (int)dl->size_visible(),
                    (int)dl->size());
        ImGui::Text("Skin palette instanced: %s",
                    dl->skin_palette_instanced() ? "yes" : "no");
      } else {
        ImGui::TextUnformatted("Drawlist: not connected");
      }
    }
  }

  ImGui::Separator();
  ImGui::TextUnformatted("Hierarchy");

  data::game_object* root = scene->root_object();
  if (root == NULL) {
    ImGui::TextUnformatted("Empty scene.");
    return;
  }

  if (ImGui::BeginChild("scene_tree", ImVec2(0.0f, 220.0f), true)) {
    drawSceneTreeNode(root, 0);
  }
  ImGui::EndChild();
}

static void
drawMeshContentPanel(const M3dViewerState& state)
{
  if (state.mesh <= 0) {
    ImGui::TextUnformatted("Load an .m3d file to inspect mesh content.");
    return;
  }

  M3dViewerMeshInfo info = {};
  if (!m3dViewerGetMeshInfo(state.mesh, info) || !info.valid) {
    ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.3f, 1.0f),
                       "Mesh handle %d is invalid.",
                       state.mesh);
    return;
  }

  if (!info.hasGeometry) {
    if (info.vertices <= 0) {
      ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "EMPTY FILE");
      ImGui::TextWrapped("No vertices were loaded from this M3D file.");
    } else {
      ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f),
                         "DEGENERATE / INVALID BOUNDS");
      ImGui::TextWrapped(
        "Vertices exist but triangle/bounds data looks unusable (zero-size box).");
    }
    ImGui::Separator();
  }
  ImGui::Text("Vertices: %d", info.vertices);
  ImGui::Text("Triangles: %d", info.triangles);
  ImGui::Text("Indices: %d", info.indexCount);
  ImGui::Text("Bones: %d", info.bones);
  ImGui::Text("Skin weights: %d", info.skinWeights);
  ImGui::Text("Bounds radius: %.4f", info.boundsRadius);
  ImGui::Text("Bounds min: (%.3f, %.3f, %.3f)",
              info.boundsMin.x,
              info.boundsMin.y,
              info.boundsMin.z);
  ImGui::Text("Bounds max: (%.3f, %.3f, %.3f)",
              info.boundsMax.x,
              info.boundsMax.y,
              info.boundsMax.z);
  ImGui::Text("Bounds size: (%.3f, %.3f, %.3f)",
              info.boundsSize.x,
              info.boundsSize.y,
              info.boundsSize.z);

  if (gdk::object::objectExist(state.object)) {
    const math::vec3 pos = gdk::object::objectPosition(state.object);
    ImGui::Text("Object pos: (%.3f, %.3f, %.3f)", pos.x, pos.y, pos.z);
  } else {
    ImGui::TextUnformatted("Object: not spawned");
  }
}

static void
drawModelPanel(M3dViewerState& state)
{
  if (ImGui::Button(ICON_SEARCH " Browse")) {
    state.showBrowseWindow = true;
  }
  ImGui::SameLine();
  if (ImGui::Button(ICON_OPEN " Load path")) {
    if (platf::is_folder(state.pathInput)) {
      m3dViewerOpenFolder(state, state.pathInput);
    } else if (state.pathInput[0] != '\0') {
      m3dViewerLoad(state, state.pathInput, 0);
    } else {
      m3dViewerSetStatus(state, "Enter a path first.");
    }
  }

  ImGui::InputText("Path", state.pathInput, sizeof(state.pathInput));

  bool importChanged = false;
  importChanged |=
    ImGui::Checkbox("Fix up axis (Y-up to Z-up)", &state.importFixUpAxis);
  if (importChanged && state.filepath[0] != '\0') {
    m3dViewerLoad(state, state.filepath, state.selectedAction);
  }

  if (state.status[0] != '\0') {
    ImGui::TextWrapped("%s", state.status);
  }

  if (state.filepath[0] != '\0') {
    ImGui::TextWrapped("File: %s", state.filepath);
  } else {
    ImGui::TextUnformatted("No model loaded.");
  }

  if (state.mesh > 0) {
    ImGui::Text("Clips: %d", gdk::anim::clipCount(state.mesh));
    ImGui::Text("Materials: %d", gdk::m3d::materialCount(state.mesh));
    ImGui::Text("Textures: %d", gdk::m3d::textureCount(state.mesh));
  }
}

// The models of the open folder: a click shows one, and so do the up and down
// arrows from the one shown.
static void
drawFolderWindow(M3dViewerState& state, float top)
{
  bool open = state.folder[0] != '\0';
  if (!open) {
    return;
  }
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos(ImVec2(display.x - 290.0f, top + 120.0f), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize(ImVec2(280.0f, display.y - top - 220.0f), ImGuiCond_FirstUseEver);
  // (the arrows go through the models, not through the window's parts)
  if (ImGui::Begin("Models", &open, ImGuiWindowFlags_NoNavInputs)) {
    ImGui::TextWrapped("%s", state.folder);
    if (ImGui::Button(ICON_REFRESH " Refresh")) {
      m3dViewerOpenFolder(state, state.folder);
    }
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint("##filter", ICON_SEARCH " Filter names", state.folderFilter, sizeof(state.folderFilter));

    int step = 0;
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows) && !ImGui::GetIO().WantTextInput) {
      step = (ImGui::IsKeyPressed(ImGui::GetKeyIndex(ImGuiKey_DownArrow)) ? 1 : 0) - (ImGui::IsKeyPressed(ImGui::GetKeyIndex(ImGuiKey_UpArrow)) ? 1 : 0);
    }

    ImGui::BeginChild("models", ImVec2(0.0f, 0.0f), true, ImGuiWindowFlags_NoNavInputs);
    const char* folderShown = "";
    int folderLength = 0;
    int previous = -1;       // the one listed before
    bool afterShown = false; // the one before is in the viewport
    int chosen = -1;
    for (int i = 0; i < state.folderModels.size(); ++i) {
      const editorCore::ListedFile& model = state.folderModels[i];
      const char* path = model.path + model.inFolder;
      if (!editorCore::nameContains(path, state.folderFilter)) {
        continue;
      }
      int nameAt = (int)strlen(path);
      while (nameAt > 0 && path[nameAt - 1] != '/' && path[nameAt - 1] != '\\') {
        --nameAt;
      }
      if (nameAt != folderLength || strncmp(path, folderShown, (size_t)nameAt) != 0) {
        ImGui::TextDisabled("%.*s", nameAt, path);
        folderShown = path;
        folderLength = nameAt;
      }

      const bool shown = strcmp(model.path, state.filepath) == 0;
      ImGui::PushID(i);
      if (ImGui::Selectable(path + nameAt, shown)) {
        chosen = i;
      }
      ImGui::PopID();
      if ((step > 0 && afterShown) || (step < 0 && shown && previous >= 0)) {
        chosen = step > 0 ? i : previous;
        ImGui::SetScrollHereY();
      }
      afterShown = shown;
      previous = i;
    }
    if (previous < 0) {
      ImGui::TextWrapped(state.folderModels.empty() ? "No .m3d models here." : "No model has that in its name.");
    }
    ImGui::EndChild();
    if (chosen >= 0) {
      m3dViewerLoad(state, state.folderModels[chosen].path, 0);
    }
  }
  ImGui::End();
  if (!open) {
    state.folder[0] = '\0';
  }
}

} // namespace

void
m3dViewerUiDraw(M3dViewerState& state)
{
  float barHeight = 0.0f;
  if (ImGui::BeginMainMenuBar()) {
    barHeight = ImGui::GetWindowSize().y;
    if (ImGui::BeginMenu("File")) {
      if (ImGui::MenuItem(ICON_OPEN " Open a model or a folder...")) {
        state.showBrowseWindow = true;
      }
      ImGui::EndMenu();
    }
    editorCore::theme::menuItem();
    ImGui::EndMainMenuBar();
  }
  ImGui::SetNextWindowPos(ImVec2(10.0f, barHeight + 10.0f), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize(ImVec2(420.0f, 640.0f), ImGuiCond_FirstUseEver);
  if (ImGui::Begin("M3D Viewer", NULL, ImGuiWindowFlags_None)) {
    const ImVec2 at = ImGui::GetWindowPos();
    if (at.y < barHeight) { // (its title stays below the menu bar)
      ImGui::SetWindowPos(ImVec2(at.x, barHeight));
    }
    if (ImGui::CollapsingHeader(ICON_MESH " Model", ImGuiTreeNodeFlags_DefaultOpen)) {
      drawModelPanel(state);
    }

    if (state.mesh > 0 &&
        ImGui::CollapsingHeader(ICON_TEXTURE " Textures", ImGuiTreeNodeFlags_DefaultOpen)) {
      drawTexturesPanel(state.mesh);
    }

    if (ImGui::CollapsingHeader(ICON_LIST " Mesh content", ImGuiTreeNodeFlags_DefaultOpen)) {
      drawMeshContentPanel(state);
    }

    if (ImGui::CollapsingHeader(ICON_TREE " Scene", ImGuiTreeNodeFlags_DefaultOpen)) {
      drawScenePanel(state);
    }

    if (state.mesh > 0) {
      if (ImGui::CollapsingHeader(ICON_ANIMATION " Animation", ImGuiTreeNodeFlags_DefaultOpen)) {
        drawActionsPanel(state);
      }
      if (ImGui::CollapsingHeader(ICON_MATERIAL " Materials", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (editorCore::materialEditorDraw(state.matEd)) {
          m3dViewerApplyMaterials(state);
        }
        ImGui::Separator();
        if (ImGui::TreeNode("M3D source")) {
          drawMaterialsPanel(state.mesh);
          ImGui::TreePop();
        }
      }
    }

    if (ImGui::CollapsingHeader(ICON_EYE " View", ImGuiTreeNodeFlags_DefaultOpen)) {
      ImGui::TextUnformatted("LMB drag: orbit");
      ImGui::TextUnformatted("MMB drag: pan");
      ImGui::TextUnformatted("Wheel: zoom");
      ImGui::Checkbox("Show bounds wireframe", &state.showDebugBounds);
      ImGui::Checkbox("Show normals", &state.showDebugNormals);
      ImGui::Checkbox("Show skeleton", &state.showDebugSkeleton);
      ImGui::Checkbox("Show light frustum", &state.showLightDebug);
      ImGui::Checkbox("Show XY grid", &state.showXyGrid);
      if (state.showDebugBounds) {
        ImGui::TextColored(ImVec4(0.65f, 0.35f, 1.0f, 1.0f),
                           "Violet box = mesh bounds");
      }
      if (state.showDebugNormals) {
        ImGui::TextColored(ImVec4(0.3f, 0.85f, 1.0f, 1.0f),
                           "Cyan lines = vertex normals");
      }
      if (state.showDebugSkeleton) {
        ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.15f, 1.0f),
                           "Orange lines = bone hierarchy");
      }
      if (state.showLightDebug) {
        ImGui::TextColored(ImVec4(0.35f, 1.0f, 0.2f, 1.0f),
                           "Lime frustum = key light volume");
      }
      if (ImGui::SliderFloat("Distance", &state.camDistance, 0.15f, m3dViewerMaxCameraDistance(state), "%.2f", ImGuiSliderFlags_Logarithmic)) {
        m3dViewerSetCameraDistance(state, state.camDistance);
      }
      if (ImGui::Button(ICON_FRAME " Frame model") && state.mesh > 0) {
        m3dViewerFrameModel(state);
      }
      ImGui::SameLine();
      if (ImGui::Button(ICON_CAMERA " Reset camera")) {
        m3dViewerResetCamera(state);
      }
    }

    if (ImGui::CollapsingHeader(ICON_LIGHT " Lighting", ImGuiTreeNodeFlags_DefaultOpen)) {
      bool lightChanged = false;
      lightChanged |= ImGui::DragFloat(
        "Light orbit", &state.lightYaw, 0.15f, -180.0f, 180.0f, "%.1f deg");
      lightChanged |= ImGui::DragFloat(
        "Light elevation", &state.lightPitch, 0.15f, -89.0f, 89.0f, "%.1f deg");
      if (state.mesh > 0) {
        ImGui::Text("Light distance: %.2f (10x bbox)", m3dViewerLightOrbitDistance(state));
      }
      lightChanged |= ImGui::SliderFloat(
        "Light intensity", &state.lightIntensity, 0.0f, 8.0f);
      lightChanged |=
        ImGui::Checkbox("Light shadows", &state.lightCastShadows);
      if (lightChanged) {
        m3dViewerApplyLight(state);
      }
    }
  }
  ImGui::End();

  drawFolderWindow(state, barHeight);
  drawBrowseWindow(state);
  m3dViewerDrawViewGizmos(state, barHeight);
}
