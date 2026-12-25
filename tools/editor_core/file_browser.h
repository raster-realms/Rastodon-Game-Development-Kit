#ifndef TOOLS_EDITOR_CORE_FILE_BROWSER_H_
#define TOOLS_EDITOR_CORE_FILE_BROWSER_H_

#include <imgui.h>
#include <stdint.h>
#include <time.h>

namespace editorCore {

struct FileBrowserEntry
{
  char name[260];
  bool isDir;
  uint64_t size;
  time_t modified;
};

struct FileBrowser
{
  bool open;
  char title[64];
  char directory[512];
  char filter[128];
  char extensions[128];
  char selectedPath[512];
  char filename[260];
  bool saveMode;
  bool offersFolder; // has a button that chooses the folder shown...
  bool folderChosen; // ...and then selectedPath is that folder
  ImVector<FileBrowserEntry> entries;
  ImVector<int> visible;
  char listedDir[512];
  char listedExt[128];
};

void fileBrowserInit(FileBrowser& browser,
                       const char* startDir,
                       const char* extensions,
                       const char* title);
bool fileBrowserDraw(FileBrowser& browser, bool asModal = false);

struct ListedFile
{
  char path[512];
  int inFolder; // path + inFolder is the path from the listed folder on
};

// the files with one of the extensions in a folder and those inside it, sorted
void listFiles(ImVector<ListedFile>& out, const char* dir, const char* extensions);
bool nameContains(const char* name, const char* part); // small and capital letters alike

} // namespace editorCore

#endif
