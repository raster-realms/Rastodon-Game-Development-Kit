# Log

The log is what the GDK and the engine say while your game runs, as lines of text: what they load, and what went wrong. When something doesn't work, a file that isn't there or a mistake in a pipeline, the log says what it is and where.

```
Compiling ./shaders/my_game/water.frag...
Render pipeline pipelines/my.json: pass "lights" needs the texture "screen_albedo2".
```

## Where you see it

| Where the game runs | Where the log goes |
|---------------------|--------------------|
| Windows, Linux, Mac | The console: the window or terminal the game was started from. On Windows, a console window opens beside the game. |
| Web | The browser's console, in its developer tools. |

The lines are written straight away, one by one, so the log has everything up to the moment a game stops, even when it crashes.

## A log file

The log can also go into a file, to keep it, or to read it when the game is started without a console. Name the file in the config:

```cpp
gdk::Config cfg = {};
cfg.logFile = "game_log.txt"; // beside the game, made anew each start
gdk::initGDKConfig(&cfg);
```

The file is made before anything else, so it has the whole start. If it can't be made, in a folder that doesn't exist for example, the game starts anyway, and the log says so.

To start another file while the game runs, or to stop writing into one:

| Function | Description |
|----------|-------------|
| `int gdk::setLogFile(const char* path)` | Writes the log also into this file, its path from the folder the game is started in. The file is made anew: what was in it is gone. `NULL` or `""` stops writing into a file. Returns `0` if the file can't be made. |

```cpp
gdk::setLogFile("level2_log.txt"); // from now on, into this file
gdk::setLogFile(NULL);             // the console only
```

The console still gets every line too. A web game can't have a log file: `setLogFile` returns `0` there.
