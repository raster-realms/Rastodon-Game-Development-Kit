# Object graphs

Object graphs (`.og` files) spawn a group of objects into the active scene: **append** to load, **clear** to destroy by handle. What is in the file is in [Object graph file format](og-file-format.md).

Each object graph you spawn is known by a **handle**, a number above `0`, which you give back to clear it. The same file can be spawned many times: each spawn is a copy of its own, with its own handle. The file is read once and kept, so spawning it again is quick.

| Function | Description |
|----------|-------------|
| `int gdk::og::appendOg(const char* path)` | Read the graph, if it isn't read yet, with the models and materials it brings, and spawn its objects into the scene, its links and [rooms](og-file-format.md#rooms) with them. Returns the spawn's handle, or `0` when there is no such file or it can't be read; [the log](log.md) says which. |
| `int gdk::og::objectForOg(int handle)` | The object the spawn hangs from: everything it spawned moves, turns and scales with it. Place the graph with `gdk::object::positionObject` and the other object functions, or hang it from another object with `gdk::object::setObjectParent`. `0` for a handle that isn't a spawn. It is the spawn's: remove it with `clearOg`, not `deleteObject`. |
| `void gdk::og::clearOg(int handle)` | Remove everything that spawn put in the scene: its objects, their links and the objects that hang from them. The handle is free again. The file stays read, ready for the next spawn. |

`path` is from the `ogs` folder (`enemy.og`), or from the data folder (`ogs/enemy.og`) when it isn't there. The `.og` at the end can be left out. Clear a graph with `gdk::og::clearOg`, not by deleting its objects one by one with `gdk::object::deleteObject`: only `clearOg` frees its handle.

```cpp
const int og = gdk::og::appendOg("enemy.og");
gdk::object::positionObject(gdk::og::objectForOg(og), gdk::Vec3(12.0f, 4.0f, 0.0f));
// ...
gdk::og::clearOg(og);
```

To load a graph over several frames, open a reader and ask it for a few things each frame. A thing is one file, asset, object or link. Nothing is spawned while reading, and nothing is read on its own.

| Function | Description |
|----------|-------------|
| `int gdk::og::openOg(const char* path)` | Open a reader for the graph at `path`, found as for `appendOg`. Nothing is read yet. Returns the reader's handle, or `0` when there is no such file. |
| `int gdk::og::readOg(int reader, int count)` | Read the next `count` things: a file, an asset, an object or a link each. Returns how many were read; `0` when everything is read, and the graph is ready to spawn. Keep `count` small to keep each frame short, larger to finish sooner. |
| `int gdk::og::spawnOg(int reader)` | Spawn the graph, as `appendOg` does, and close the reader. Whatever is not read yet is read first, in this frame. Returns the spawn's handle, to clear it with `clearOg`, or `0`. |
| `void gdk::og::closeOg(int reader)` | Close a reader without spawning, such as when the player leaves before the loading is done. |

```cpp
// when the loading screen starts
reader = gdk::og::openOg("city.og");

// every frame of it
if (gdk::og::readOg(reader, 5) == 0) {
  city = gdk::og::spawnOg(reader);
}
```

To have a graph ready before its first spawn, list it in the `preloads` of an asset file. Its assets and its objects are loaded with that file; nothing is spawned.

```json
"preloads": ["./assets.json", "./ogs/enemy.og"]
```
