#include "./gdk.h"
#include "./gdk_internal.h"

#include <engine/data/memstore/memstore.h>
#include <engine/game/game.h>
#include <platforms/gles/common/shaders/shader.h>
#include <platforms/gles/common/shaders/shadercode.h>
#include <platforms/gles/common/shaders/shaderprogram.h>

static ::data::memstore*
gdk_assets()
{
  if (game_instance == NULL) {
    return NULL;
  }
  return game_instance->assets;
}

static ::gl::shader_code*
shader_code_ptr(int handle)
{
  if (handle <= 0 || handle >= gdk_rt::MAX_GDK_SHADER_CODES) {
    return NULL;
  }
  return gdk_rt::state().shader_codes[handle];
}

int
gdk::shader::loadShaderCode(const char* key, const char* filepath, int shaderType)
{
  if (key == NULL || filepath == NULL) {
    return 0;
  }

  ::data::memstore* assets = gdk_assets();
  if (assets == NULL) {
    return 0;
  }

  const GLenum glType =
    shaderType == gdk::shader::SHADER_VERTEX ? GL_VERTEX_SHADER : GL_FRAGMENT_SHADER;
  ::structs::hashmap<::structs::string, ::structs::string> compileDefines;
  const ::structs::string keyStr(key);
  // (a path as in the asset files is from the data folder)
  const ::structs::string pathStr = ::platf::fileExists(filepath) || global_settings == NULL
                                      ? ::structs::string(filepath)
                                      : global_settings->data_dir + filepath;

  if (assets->shader_codes[keyStr] == NULL) {
    if (!assets->load_shader_code(
          keyStr, pathStr, glType, false, compileDefines)) {
      mLOG(::platf::log_type::WARNING,
           "GDK: gdk::shader::loadShaderCode failed for \"%s\".",
           key);
      return 0;
    }
  }

  ::data::stored_resource<::gl::shader_code>** codeRes = assets->shader_codes[keyStr];
  if (codeRes == NULL || (*codeRes)->get() == NULL) {
    return 0;
  }

  const int handle = gdk_rt::alloc_shader_code_handle();
  if (handle == 0) {
    return 0;
  }
  gdk_rt::state().shader_codes[handle] = (*codeRes)->get();
  return handle;
}

int
gdk::shader::createShaderProgram(const char* name, int vertCode, int fragCode)
{
  if (name == NULL) {
    return 0;
  }

  ::data::memstore* assets = gdk_assets();
  ::gl::shader_code* vert = shader_code_ptr(vertCode);
  ::gl::shader_code* frag = shader_code_ptr(fragCode);
  if (assets == NULL || vert == NULL || frag == NULL) {
    return 0;
  }

  const ::structs::string keyStr(name);
  if (assets->shader_programs[keyStr] == NULL) {
    if (!assets->load_shader_program(keyStr, vert, frag)) {
      mLOG(::platf::log_type::WARNING,
           "GDK: gdk::shader::createShaderProgram failed for \"%s\".",
           name);
      return 0;
    }
  }

  ::data::stored_resource<::gl::shader_program>** progRes =
    assets->shader_programs[keyStr];
  if (progRes == NULL || (*progRes)->get() == NULL) {
    return 0;
  }

  const int handle = gdk_rt::alloc_shader_program_handle();
  if (handle == 0) {
    return 0;
  }
  gdk_rt::state().shader_programs[handle] = (*progRes)->get();
  return handle;
}

int
gdk::shader::createShader(const char* name, int renderProgram, int shadowProgram)
{
  if (name == NULL) {
    return 0;
  }

  ::data::memstore* assets = gdk_assets();
  if (assets == NULL) {
    return 0;
  }

  ::gl::shader_program* renderProg = NULL;
  ::gl::shader_program* shadowProg = NULL;
  if (renderProgram > 0 &&
      renderProgram < gdk_rt::MAX_GDK_SHADER_PROGRAMS) {
    renderProg = gdk_rt::state().shader_programs[renderProgram];
  }
  if (shadowProgram > 0 &&
      shadowProgram < gdk_rt::MAX_GDK_SHADER_PROGRAMS) {
    shadowProg = gdk_rt::state().shader_programs[shadowProgram];
  }
  if (renderProg == NULL) {
    return 0;
  }

  const ::structs::string keyStr(name);
  if (assets->shaders[keyStr] == NULL) {
    if (!assets->load_shader(keyStr, renderProg, shadowProg)) {
      mLOG(::platf::log_type::WARNING,
           "GDK: gdk::shader::createShader failed for \"%s\".",
           name);
      return 0;
    }
  }

  ::data::stored_resource<::gl::shader>** shaderRes = assets->shaders[keyStr];
  if (shaderRes == NULL || (*shaderRes)->get() == NULL) {
    return 0;
  }

  const int handle = gdk_rt::alloc_shader_handle();
  if (handle == 0) {
    return 0;
  }
  gdk_rt::state().shaders[handle] = (*shaderRes)->get();
  return handle;
}

int
gdk::shader::loadShader(const char* name)
{
  if (name == NULL) {
    return 0;
  }

  ::data::memstore* assets = gdk_assets();
  if (assets == NULL) {
    return 0;
  }

  ::data::stored_resource<::gl::shader>** shaderRes =
    assets->shaders[::structs::string(name)];
  if (shaderRes == NULL || (*shaderRes)->get() == NULL) {
    mLOG(::platf::log_type::WARNING,
         "GDK: gdk::shader::loadShader could not find shader \"%s\".",
         name);
    return 0;
  }

  const int handle = gdk_rt::alloc_shader_handle();
  if (handle == 0) {
    return 0;
  }
  gdk_rt::state().shaders[handle] = (*shaderRes)->get();
  return handle;
}

int
gdk::shader::shaderExist(int shader)
{
  if (shader <= 0 || shader >= gdk_rt::MAX_GDK_SHADERS) {
    return 0;
  }
  return gdk_rt::state().shaders[shader] != NULL ? 1 : 0;
}

int
gdk::shader::shaderCount(void)
{
  gdk_rt::ensure_runtime();
  int count = 0;
  const gdk_rt::runtime_state& rs = gdk_rt::state();
  for (int i = 1; i < gdk_rt::MAX_GDK_SHADERS; ++i) {
    if (rs.shaders[i] != NULL) {
      ++count;
    }
  }
  return count;
}

int
gdk::shader::shaderAt(int index)
{
  if (index < 0) {
    return 0;
  }
  gdk_rt::ensure_runtime();
  const gdk_rt::runtime_state& rs = gdk_rt::state();
  int n = 0;
  for (int i = 1; i < gdk_rt::MAX_GDK_SHADERS; ++i) {
    if (rs.shaders[i] == NULL) {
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
gdk::shader::shaderName(int shader)
{
  if (shader <= 0 || shader >= gdk_rt::MAX_GDK_SHADERS) {
    return "";
  }
  ::gl::shader* sh = gdk_rt::state().shaders[shader];
  if (sh == NULL || sh->name.cstr() == NULL) {
    return "";
  }
  return sh->name.cstr();
}

int
gdk::shader::shaderProgramCount(void)
{
  gdk_rt::ensure_runtime();
  int count = 0;
  const gdk_rt::runtime_state& rs = gdk_rt::state();
  for (int i = 1; i < gdk_rt::MAX_GDK_SHADER_PROGRAMS; ++i) {
    if (rs.shader_programs[i] != NULL) {
      ++count;
    }
  }
  return count;
}

int
gdk::shader::shaderProgramAt(int index)
{
  if (index < 0) {
    return 0;
  }
  gdk_rt::ensure_runtime();
  const gdk_rt::runtime_state& rs = gdk_rt::state();
  int n = 0;
  for (int i = 1; i < gdk_rt::MAX_GDK_SHADER_PROGRAMS; ++i) {
    if (rs.shader_programs[i] == NULL) {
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
gdk::shader::shaderProgramName(int program)
{
  if (program <= 0 || program >= gdk_rt::MAX_GDK_SHADER_PROGRAMS) {
    return "";
  }
  ::gl::shader_program* prog = gdk_rt::state().shader_programs[program];
  if (prog == NULL || prog->name.cstr() == NULL) {
    return "";
  }
  return prog->name.cstr();
}

int
gdk::shader::shaderCodeCount(void)
{
  gdk_rt::ensure_runtime();
  int count = 0;
  const gdk_rt::runtime_state& rs = gdk_rt::state();
  for (int i = 1; i < gdk_rt::MAX_GDK_SHADER_CODES; ++i) {
    if (rs.shader_codes[i] != NULL) {
      ++count;
    }
  }
  return count;
}

int
gdk::shader::shaderCodeAt(int index)
{
  if (index < 0) {
    return 0;
  }
  gdk_rt::ensure_runtime();
  const gdk_rt::runtime_state& rs = gdk_rt::state();
  int n = 0;
  for (int i = 1; i < gdk_rt::MAX_GDK_SHADER_CODES; ++i) {
    if (rs.shader_codes[i] == NULL) {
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
gdk::shader::shaderCodeName(int code)
{
  if (code <= 0 || code >= gdk_rt::MAX_GDK_SHADER_CODES) {
    return "";
  }
  ::gl::shader_code* shCode = gdk_rt::state().shader_codes[code];
  if (shCode == NULL || shCode->name.cstr() == NULL) {
    return "";
  }
  return shCode->name.cstr();
}
