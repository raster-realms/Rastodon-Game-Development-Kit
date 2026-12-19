#ifndef GDK_CONFIG_H_
#define GDK_CONFIG_H_

#ifdef __cplusplus

namespace gdk {

/// The settings the GDK starts with (gdk::initGDKConfig); what is left 0 or
/// NULL takes its default.
struct Config
{
  /// The window's width; 1280 if 0.
  int width;
  /// The window's height; 720 if 0.
  int height;
  /// The window's title; "GDK" if NULL.
  const char* title;
  /// The game's asset list, in the data folder; none if NULL or "".
  const char* assetsFile;
  /// Where the game's files are, from the folder the game is started in; "./data/" if NULL.
  const char* dataDir;
  /// How the picture is made, a pipeline file in the data folder; the built-in simple pipeline if NULL or "".
  const char* pipeline;
  /// A file the log is also written into, from the folder the game is started in, made anew each start; none if NULL or "".
  const char* logFile;
};

} // namespace gdk

#endif

#endif
