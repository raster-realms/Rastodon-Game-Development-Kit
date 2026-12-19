# Types

The GDK's math types, in `gdk/gdk_types.h`. Every GDK function that takes or returns a position, a rotation or a colour uses these types.

| Type | What it holds | Used for |
|------|---------------|----------|
| `gdk::Vec2` | Two numbers: `x`, `y` | Points on the screen, texture coordinates. |
| `gdk::Vec3` | Three numbers: `x`, `y`, `z` | Positions, directions and sizes in the 3D world. |
| `gdk::Vec4` | Four numbers: `x`, `y`, `z`, `w` | Colours: `x` is red, `y` green, `z` blue and `w` alpha (how see-through it is), each from 0 to 1. |
| `gdk::Quat` | Four numbers: `x`, `y`, `z`, `w` | A rotation, stored as a quaternion. A new `Quat` is `0, 0, 0, 1`, which means "not rotated". |
| `gdk::Basis` | A `Vec3` called `pos`, a `Quat` called `rot` and a `Vec3` called `scale` | Where something is, how it is turned and how big it is, all together. A new `Basis` is at `0, 0, 0`, not rotated, with a scale of `1, 1, 1`. |

For example, to put an object 5 units up and paint it red:

```cpp
gdk::object::positionObject(box, gdk::Vec3(0.0f, 0.0f, 5.0f));
gdk::material::setMaterialColor(boxMaterial, gdk::Vec4(1.0f, 0.0f, 0.0f, 1.0f));
```

These types only hold numbers. They have no math of their own: you can't add two `gdk::Vec3`s or get the length of one. For math, use the math library you like (glm, for example), and convert between its types and the GDK's. The next part shows how to make that conversion happen by itself.

## Using your own math library

Say your game uses glm, and its positions are `glm::vec3`. Without any help, every call to the GDK needs a conversion by hand:

```cpp
glm::vec3 p = ...;
gdk::object::positionObject(ship, gdk::Vec3(p.x, p.y, p.z));
```

You can teach the GDK's types to convert to and from glm's, so that you can pass a `glm::vec3` straight in, and get one straight back. It takes two steps.

**1. Write the conversions in a header of your game.** The GDK's types have a placeholder inside them for code of yours: a macro, `GDK_VEC3_EXTRA` for `Vec3`. Whatever you define the macro as is copied into the type. Here it adds two things to `gdk::Vec3`: a way to be made from a `glm::vec3`, and a way to turn into one.

```cpp
// my_gdk_config.h, in your game
#include <glm/glm.hpp>

#define GDK_VEC3_EXTRA                                     \
  Vec3(const glm::vec3& v) : x(v.x), y(v.y), z(v.z) {}      \
  operator glm::vec3() const { return glm::vec3(x, y, z); }
```

**2. Tell the GDK where that header is.** Set `GDK_USER_CONFIG` to its name, in your CMake file. The GDK then includes your header before it defines its types.

```cmake
target_compile_definitions(my_game PRIVATE GDK_USER_CONFIG="my_gdk_config.h")
```

Now glm and the GDK work together:

```cpp
gdk::object::positionObject(ship, glm::vec3(1, 2, 3));   // a glm::vec3 goes in
glm::vec3 where = gdk::object::objectPosition(ship);     // a glm::vec3 comes out
```

The other types have the same placeholders: `GDK_VEC2_EXTRA`, `GDK_VEC4_EXTRA`, `GDK_QUAT_EXTRA` and `GDK_BASIS_EXTRA`.

Things to know:

- **It is fast.** A conversion copies two to four numbers. You won't notice it.
- **Keep your header outside the GDK's folder.** You could write the macros straight into `gdk/gdk_types.h`, but a newer GDK would overwrite your changes.
- **Only add constructors and functions.** Don't add new fields (variables) to the types. The engine expects each type to be exactly its numbers and nothing else; a bigger type would break it.
- **Write the type you want.** `glm::vec3 where = gdk::object::objectPosition(ship);` converts, but `auto where = ...` keeps the GDK's type, and glm math on it won't compile.
