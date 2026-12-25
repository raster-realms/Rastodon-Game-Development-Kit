cmake_minimum_required(VERSION 3.16)

# The Rastodon GDK on the Rastodon engine. A game takes it in with
#
#   add_subdirectory(<this folder> gdk)
#   target_link_libraries(my_game gdk)
#   rastodon_copy_runtime_dlls(my_game)   # Windows: SDL2.dll and glew32.dll beside it
#
# The engine is the rastodon submodule (git submodule update --init), or the
# folder named with -DRASTODON_DIR=<folder>. -DRASTODON_PROFILING=OFF leaves out
# the timing of a frame's steps (gdk::debug::getStats then has nothing to tell).

project(rastodon_gdk CXX)

if (NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 11)
endif()

if (NOT TARGET rastodon)
  if (NOT RASTODON_DIR)
    set(RASTODON_DIR ${CMAKE_CURRENT_SOURCE_DIR}/rastodon)
  endif()
  if (NOT EXISTS ${RASTODON_DIR}/engine/engine.h)
    message(FATAL_ERROR "The engine is not in ${RASTODON_DIR}: git submodule update --init, or -DRASTODON_DIR=<folder>")
  endif()
  add_subdirectory(${RASTODON_DIR} ${CMAKE_CURRENT_BINARY_DIR}/rastodon)
endif()

file(GLOB GDK_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/gdk/*.cpp)
add_library(gdk STATIC ${GDK_SOURCES})
target_include_directories(gdk PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# the tools (tools/README.md): cmake -S . -B build -DRASTODON_TOOLS=ON
option(RASTODON_TOOLS "Build the GDK's tools" OFF)
# the engine for this platform: the browser and Android have their own
set(RASTODON_ENGINE rastodon)
if (EMSCRIPTEN OR ANDROID)
  set(RASTODON_ENGINE rastodon_es3)
endif()
# with its checks in a Debug build, without them otherwise; the tools always have
# the one with them, for its debug lines
target_link_libraries(gdk PUBLIC $<IF:$<OR:$<CONFIG:Debug>,$<BOOL:${RASTODON_TOOLS}>>,${RASTODON_ENGINE}_debug,${RASTODON_ENGINE}>)
# inside the GDK its types turn into the engine's math and back; a game gets the
# plain types, or its own conversions (GDK_USER_CONFIG, see gdk/gdk_types.h)
target_compile_definitions(gdk PRIVATE "GDK_USER_CONFIG=<gdk/gdk_engine_types.h>")

if (RASTODON_TOOLS)
  add_subdirectory(tools)
endif()
