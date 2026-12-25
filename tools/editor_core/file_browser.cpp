#include "./file_browser.h"
#include "./editor_icons.h"

#include <engine/platf.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace editorCore {
namespace {

enum FileBrowserColumn
{
  FILE_BROWSER_COL_NAME = 0,
  FILE_BROWSER_COL_SIZE = 1,
  FILE_BROWSER_COL_DATE = 2
};

static const FileBrowser* sSortBrowser = NULL;
static const ImGuiTableSortSpecs* sSortSpecs = NULL;

static int
pathIcmp(const char* a, const char* b)
{
  if (a == NULL || b == NULL) {
    return a == b ? 0 : (a == NULL ? -1 : 1);
  }
  return platf::stricmp(a, b);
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
matchExtension(const char* name, const char* extensions)
{
  if (extensions == NULL || extensions[0] == '\0') {
    return true;
  }
  if (name == NULL) {
    return false;
  }

  const char* dot = strrchr(name, '.');
  if (dot == NULL) {
    return false;
  }

  const char* p = extensions;
  while (*p != '\0') {
    while (*p == ' ' || *p == ';' || *p == ',') {
      ++p;
    }
    if (*p == '\0') {
      break;
    }

    const char* start = p;
    while (*p != '\0' && *p != ';' && *p != ',' && *p != ' ') {
      ++p;
    }

    const int extLen = (int)(p - start);
    if (extLen <= 0 || extLen >= 32) {
      continue;
    }

    char tmp[32] = {};
    memcpy(tmp, start, (size_t)extLen);
    tmp[extLen] = '\0';
    if (tmp[0] == '.') {
      if (pathIcmp(dot, tmp) == 0) {
        return true;
      }
    } else if (pathIcmp(dot + 1, tmp) == 0) {
      return true;
    }
  }
  return false;
}

static void
joinPath(char* out, int outSize, const char* dir, const char* name)
{
  if (out == NULL || outSize <= 0 || dir == NULL || name == NULL) {
    return;
  }

  const int dirLen = (int)strlen(dir);
  if (dirLen > 0 && (dir[dirLen - 1] == '\\' || dir[dirLen - 1] == '/')) {
    snprintf(out, (size_t)outSize, "%s%s", dir, name);
  } else {
    snprintf(out, (size_t)outSize, "%s%c%s", dir, platf::path_separator(), name);
  }
}

static void
browseGoUp(char* dir, int dirSize)
{
  if (dir == NULL || dirSize <= 0 || dir[0] == '\0') {
    return;
  }

  char* slash = strrchr(dir, '\\');
  char* slashFwd = strrchr(dir, '/');
  if (slashFwd != NULL && (slash == NULL || slashFwd > slash)) {
    slash = slashFwd;
  }
  if (slash != NULL && slash > dir) {
    *slash = '\0';
  }
}

static void
copyBounded(char* dst, int dstSize, const char* src)
{
  if (dst == NULL || dstSize <= 0) {
    return;
  }
  if (src == NULL) {
    dst[0] = '\0';
    return;
  }
  strncpy(dst, src, (size_t)dstSize - 1);
  dst[dstSize - 1] = '\0';
}

static void
formatSize(char* out, int outSize, uint64_t size, bool isDir)
{
  if (out == NULL || outSize <= 0) {
    return;
  }
  if (isDir) {
    copyBounded(out, outSize, "");
    return;
  }
  if (size < 1024ull) {
    snprintf(out, (size_t)outSize, "%llu B", (unsigned long long)size);
  } else if (size < 1024ull * 1024ull) {
    snprintf(out, (size_t)outSize, "%.1f KB", (double)size / 1024.0);
  } else if (size < 1024ull * 1024ull * 1024ull) {
    snprintf(out, (size_t)outSize, "%.1f MB", (double)size / (1024.0 * 1024.0));
  } else {
    snprintf(
      out, (size_t)outSize, "%.1f GB", (double)size / (1024.0 * 1024.0 * 1024.0));
  }
}

static void
formatDate(char* out, int outSize, time_t modified)
{
  if (out == NULL || outSize <= 0) {
    return;
  }
  if (modified <= 0) {
    copyBounded(out, outSize, "");
    return;
  }

  const struct tm* local = localtime(&modified);
  if (local == NULL || strftime(out, (size_t)outSize, "%Y-%m-%d %H:%M", local) == 0) {
    out[0] = '\0';
  }
}

static int
entrySortCmp(const void* lhs, const void* rhs)
{
  const int ia = *(const int*)lhs;
  const int ib = *(const int*)rhs;
  if (sSortBrowser == NULL) {
    return ia - ib;
  }

  const FileBrowserEntry& a = sSortBrowser->entries[ia];
  const FileBrowserEntry& b = sSortBrowser->entries[ib];

  const bool aParent = strcmp(a.name, "..") == 0;
  const bool bParent = strcmp(b.name, "..") == 0;
  if (aParent != bParent) {
    return aParent ? -1 : 1;
  }
  if (a.isDir != b.isDir) {
    return a.isDir ? -1 : 1;
  }

  int delta = 0;
  int column = FILE_BROWSER_COL_NAME;
  ImGuiSortDirection dir = ImGuiSortDirection_Ascending;
  if (sSortSpecs != NULL && sSortSpecs->SpecsCount > 0) {
    column = (int)sSortSpecs->Specs[0].ColumnUserID;
    dir = sSortSpecs->Specs[0].SortDirection;
  }

  switch (column) {
    case FILE_BROWSER_COL_SIZE:
      if (a.size < b.size) {
        delta = -1;
      } else if (a.size > b.size) {
        delta = 1;
      }
      break;
    case FILE_BROWSER_COL_DATE:
      if (a.modified < b.modified) {
        delta = -1;
      } else if (a.modified > b.modified) {
        delta = 1;
      }
      break;
    case FILE_BROWSER_COL_NAME:
    default:
      delta = pathIcmp(a.name, b.name);
      break;
  }

  if (delta == 0) {
    delta = pathIcmp(a.name, b.name);
  }
  if (dir == ImGuiSortDirection_Descending) {
    delta = -delta;
  }
  return delta;
}

static void
pushEntry(FileBrowser& browser,
           const char* name,
           bool isDir,
           uint64_t size,
           time_t modified)
{
  FileBrowserEntry entry = {};
  copyBounded(entry.name, (int)sizeof(entry.name), name);
  entry.isDir = isDir;
  entry.size = isDir ? 0 : size;
  entry.modified = modified;
  browser.entries.push_back(entry);
}

static void
addEntry(const platf::folder_entry& entry, void* user)
{
  FileBrowser& browser = *(FileBrowser*)user;
  if (entry.is_folder || matchExtension(entry.name, browser.extensions)) {
    pushEntry(browser, entry.name, entry.is_folder, (uint64_t)entry.size, (time_t)entry.modified);
  }
}

static void
scanDirectory(FileBrowser& browser)
{
  browser.entries.clear();
  browser.visible.clear();
  copyBounded(browser.listedDir, (int)sizeof(browser.listedDir), browser.directory);
  copyBounded(browser.listedExt, (int)sizeof(browser.listedExt), browser.extensions);

  if (browser.directory[0] == '\0') {
    return;
  }

  // (nothing is above a drive's own folder)
  const char* slash = strpbrk(browser.directory, "/\\");
  const bool above = slash != NULL && slash[1] != '\0';
  if (platf::list_folder(browser.directory, addEntry, &browser) && above) {
    pushEntry(browser, "..", true, 0, 0);
  }
}

static void
rebuildVisible(FileBrowser& browser)
{
  browser.visible.clear();
  for (int i = 0; i < browser.entries.size(); ++i) {
    const FileBrowserEntry& entry = browser.entries[i];
    if (strcmp(entry.name, "..") == 0 ||
        strContainsI(entry.name, browser.filter)) {
      browser.visible.push_back(i);
    }
  }

  if (browser.visible.size() > 1) {
    sSortBrowser = &browser;
    qsort(browser.visible.Data,
          (size_t)browser.visible.size(),
          sizeof(int),
          entrySortCmp);
    sSortBrowser = NULL;
  }
}

static void
firstExtension(const char* extensions, char* out, int outSize)
{
  if (out == NULL || outSize <= 0) {
    return;
  }
  out[0] = '\0';
  if (extensions == NULL) {
    return;
  }

  const char* p = extensions;
  while (*p == ' ' || *p == ';' || *p == ',') {
    ++p;
  }
  if (*p == '\0') {
    return;
  }

  char tmp[32] = {};
  int n = 0;
  if (*p != '.' && n + 1 < (int)sizeof(tmp)) {
    tmp[n++] = '.';
  }
  while (*p != '\0' && *p != ';' && *p != ',' && *p != ' ' &&
         n + 1 < (int)sizeof(tmp)) {
    tmp[n++] = *p++;
  }
  tmp[n] = '\0';
  copyBounded(out, outSize, tmp);
}

static bool
confirmSavePath(FileBrowser& browser)
{
  if (browser.filename[0] == '\0') {
    return false;
  }

  char name[260] = {};
  copyBounded(name, (int)sizeof(name), browser.filename);
  if (strrchr(name, '.') == NULL && browser.extensions[0] != '\0') {
    char ext[32] = {};
    firstExtension(browser.extensions, ext, (int)sizeof(ext));
    const int nameLen = (int)strlen(name);
    const int extLen = (int)strlen(ext);
    if (extLen > 0 && nameLen + extLen < (int)sizeof(name)) {
      memcpy(name + nameLen, ext, (size_t)extLen + 1);
    }
  }

  joinPath(browser.selectedPath,
            (int)sizeof(browser.selectedPath),
            browser.directory,
            name);
  return browser.selectedPath[0] != '\0';
}

} // namespace

void
fileBrowserInit(FileBrowser& browser,
                  const char* startDir,
                  const char* extensions,
                  const char* title)
{
  browser.open = false;
  browser.saveMode = false;
  browser.offersFolder = false;
  browser.folderChosen = false;
  browser.entries.clear();
  browser.visible.clear();
  browser.filter[0] = '\0';
  browser.selectedPath[0] = '\0';
  browser.filename[0] = '\0';
  browser.listedDir[0] = '\0';
  browser.listedExt[0] = '\0';
  copyBounded(browser.title, (int)sizeof(browser.title),
               title != NULL ? title : "Browse files");
  copyBounded(browser.directory, (int)sizeof(browser.directory), startDir);
  copyBounded(browser.extensions, (int)sizeof(browser.extensions), extensions);
}

static const char*
fileIcon(const char* name)
{
  static const struct
  {
    const char* ext;
    const char* icon;
  } kinds[] = { { ".m3d", ICON_MESH },    { ".obj", ICON_MESH },    { ".og", ICON_TREE },     { ".png", ICON_TEXTURE },
                { ".jpg", ICON_TEXTURE }, { ".bmp", ICON_TEXTURE }, { ".tga", ICON_TEXTURE }, { ".spline", ICON_SPLINE },
                { ".wav", ICON_SOUND },   { ".ogg", ICON_SOUND },   { ".glsl", ICON_CODE },   { ".vs", ICON_CODE },
                { ".fs", ICON_CODE },     { ".gs", ICON_CODE } };
  const char* ext = strrchr(name, '.');
  for (int i = 0; ext != NULL && i < (int)(sizeof(kinds) / sizeof(kinds[0])); ++i) {
    if (strcmp(ext, kinds[i].ext) == 0) {
      return kinds[i].icon;
    }
  }
  return ICON_NEW;
}

bool
fileBrowserDraw(FileBrowser& browser, bool asModal)
{
  if (!browser.open) {
    return false;
  }

  bool chosen = false;
  browser.folderChosen = false;
  const char* title =
    browser.title[0] != '\0' ? browser.title : "Browse files";

  ImGui::SetNextWindowSize(ImVec2(640.0f, 460.0f), ImGuiCond_FirstUseEver);
  if (asModal) {
    if (!ImGui::IsPopupOpen(title)) {
      ImGui::OpenPopup(title);
    }
    if (!ImGui::BeginPopupModal(title, &browser.open, 0)) {
      return false;
    }
  } else if (!ImGui::Begin(title, &browser.open)) {
    ImGui::End();
    return false;
  }

  if (ImGui::Button(ICON_UP " Up")) {
    browseGoUp(browser.directory, (int)sizeof(browser.directory));
  }
  ImGui::SameLine();
  if (ImGui::Button(ICON_REFRESH " Refresh")) {
    browser.listedDir[0] = '\0';
  }
  ImGui::SameLine();
  if (browser.extensions[0] != '\0') {
    ImGui::TextDisabled("%s", browser.extensions);
    ImGui::SameLine();
  }
  ImGui::TextUnformatted(browser.directory);

  ImGui::SetNextItemWidth(-1.0f);
  ImGui::InputTextWithHint("##filter", ICON_SEARCH " Filter names", browser.filter,
                           sizeof(browser.filter));

  if (strcmp(browser.listedDir, browser.directory) != 0 ||
      strcmp(browser.listedExt, browser.extensions) != 0) {
    scanDirectory(browser);
  }

  const float footer =
    browser.saveMode
      ? ImGui::GetFrameHeightWithSpacing() * 2.0f + ImGui::GetStyle().ItemSpacing.y
      : ImGui::GetFrameHeightWithSpacing();
  const ImGuiTableFlags tableFlags =
    ImGuiTableFlags_Resizable | ImGuiTableFlags_Sortable |
    ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersOuter |
    ImGuiTableFlags_BordersV | ImGuiTableFlags_ScrollY |
    ImGuiTableFlags_ColumnsWidthStretch;

  if (browser.entries.empty() && browser.directory[0] != '\0' &&
      strcmp(browser.listedDir, browser.directory) == 0) {
    ImGui::TextUnformatted("Cannot read this folder.");
  }

  if (ImGui::BeginTable("file_browser_table",
                        3,
                        tableFlags,
                        ImVec2(0.0f, -footer))) {
    ImGui::TableSetupColumn("Name",
                            ImGuiTableColumnFlags_DefaultSort |
                              ImGuiTableColumnFlags_WidthStretch,
                            -1.0f,
                            (ImU32)FILE_BROWSER_COL_NAME);
    ImGui::TableSetupColumn("Size",
                            ImGuiTableColumnFlags_WidthFixed,
                            90.0f,
                            (ImU32)FILE_BROWSER_COL_SIZE);
    ImGui::TableSetupColumn("Modified",
                            ImGuiTableColumnFlags_WidthFixed,
                            140.0f,
                            (ImU32)FILE_BROWSER_COL_DATE);
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableHeadersRow();

    ImGuiTableSortSpecs* specs = ImGui::TableGetSortSpecs();
    sSortSpecs = specs;
    rebuildVisible(browser);
    if (specs != NULL) {
      specs->SpecsDirty = false;
    }
    sSortSpecs = NULL;

    ImGuiListClipper clipper;
    clipper.Begin(browser.visible.size());
    while (clipper.Step()) {
      for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
        const FileBrowserEntry& entry =
          browser.entries[browser.visible[row]];
        ImGui::PushID(browser.visible[row]);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();

        char label[280] = {};
        if (entry.isDir) {
          snprintf(label, sizeof(label), ICON_OPEN " %s", entry.name);
        } else {
          snprintf(label, sizeof(label), "%s %s", fileIcon(entry.name), entry.name);
        }

        if (ImGui::Selectable(label,
                              false,
                              ImGuiSelectableFlags_SpanAllColumns |
                                ImGuiSelectableFlags_AllowDoubleClick)) {
          if (entry.isDir) {
            if (strcmp(entry.name, "..") == 0) {
              browseGoUp(browser.directory, (int)sizeof(browser.directory));
            } else {
              char next[512] = {};
              joinPath(next,
                        (int)sizeof(next),
                        browser.directory,
                        entry.name);
              copyBounded(browser.directory, (int)sizeof(browser.directory), next);
            }
          } else if (browser.saveMode) {
            copyBounded(browser.filename,
                         (int)sizeof(browser.filename),
                         entry.name);
            if (ImGui::IsMouseDoubleClicked(0) && confirmSavePath(browser)) {
              chosen = true;
            }
          } else {
            joinPath(browser.selectedPath,
                      (int)sizeof(browser.selectedPath),
                      browser.directory,
                      entry.name);
            chosen = true;
          }
        }

        ImGui::TableNextColumn();
        char sizeText[32] = {};
        formatSize(sizeText, (int)sizeof(sizeText), entry.size, entry.isDir);
        ImGui::TextUnformatted(sizeText);

        ImGui::TableNextColumn();
        char dateText[32] = {};
        formatDate(dateText, (int)sizeof(dateText), entry.modified);
        ImGui::TextUnformatted(dateText);
        ImGui::PopID();
      }
    }
    ImGui::EndTable();
  }

  if (browser.saveMode) {
    ImGui::SetNextItemWidth(-1.0f);
    const bool enter =
      ImGui::InputTextWithHint("##save_name",
                               "File name",
                               browser.filename,
                               sizeof(browser.filename),
                               ImGuiInputTextFlags_EnterReturnsTrue);
    if (ImGui::Button(ICON_SAVE " Save") || enter) {
      if (confirmSavePath(browser)) {
        chosen = true;
      }
    }
    ImGui::SameLine();
  }
  if (browser.offersFolder) {
    if (ImGui::Button(ICON_OPEN " Open this folder")) {
      copyBounded(browser.selectedPath, (int)sizeof(browser.selectedPath), browser.directory);
      browser.folderChosen = true;
      chosen = true;
    }
    ImGui::SameLine();
  }
  if (ImGui::Button(ICON_CLOSE " Close")) {
    browser.open = false;
  }

  if (asModal) {
    ImGui::EndPopup();
  } else {
    ImGui::End();
  }
  return chosen;
}

static void
listFolder(ImVector<ListedFile>& out, const char* dir, const char* extensions, int inFolder, int depth)
{
  FileBrowser folder = {};
  fileBrowserInit(folder, dir, extensions, NULL);
  scanDirectory(folder);
  for (int i = 0; i < folder.entries.size(); ++i) {
    const FileBrowserEntry& entry = folder.entries[i];
    ListedFile file = {};
    if (strcmp(entry.name, "..") == 0 || strlen(dir) + strlen(entry.name) + 2 > sizeof(file.path)) {
      continue;
    }
    joinPath(file.path, (int)sizeof(file.path), dir, entry.name);
    file.inFolder = inFolder;
    if (!entry.isDir) {
      out.push_back(file);
    } else if (depth < 16) { // (a link can lead back to a folder above)
      listFolder(out, file.path, extensions, inFolder, depth + 1);
    }
  }
}

// a folder's own files before those of the folders in it
static int
listedFileCmp(const void* lhs, const void* rhs)
{
  const char* a = ((const ListedFile*)lhs)->path;
  const char* b = ((const ListedFile*)rhs)->path;
  while (true) {
    const size_t partA = strcspn(a, "/\\");
    const size_t partB = strcspn(b, "/\\");
    const bool lastA = a[partA] == '\0';
    const bool lastB = b[partB] == '\0';
    if (lastA != lastB) {
      return lastA ? -1 : 1;
    }
    if (lastA || partA != partB || strncmp(a, b, partA) != 0) {
      return pathIcmp(a, b);
    }
    a += partA + 1;
    b += partB + 1;
  }
}

void
listFiles(ImVector<ListedFile>& out, const char* dir, const char* extensions)
{
  out.clear();
  const int length = (int)strlen(dir);
  const bool slash = length > 0 && (dir[length - 1] == '/' || dir[length - 1] == '\\');
  listFolder(out, dir, extensions, slash ? length : length + 1, 0);
  if (out.size() > 1) {
    qsort(out.Data, (size_t)out.size(), sizeof(ListedFile), listedFileCmp);
  }
}

bool
nameContains(const char* name, const char* part)
{
  return strContainsI(name, part);
}

} // namespace editorCore
