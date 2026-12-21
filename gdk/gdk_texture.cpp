#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/data/memstore/memstore.h>
#include <engine/game/game.h>
#include <engine/platf.h>
#include <engine/scene/visual/core/m3d_material.h>
#include <platforms/gles/common/texture.h>

#include <GL/glew.h>

static int
register_texture_key(const ::structs::string& key)
{
  if (game_instance == NULL || game_instance->assets == NULL) {
    return 0;
  }

  const _size storeIndex = game_instance->assets->textures.find_index(key);
  if (storeIndex == cNPOS) {
    return 0;
  }

  ::data::texture_ref texRef(game_instance->assets, storeIndex, cNPOS);
  ::gl::texture* tex = texRef.get_texture();
  if (tex == NULL) {
    return 0;
  }

  const int handle = gdk_rt::alloc_texture_handle();
  if (handle == 0) {
    return 0;
  }

  gdk_rt::runtime_state& rs = gdk_rt::state();
  rs.textures[handle] = tex;
  rs.texture_owned[handle] = true;
  rs.texture_store_ids[handle] = storeIndex;
  rs.texture_keys[handle] = key;
  rs.texture_assets[handle] = NULL;
  return handle;
}

static ::structs::string
alloc_texture_key(const char* prefix)
{
  char keyBuf[64];
  static int texSerial = 0;
  ::platf::snprintf(keyBuf, sizeof(keyBuf), "%s_%d", prefix, ++texSerial);
  return ::structs::string(keyBuf);
}

int
gdk::texture::findTexture(const char* name)
{
  if (name == NULL || name[0] == '\0') {
    return 0;
  }

  gdk_rt::ensure_runtime();
  gdk_rt::runtime_state& rs = gdk_rt::state();
  for (int i = 1; i < gdk_rt::MAX_GDK_TEXTURES; ++i) {
    if (rs.textures[i] != NULL && rs.texture_keys[i] == name) {
      return i;
    }
  }
  if (game_instance == NULL || game_instance->assets == NULL) {
    return 0;
  }
  return register_texture_key(::structs::string(name));
}

int
gdk::texture::loadTexture(const char* filename)
{
  if (filename == NULL || filename[0] == '\0' ||
      !::platf::fileExists(filename)) {
    return 0;
  }

  gdk_rt::ensure_runtime();
  if (game_instance == NULL || game_instance->assets == NULL) {
    return 0;
  }

  const ::structs::string key = alloc_texture_key("__gdk_tex_file");
  if (!game_instance->assets->load_texture(
        key, ::structs::string(filename), NULL)) {
    mLOG(::platf::log_type::WARNING,
         "GDK: gdk::texture::loadTexture could not load \"%s\".",
         filename);
    return 0;
  }

  return register_texture_key(key);
}

int
gdk::texture::createTextureFromPixels(const char* name,
                          int width,
                          int height,
                          int channels,
                          const uint8_t* pixels)
{
  if (name == NULL || width <= 0 || height <= 0 || channels < 1 ||
      channels > 4 || pixels == NULL) {
    return 0;
  }

  gdk_rt::ensure_runtime();
  if (game_instance == NULL || game_instance->assets == NULL) {
    return 0;
  }

  GLint format = GL_RGBA;
  GLint internalFormat = GL_RGBA;
  switch (channels) {
    case 1:
      format = GL_RED;
      internalFormat = GL_R8;
      break;
    case 2:
      format = GL_RG;
      internalFormat = GL_RG8;
      break;
    case 3:
      format = GL_RGB;
      internalFormat = GL_RGB8;
      break;
    case 4:
    default:
      format = GL_RGBA;
      internalFormat = GL_RGBA8;
      break;
  }

  ::gl::texture* tex = new ::gl::texture(name,
                                     (uint32)width,
                                     (uint32)height,
                                     format,
                                     internalFormat,
                                     GL_UNSIGNED_BYTE,
                                     ::gl::texture::tex_params());
  if (tex == NULL) {
    return 0;
  }

  tex->upload_sub_image(
    0, 0, (uint32)width, (uint32)height, (const void*)pixels);

  const ::structs::string key = alloc_texture_key("__gdk_tex_px");
  if (!game_instance->assets->add_texture(key, tex)) {
    mSAFE_DELETE(tex);
    return 0;
  }

  return register_texture_key(key);
}

int
gdk::texture::createTextureFromM3d(int mesh, int m3dTextureIndex)
{
  const ::data::m3d_loader::mesh_metadata* meta = gdk_rt::m3d_metadata_for(mesh);
  if (meta == NULL || m3dTextureIndex < 0 ||
      m3dTextureIndex >= meta->textures.size()) {
    return 0;
  }

  const ::data::m3d_loader::texture_desc& desc = meta->textures[m3dTextureIndex];
  if (desc.pixels == NULL) {
    return 0;
  }

  const int texture = gdk::texture::createTextureFromPixels(desc.name.cstr(),
                                                            desc.width,
                                                            desc.height,
                                                            desc.channels,
                                                            desc.pixels);
  ::gl::texture* tex = gdk_rt::texture_for(texture);
  if (tex != NULL) {
    // smaller copies for far away, or it flickers there
    tex->apply_params(::gl::texture::tex_params(
      GL_REPEAT, GL_REPEAT, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR));
  }
  return texture;
}

void
gdk::texture::deleteTexture(int texture)
{
  if (gdk_rt::texture_for(texture) == NULL) {
    return;
  }

  gdk_rt::runtime_state& rs = gdk_rt::state();
  if (game_instance != NULL && game_instance->assets != NULL &&
      rs.texture_keys[texture] != NULL_STR) {
    game_instance->assets->release_runtime_texture(rs.texture_keys[texture]);
  }

  rs.textures[texture] = NULL;
  rs.texture_owned[texture] = false;
  rs.texture_store_ids[texture] = cNPOS;
  rs.texture_keys[texture] = NULL_STR;
  rs.texture_assets[texture] = NULL;

  // (the store's other textures stay at their places, so the rest of the
  // handles and the materials bound to them stay right)
}

int
gdk::texture::updateTexturePixels(int texture, int width, int height, const uint8_t* pixels)
{
  ::gl::texture* tex = gdk_rt::texture_for(texture);
  if (tex == NULL || pixels == NULL || width <= 0 || height <= 0 || (int)tex->width() != width ||
      (int)tex->height() != height) {
    return 0;
  }
  tex->upload_sub_image(0, 0, (uint32)width, (uint32)height, (const void*)pixels);
  return 1;
}

int
gdk::texture::updateTextureArea(int texture, int x, int y, int width, int height, const uint8_t* pixels)
{
  ::gl::texture* tex = gdk_rt::texture_for(texture);
  if (tex == NULL || pixels == NULL || x < 0 || y < 0 || width <= 0 || height <= 0 || x + width > (int)tex->width() ||
      y + height > (int)tex->height()) {
    return 0;
  }
  tex->upload_sub_image((uint32)x, (uint32)y, (uint32)width, (uint32)height, (const void*)pixels);
  return 1;
}

int
gdk::texture::textureExist(int texture)
{
  return gdk_rt::texture_for(texture) != NULL ? 1 : 0;
}

int
gdk::texture::textureCount(void)
{
  gdk_rt::ensure_runtime();
  int count = 0;
  const gdk_rt::runtime_state& rs = gdk_rt::state();
  for (int i = 1; i < gdk_rt::MAX_GDK_TEXTURES; ++i) {
    if (rs.textures[i] != NULL) {
      ++count;
    }
  }
  return count;
}

int
gdk::texture::textureAt(int index)
{
  if (index < 0) {
    return 0;
  }
  gdk_rt::ensure_runtime();
  const gdk_rt::runtime_state& rs = gdk_rt::state();
  int n = 0;
  for (int i = 1; i < gdk_rt::MAX_GDK_TEXTURES; ++i) {
    if (rs.textures[i] == NULL) {
      continue;
    }
    if (n == index) {
      return i;
    }
    ++n;
  }
  return 0;
}

const char*
gdk::texture::textureName(int texture)
{
  ::gl::texture* tex = gdk_rt::texture_for(texture);
  if (tex == NULL) {
    return "";
  }
  const gdk_rt::runtime_state& rs = gdk_rt::state();
  if (texture > 0 && texture < gdk_rt::MAX_GDK_TEXTURES &&
      rs.texture_keys[texture].getLength() > 0) {
    return rs.texture_keys[texture].cstr();
  }
  const char* name = tex->name.cstr();
  return name != NULL ? name : "";
}

void
gdk::texture::setMaterialTexture(int material, const char* uniform, int texture, int unit)
{
  ::scene::visual::material* mat = gdk_rt::material_for(material);
  if (mat == NULL || uniform == NULL || texture <= 0 ||
      texture >= gdk_rt::MAX_GDK_TEXTURES) {
    return;
  }

  gdk_rt::runtime_state& rs = gdk_rt::state();
  if (rs.texture_store_ids[texture] == cNPOS ||
      game_instance == NULL || game_instance->assets == NULL) {
    return;
  }

  ::data::texture_ref texRef(game_instance->assets,
                           rs.texture_store_ids[texture],
                           cNPOS);
  ::gl::texture_binding binding(texRef, (_size)unit);
  mat->vars.set_texmap(::structs::string(uniform), binding);
  ::scene::visual::complete_m3d_material(mat);
}

void
gdk::light::setSkyTexture(int texture)
{
  if (global_settings == NULL) {
    return;
  }
  global_settings->rendering.sky_texture = NULL;
  if (texture <= 0 || texture >= gdk_rt::MAX_GDK_TEXTURES || game_instance == NULL ||
      game_instance->assets == NULL) {
    return;
  }
  gdk_rt::runtime_state& rs = gdk_rt::state();
  if (rs.texture_store_ids[texture] == cNPOS) {
    return;
  }
  ::data::texture_ref texRef(game_instance->assets, rs.texture_store_ids[texture], cNPOS);
  global_settings->rendering.sky_texture = texRef.get_texture();
}

void
gdk::light::setProceduralSky(int on, const gdk::Vec3& zenith, const gdk::Vec3& horizon,
                             const gdk::Vec3& sun, const gdk::Vec3& towardsSun)
{
  if (global_settings == NULL) {
    return;
  }
  auto& r = global_settings->rendering;
  r.sky_procedural = on != 0;
  const gdk::Vec3* from[4] = { &zenith, &horizon, &sun, &towardsSun };
  float* to[4] = { r.sky_zenith, r.sky_horizon, r.sky_sun, r.sky_sun_dir };
  for (int k = 0; k < 4; ++k) {
    to[k][0] = from[k]->x;
    to[k][1] = from[k]->y;
    to[k][2] = from[k]->z;
  }
}

void
gdk::light::setWaterPlane(int on, float level, const gdk::Vec3& colour, float clarity)
{
  if (global_settings == NULL) {
    return;
  }
  auto& r = global_settings->rendering;
  r.water_plane = on != 0;
  r.water_level = level;
  r.water_colour[0] = colour.x;
  r.water_colour[1] = colour.y;
  r.water_colour[2] = colour.z;
  r.water_clarity = clarity > 0.05f ? clarity : 0.05f;
}

void
gdk::light::setRetroPicture(int across, int down, float fill)
{
  if (global_settings == NULL) {
    return;
  }
  auto& r = global_settings->rendering;
  const bool on = across > 0 && down > 0;
  r.retro_size[0] = on ? across : 0;
  r.retro_size[1] = on ? down : 0;
  r.retro_fill = fill > 0.05f && fill < 1.0f ? fill : 1.0f;
}

void
gdk::light::setPictureBlur(float amount)
{
  if (global_settings != NULL) {
    global_settings->rendering.picture_blur = amount > 0.0f ? (amount < 1.0f ? amount : 1.0f) : 0.0f;
  }
}

void
gdk::light::setPictureFront(float within, float dark)
{
  if (global_settings != NULL) {
    global_settings->rendering.picture_front = within > 0.0f ? within : 0.0f;
    global_settings->rendering.picture_dark = dark > 0.0f ? (dark < 1.0f ? dark : 1.0f) : 0.0f;
  }
}

void
gdk::light::setPictureTone(const PictureTone& tone)
{
  if (global_settings == NULL) {
    return;
  }
  auto& t = global_settings->rendering.tone;
  t.brightness = tone.brightness;
  t.contrast = tone.contrast;
  t.saturation = tone.saturation;
  t.warmth = tone.warmth;
  t.tint = tone.tint;
  t.blacks = tone.blacks;
  t.vignette = tone.vignette;
  t.levels = tone.levels;
  const float dark[3] = { tone.shadows.x, tone.shadows.y, tone.shadows.z };
  const float bright[3] = { tone.lights.x, tone.lights.y, tone.lights.z };
  for (int i = 0; i < 3; ++i) {
    t.shadows[i] = dark[i];
    t.lights[i] = bright[i];
  }
}
