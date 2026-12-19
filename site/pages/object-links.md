# Object links

A link joins two objects and says how they belong together: a pressure plate that opens a door, a guard and the posts of its patrol, a switch and the lights it turns on. The game reads the links to know what acts on what, so the same code works for every plate and door in every level.

A link has:

- a **tag**, a word of yours that says what it means: `"opens"`, `"patrol"`, `"powers"`. There is only one kind of link; the tag is what tells them apart.
- a **direction**: `0` for a link that goes both ways, `1` for one that goes from A to B. A plate that opens a door goes from the plate to the door; two rooms joined by a corridor go both ways.

Both objects have to be in the same object graph: two objects of one spawned `.og` file, or two objects made in code. Links are saved in an [object graph file](og-file-format.md#links), or made while the game runs with `gdk::link::createLink`.

A link is known to your code by a **handle**, a number above `0`. Links made with `createLink` get one at once; links loaded from a file get one the first time a function gives it to you, such as `objectLinks` or `findLinksByTag`.

### Making and changing links

| Function | Description |
|----------|-------------|
| `int gdk::link::createLink(int objectA, int objectB, const char* tag = "", int dir = 0)` | Join `objectA` and `objectB` with a link that has this tag and direction. Returns the link's handle, or `0` when either object doesn't exist or the two are not in the same object graph. |
| `void gdk::link::deleteLink(int linkHandle)` | Remove the link; the two objects stay. The handle is free again, so don't use it after this. Works for links loaded from a file too. |
| `void gdk::link::setLinkTag(int linkHandle, const char* tag)` | Change what the link means. `NULL` is the same as `""`. |
| `const char* gdk::link::linkTag(int linkHandle)` | The link's tag; `""` for none, or for a handle that isn't a link. |
| `void gdk::link::setLinkDir(int linkHandle, int dir)` | `0` to make it go both ways, any other value to make it go from A to B. |
| `int gdk::link::linkDir(int linkHandle)` | The link's direction: `0` both ways, else from A to B. |
| `int gdk::link::linkObjectA(int linkHandle)` | The object at the link's A end, the one it goes from. `0` for a handle that isn't a link. |
| `int gdk::link::linkObjectB(int linkHandle)` | The object at the link's B end, the one it goes to. |

### Asking about links

Reading links changes nothing. A function that gives you an object doesn't take it off the list or move on to the next one: ask the same thing twice and you get the same answer. Links change only when you call `createLink`, `deleteLink`, `setLinkTag` or `setLinkDir`, or when their objects go.

The functions below are all about one question: **which objects is this object linked to?** They differ in three ways.

**Which tag.** You give a tag, and only links with that tag count. An empty tag, `""` or `NULL`, counts the links of every tag.

**Which way.** A link from A to B has two ends, so seen from an object, a link either goes **out** of it (it is A, the one the link goes from) or comes **in** to it (it is B, the one the link goes to):

| Function | Seen from the object, it gives | Links that go both ways |
|----------|--------------------------------|-------------------------|
| `objectLinked` | the other end of every link, out or in | counted |
| `objectLinkedOut` | the objects its links go **to**: it is their A, they are its B | not counted |
| `objectLinkedIn` | the objects whose links come **to it**: it is their B, they are its A | not counted |

**How many.** Without `First`, a function fills a list you give it and returns how many it put there. With `First`, it returns one object, the first one the list would have started with, or `0` when there is none. Use `First` when an object has only one link of a tag, such as the one door a plate opens.

#### An example

A level has a pressure plate, two doors and a lamp, linked like this:

```
plate --opens--> doorLeft
plate --opens--> doorRight
plate --lights-- lamp          (both ways)
```

What each function gives, and why (the `gdk::link::` is left out to keep the lines short):

```cpp
int ids[8];
objectLinked(plate, "opens", ids, 8);    // 2: doorLeft, doorRight  both "opens" links, either way
objectLinked(plate, "", ids, 8);         // 3: doorLeft, doorRight, lamp  every tag
objectLinkedOut(plate, "opens", ids, 8); // 2: doorLeft, doorRight  the plate is A on both: they go out of it
objectLinkedIn(plate, "opens", ids, 8);  // 0  no "opens" link comes to the plate
objectLinkedIn(doorLeft, "opens", ids, 8);  // 1: plate  the link comes in to the door
objectLinkedOut(doorLeft, "opens", ids, 8); // 0  the door's link doesn't go out of it

objectLinkedOutFirst(plate, "opens");    // doorLeft, the first of the two; asked again, doorLeft again
objectLinkedInFirst(doorRight, "opens"); // plate
objectLinkedFirst(lamp, "lights");       // plate  both ways counts here
objectLinkedOutFirst(lamp, "lights");    // 0  a both-ways link is neither out nor in
```

To go through every door one by one, take the whole list with `objectLinkedOut` and loop over it: calling `objectLinkedOutFirst` again gives the same first door each time.

#### The functions

| Function | Description |
|----------|-------------|
| `int gdk::link::objectLinked(int object, const char* tag, int* outIds, int maxIds)` | Puts in `outIds` the objects at the other end of `object`'s links with this tag, whichever way the links go, and returns how many. At most `maxIds` are given: make the list as long as the most links you expect. |
| `int gdk::link::objectLinkedOut(int object, const char* tag, int* outIds, int maxIds)` | The same, but only the links that go **out of** `object`, from it to another: the objects it points to. A plate gives the doors it opens. Links that go both ways are left out. |
| `int gdk::link::objectLinkedIn(int object, const char* tag, int* outIds, int maxIds)` | The same, but only the links that come **in to** `object` from another: the objects that point to it. A door gives the plates that open it. Links that go both ways are left out. |
| `int gdk::link::objectLinkedFirst(int object, const char* tag)` | The first object `objectLinked` would give, or `0` when there is none. Nothing is used up: it gives the same object every time. |
| `int gdk::link::objectLinkedOutFirst(int object, const char* tag)` | The first object `objectLinkedOut` would give: the first object `object` points to, or `0`. The same object every time. |
| `int gdk::link::objectLinkedInFirst(int object, const char* tag)` | The first object `objectLinkedIn` would give: the first object that points to `object`, or `0`. The same object every time. |
| `int gdk::link::objectLinks(int object, const char* tag, int* outHandles, int maxHandles)` | The links themselves rather than the objects at their ends, as handles, in both directions: for when you want to change or delete them, or look at each link's ends and direction with `linkObjectA`, `linkObjectB` and `linkDir`. |
| `int gdk::link::findLinksByTag(const char* tag, int* linkHandles, int maxLinks)` | Every link with this tag, as handles, without starting from an object. Here the tag is needed. It only finds links between objects made in code: links inside a spawned object graph are found from their objects with the functions above. |

The lists keep the order the links were made in, or saved in the file.

### Examples

A plate opens every door it points to:

```cpp
int doors[8];
const int count = gdk::link::objectLinkedOut(plate, "opens", doors, 8);
for (int i = 0; i < count; ++i) {
  openDoor(doors[i]);
}
```

A door asks which plate opens it:

```cpp
const int plate = gdk::link::objectLinkedInFirst(door, "opens");
if (plate == 0) {
  // nothing opens this door: it opens with a key
}
```

A guard walks a patrol, each post pointing to the next. The guard keeps the post it is walking to, and asks for the one after it when it gets there:

```cpp
// when the guard reaches its post
int next = gdk::link::objectLinkedOutFirst(guard.post, "patrol");
if (next == 0) {
  next = guard.firstPost; // the last post: back to the start
}
guard.post = next;
```

Changing which door the plate opens: the link to `doorLeft` goes, and a link to `cellarDoor` comes:

```cpp
int links[8];
const int count = gdk::link::objectLinks(plate, "opens", links, 8);
for (int i = 0; i < count; ++i) {
  if (gdk::link::linkObjectB(links[i]) == doorLeft) {
    gdk::link::deleteLink(links[i]);
  }
}
gdk::link::createLink(plate, cellarDoor, "opens", 1);
```
