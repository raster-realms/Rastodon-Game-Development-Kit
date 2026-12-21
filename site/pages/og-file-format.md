# Object graph file format

An object graph is a group of objects saved together, with their places, what they look like, their shapes, their lights and how they are linked. It is kept in an `.og` file in the data folder's `ogs` folder, and you load one into the scene with `gdk::og::appendOg`: see [Object graphs](object-graphs.md).

An `.og` file is JSON. You don't have to write one by hand, but knowing what is in it helps when you read one, fix one, or make one with a script of your own.

## What they are for

Anything you would rather place and tune than build in code:

| Use | What the graph holds |
|-----|----------------------|
| **A level** | The whole place: the ground, the walls, the props, the lights, the [rooms](#rooms) that say what can be seen from where, and markers for where things start. Load it when the level starts and clear it when it ends. |
| **A part of a level** | A room, a street, a stretch of road. A big world is several graphs, loaded with `gdk::og::openOg` and `readOg` a little each frame while the player is still elsewhere, and cleared when they are far away. |
| **A prop made of parts** | A lamp post with its lamp and light, a car with its wheels, a table with what is on it. The parts [hang from each other](#an-object), so moving the top one moves them all. Placed [inside other graphs](#a-graph-inside-a-graph) many times, a change to it shows everywhere. |
| **A prefab** | Something made once and spawned again and again as it comes and goes: an enemy, a pickup, a door, a burst of sparks. Load it once (or [preload it](object-graphs.md)), spawn it with `gdk::og::appendOg` whenever one is needed, and put it in its place through `gdk::og::objectForOg`. |
| **Gameplay set up as data** | [Properties](#properties) say what an object is for (`"role": "door"`, `"speed": 2.5`), and [links](#links) say what acts on what (a plate that `opens` a door). The game reads them, so the game's rules stay in code while what is where stays in the file. |
| **Markers and paths** | Empty objects where the player starts, where enemies appear or where the camera stands; [curves](splines.md) for paths to follow; [nav meshes](nav-meshes.md) for characters to find their way. |
| **A test scene** | A few objects to try a model, a material or a light in, without touching the game's levels. |

A small one, a table with a lamp standing on it:

```json
{
  "objects": [
    {
      "id": [1, 0, "table.og"],
      "name": "table",
      "transform": { "pos": [0, 0, 0] },
      "drawinst": { "*": { "type": "mesh", "args": ["table"] } },
      "collider": { "*": { "type": "box_collider", "args": [[0.8, 0.5, 0.4]] } }
    },
    {
      "id": [2, 0, "table.og"],
      "name": "lamp",
      "parent_obj": [1, 0, "table.og"],
      "transform": { "pos": [0.3, 0, 0.8], "rot": [0, 0, 45] },
      "drawinst": { "*": { "type": "mesh", "args": ["lamp"] } },
      "props": { "role": "light switch", "power": 60 }
    }
  ],
  "links": []
}
```

## The parts

| Part | What it holds |
|------|---------------|
| `objects` | The objects, each with its place and what it has. |
| `links` | Links between two of the objects: see [Links](#links) below. |
| `visibility_graph` | The rooms the graph's space is split into: see [Rooms](#rooms) below. |
| Asset parts | The same parts as an [asset file](asset-file-format.md): `preloads`, `textures`, `meshes`, `materials` and the rest. They load before the objects, so a graph can bring the models and materials it uses with it. |

Only `objects` is needed; it can be an empty list.

## An object

| Field | What it is |
|-------|------------|
| `id` | The object's number in this graph, then `0`, then the graph's file. The numbers only have to differ inside one file. |
| `name` | Its name, as `gdk::object::queryObjectsByName` finds it. |
| `parent_obj` | The `id` of the object it hangs from. It moves with its parent, and its place is from its parent. Without it, the object hangs from the graph's root. |
| `type` | `4` for an object that moves while the game runs. Leave it out for one that stays where it is. |
| `transform` | Where it is: `pos` its position; `rot` its turn, as three angles in degrees (around x, then y, then z) or as a quaternion of four numbers; `scale` a 3×3 matrix of nine numbers, `[1,0,0, 0,1,0, 0,0,1]` for none. |
| `drawinst` | What is drawn for it: see [What is drawn](#what-is-drawn) below. |
| `collider` | Its shape for [collision](collision.md) and [physics](physics.md): see [Colliders](#colliders) below. |
| `props` | Values of your own: see [Properties](#properties) below. |
| `og_instance` | Another object graph placed here: see [A graph inside a graph](#a-graph-inside-a-graph) below. |
| `light_ctl` | A light: its `color`, `intensity`, `range` and so on, as in [Lights](lights.md). `area_id` puts it in one of the graph's [rooms](#rooms); `"active_globally": true` lights it everywhere. |
| `spline` | A curve, as in [Splines](splines.md). |
| `path_follower` | Something that moves along a curve, as in [Path followers](path-followers.md). |
| `nav_mesh` | Ground that characters can find their way on, as in [Nav meshes](nav-meshes.md). |

Only `id` is needed. An object with nothing else is an empty point in space, useful as a parent, a spawn point or a marker.

## What is drawn

`drawinst` holds one entry, under the key `"*"`. Its `type` says what is drawn:

| Type | `args` and other fields |
|------|-------------------------|
| `mesh` | `args`: the model's name from an asset file, then `true` if it is animated with bones. `fix_up_axis`: `true` for a model made with y pointing up. |
| `primitive` | `args`: `"box"` with its width, height and depth, `"sphere"` with its size, or `"cube"` with its size. Drawn in the default material. |
| `billboard` | A picture that faces the camera. `args`: its size. `texture`: the texture's name. `mode`: `"facing"` to face the camera fully, `"axis_z"` to turn only around the up axis, like a tree (`"axis_y"` does the same). `use_texture_aspect`: `true` to keep the picture's shape. |
| `text_label` | Text in the world. `text`, `color` (four numbers, 0 to 1), `mode` as for a billboard, `fixed_screen_size`: `true` for text that stays the same size however far it is. |

Any of them can have `materials`, a list of material names to draw it with instead of its own, and `"disabled": true`, to keep it in the file but not draw it.

## Colliders

`collider` also holds one entry, under `"*"`. Its `type` and `args`:

| Type | `args` |
|------|--------|
| `box_collider` | `[[x, y, z]]`: half the box's size along each axis. |
| `sphere_collider` | `[[r, r, r]]`: the sphere's radius. |
| `cylinder_collider` | `[[r, r, height]]`: the radius, and the height along z. |
| `proxy` | `[true]`: the shape is the object's model. |
| `container` | `[]`: no shape of its own; it holds the shapes of the objects that hang from it. |

## Properties

`props` holds values of your own, by name. A value can be a number, a text, or three numbers:

```json
"props": { "role": "door", "speed": 2.5, "opens_to": [0, 0, 3] }
```

Read them with `gdk::object::objectProp`, `objectPropText` and `objectPropVec`, and set them with `setObjectProp`, `setObjectPropText` and `setObjectPropVec`. They are how a graph tells the game what its objects are for.

## Links

Each link joins two objects of the same graph:

```json
"links": [
  { "A": [3, 0, "room.og"], "B": [7, 0, "room.og"], "link_tag": "opens", "dir": 1 }
]
```

`A` and `B` are the two objects' `id`s. `link_tag` says what the link means; it is yours to name. `dir` is `0` for a link that goes both ways, and `1` for one that goes from A to B. The game finds them with the functions in [Object links](object-links.md).

## Rooms

`visibility_graph` splits the graph's space into rooms, boxes that say what can be seen from where. Each room lists the rooms it opens into:

```json
"visibility_graph": {
  "areas": [
    { "id": 1, "name": "hall", "bounds_min": [0, 0, 0], "bounds_max": [20, 10, 5], "neighbors": [2] },
    { "id": 2, "name": "kitchen", "bounds_min": [18, 0, 0], "bounds_max": [30, 10, 5], "neighbors": [1] }
  ]
}
```

| Field | What it is |
|-------|------------|
| `id` | The room's number, above `0`. A light's `area_id` and the `neighbors` lists name rooms by it. |
| `name` | Its name, for you to know it by. |
| `bounds_min`, `bounds_max` | The box's two opposite corners, in the graph's own space: the box moves, turns and scales with the object the graph is placed on. |
| `neighbors` | The rooms you can see into from this one, through a door, a window or an opening. List it on both rooms. |

When the camera is in a room, that room and its neighbours are the ones that can be seen. A light with an `area_id` shines only while its room is one of them, so the lamps of a closed-off wing cost nothing:

```json
{
  "id": [9, 0, "house.og"],
  "name": "kitchen lamp",
  "transform": { "pos": [24, 5, 4] },
  "light_ctl": { "color": [1, 0.9, 0.7], "intensity": 2, "range": 8, "area_id": 2 }
}
```

When the camera is in no room at all, every room can be seen. The sun is never kept to a room.

Room numbers are shared by all the graphs in the scene: two graphs that both have a room `1` share one room. Give the graphs you load together different numbers. The game asks about rooms, or makes its own, with the functions in [Visibility rooms and portals](visibility-rooms-and-portals.md).

## A graph inside a graph

An object with `og_instance` places a whole other graph there, which moves, turns and scales with it:

```json
{
  "id": [5, 0, "street.og"],
  "name": "lamp post 1",
  "transform": { "pos": [12, 4, 0] },
  "og_instance": { "og": "props/lamp_post.og" }
}
```

`og` is the graph's path, from the `ogs` folder or from the data folder, as for `gdk::og::appendOg`. Build a street from one lamp post placed many times, and a change to the lamp post shows in every one. The inner graph is loaded first, and once: every place that uses it shares it.

A graph can't hold itself, not even through others: when `a.og` holds `b.og` and `b.og` holds `a.og` again, the inner one is left out and [the log](log.md) says which file did it.

## Files beside the graph

What a graph makes for itself, such as baked data, goes in a folder beside it with the same name: `ogs/city.og` keeps its files in `ogs/city/`. Keep that folder with the `.og` file when you copy or move it.
