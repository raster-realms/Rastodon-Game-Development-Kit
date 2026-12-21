#include "./gdk.h"
#include "./gdk_internal.h"

// (never NULL, unlike that of an empty string)
static const char*
text_of(const structs::string& str)
{
  return str.cstr() != NULL ? str.cstr() : "";
}

const data::m3d_loader::mesh_metadata*
gdk_rt::m3d_metadata_for(int meshId)
{
  if (meshId <= 0 || meshId >= MAX_GDK_MESHES || !state().mesh_has_m3d_meta[meshId]) {
    return NULL;
  }
  return &state().mesh_m3d_meta[meshId];
}

int
gdk::m3d::textureCount(int mesh)
{
  const ::data::m3d_loader::mesh_metadata* meta = gdk_rt::m3d_metadata_for(mesh);
  return meta != NULL ? (int)meta->textures.size() : 0;
}

int
gdk::m3d::getTexture(int mesh, int index, Texture& texture)
{
  if (index < 0 || index >= textureCount(mesh)) {
    return 0;
  }
  const ::data::m3d_loader::texture_desc& desc =
    gdk_rt::m3d_metadata_for(mesh)->textures[index];
  texture.name = text_of(desc.name);
  texture.width = desc.width;
  texture.height = desc.height;
  texture.channels = desc.channels;
  texture.pixels = desc.pixels;
  return 1;
}

int
gdk::m3d::materialCount(int mesh)
{
  const ::data::m3d_loader::mesh_metadata* meta = gdk_rt::m3d_metadata_for(mesh);
  return meta != NULL ? (int)meta->materials.size() : 0;
}

int
gdk::m3d::getMaterial(int mesh, int index, Material& material)
{
  if (index < 0 || index >= materialCount(mesh)) {
    return 0;
  }
  const ::data::m3d_loader::material_desc& desc =
    gdk_rt::m3d_metadata_for(mesh)->materials[index];
  material.name = text_of(desc.name);
  material.propertyCount = (int)desc.properties.size();
  return 1;
}

int
gdk::m3d::getMaterialProperty(int mesh, int material, int index, Property& property)
{
  if (material < 0 || material >= materialCount(mesh)) {
    return 0;
  }
  const ::data::m3d_loader::material_desc& desc =
    gdk_rt::m3d_metadata_for(mesh)->materials[material];
  if (index < 0 || index >= (int)desc.properties.size()) {
    return 0;
  }
  const ::data::m3d_loader::material_property_desc& prop = desc.properties[index];
  property.key = text_of(prop.key);
  property.color = ::math::vec4(0.0f);
  property.number = 0.0f;
  property.texture = -1;
  switch (prop.kind) {
    case ::data::m3d_loader::M3D_PROP_COLOR:
      property.kind = PROPERTY_COLOR;
      property.color = prop.color;
      break;
    case ::data::m3d_loader::M3D_PROP_UINT:
      property.kind = PROPERTY_INT;
      property.number = (float)prop.uint_value;
      break;
    case ::data::m3d_loader::M3D_PROP_TEXTURE_MAP:
      property.kind = PROPERTY_TEXTURE;
      property.texture = prop.texture.valid ? prop.texture.index : -1;
      break;
    default:
      property.kind = PROPERTY_FLOAT;
      property.number = prop.scalar;
      break;
  }
  return 1;
}
