# Textures

A texture is a picture the graphics card draws with: on a material, as the sky, or in the user interface. Each one is known by a **handle**, a number above `0`.

Functions marked **Slow** do real work: they read a file, or copy pixels to the graphics card. Call them while a level loads or a menu is up, not in every frame, and keep the handle they give you. The rest cost next to nothing.

### Getting textures

| Function | Description |
|----------|-------------|
| `int gdk::texture::loadTexture(const char* filename)` | **Slow.** Read a picture file, copy it to the graphics card, and return its handle, or `0` when the file can't be read. The time grows with the picture's size: a big one can take a whole frame or more. Load textures at the start, or list them in an [asset file](asset-file-format.md) so they load with the rest. |
| `int gdk::texture::createTextureFromPixels(const char* name, int width, int height, int channels, const unsigned char* pixels)` | **Slow.** Make a texture from pixels in memory: `width` × `height` of them, row after row, `channels` bytes each: 1 for red only, 2 for red and green, 3 for RGB, 4 for RGBA. They are copied to the graphics card at once, so the memory is yours again when it returns. Returns the handle, or `0`. To change the pixels later, use `updateTexturePixels` or `updateTextureArea` rather than making a new one. |
| `int gdk::texture::createTextureFromM3d(int mesh, int m3dTextureIndex)` | **Slow.** Make a texture from a picture inside a mesh's `.m3d` file, by its index from `gdk::m3d::getTexture`. As `createTextureFromPixels`, and it also makes the texture's smaller copies, so it looks smooth far away. |
| `int gdk::texture::findTexture(const char* name)` | The texture with this name: one from an asset file, or one you made. Returns its handle, or `0` when there is none. It compares the name with every texture's, so find a texture once and keep its handle rather than finding it each frame. |
| `void gdk::texture::deleteTexture(int texture)` | Delete a texture you made or loaded, freeing its memory on the graphics card. Other textures keep their handles. |

### Changing a texture's pixels

These copy new pixels to a texture, keeping its handle, so the materials and the user interface that use it show the new pixels at once. Use them for pictures that change: a minimap, a screen in the game, a painted surface.

| Function | Description |
|----------|-------------|
| `int gdk::texture::updateTexturePixels(int texture, int width, int height, const unsigned char* pixels)` | **Slow for big textures.** Replace all of a texture's pixels, laid out as for `createTextureFromPixels`. `width` and `height` have to be the texture's own; returns `0` when they aren't, `1` when done. The time grows with the size: fine every frame for a small texture, such as 256 × 256, but not for a big one. A texture with smaller copies has them all made again too. |
| `int gdk::texture::updateTextureArea(int texture, int x, int y, int width, int height, const unsigned char* pixels)` | Replace a part of a texture: `width` × `height` pixels from `x`, `y`, the top left of the part. `pixels` holds only that part. Returns `1` when done, `0` when the part doesn't fit inside the texture. Only the part is copied, so when little changes, this is much quicker than `updateTexturePixels`. **Slow** on a texture that has smaller copies (from an `.m3d` file or an asset file): they are all made again, whatever the part's size. |

### Looking textures up

| Function | Description |
|----------|-------------|
| `int gdk::texture::textureExist(int texture)` | `1` if the handle is a texture, `0` if not, or not any more. |
| `const char* gdk::texture::textureName(int texture)` | The texture's name, `""` for a handle that isn't a texture. |
| `int gdk::texture::textureCount(void)` | How many textures there are. It counts them each time it is called. |
| `int gdk::texture::textureAt(int index)` | The handle of the texture at `index`, from `0` to `textureCount() - 1`, to go through them all. It counts up to `index` each time, so going through every texture this way is slow when there are many: do it in a tool or a menu, not every frame. |

### Using a texture on a material

| Function | Description |
|----------|-------------|
| `void gdk::texture::setMaterialTexture(int material, const char* uniform, int texture, int unit)` | Let a material's shader draw with the texture. `uniform` is the name of the shader's sampler (`map_Kd` for the colour of a material from an `.m3d` file), and `unit` the texture unit it reads from, `0` and up, different for each texture of a material. |

Use it with `gdk::material::setMaterialFloat`, `gdk::material::setMaterialVec3` and `gdk::material::setMaterialVec4` to set up a material completely: see [Materials](materials.md).

### Example

A minimap drawn by the game, changed only where the player has been:

```cpp
// at the start: slow, once
static unsigned char map[256 * 256 * 4];
const int minimap = gdk::texture::createTextureFromPixels("minimap", 256, 256, 4, map);

// in a frame: copy only the 8 x 8 pixels around the player
unsigned char spot[8 * 8 * 4];
paintSpot(spot, playerX, playerY);
gdk::texture::updateTextureArea(minimap, playerX - 4, playerY - 4, 8, 8, spot);

// in drawUI
ui.image(minimap, 20.0f, 20.0f, 256.0f, 256.0f);
```
