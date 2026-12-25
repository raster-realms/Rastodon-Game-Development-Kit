# The GDK's tools. Built with the GDK when it is configured with
# -DRASTODON_TOOLS=ON; a game with an editor of its own takes in editor_core.
#
#   editor_core   what the editors share: the window with Dear ImGui in it, file
#                 browser, icons, themes, orbit camera, material and asset editors
#   m3d_viewer    shows .m3d models, one or a folder full of them
#
# They draw with OpenGL, in an SDL window: the engine's GLES platform on a
# desktop is the only one they work with.
if (NOT TARGET rastodon_rend_gl OR NOT CMAKE_SYSTEM_NAME MATCHES "^(Windows|Linux)$")
  message(FATAL_ERROR "The GDK's tools need the engine's GLES platform, on a desktop")
endif()

add_library(editor_core STATIC EXCLUDE_FROM_ALL
  editor_core/asset_editor.cpp
  editor_core/editor_host.cpp
  editor_core/editor_icons.cpp
  editor_core/editor_orbit.cpp
  editor_core/editor_theme.cpp
  editor_core/editor_viewport.cpp
  editor_core/file_browser.cpp
  editor_core/imgui_overlay.cpp
  editor_core/material_editor.cpp
  editor_core/material_preview.cpp
  editor_core/shader_source_view.cpp
  editor_core/3rdparty/imgui/imgui.cpp
  editor_core/3rdparty/imgui/imgui_demo.cpp
  editor_core/3rdparty/imgui/imgui_draw.cpp
  editor_core/3rdparty/imgui/imgui_impl_opengl3.cpp
  editor_core/3rdparty/imgui/imgui_impl_sdl.cpp
  editor_core/3rdparty/imgui/imgui_tables.cpp
  editor_core/3rdparty/imgui/imgui_widgets.cpp
  editor_core/3rdparty/imgizmo/ImGuizmo.cpp)
target_include_directories(editor_core PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}
  editor_core/3rdparty/imgui
  editor_core/3rdparty/imgizmo)
# (the editors use the engine's math, so the GDK's types turn into it)
target_compile_definitions(editor_core
  PUBLIC IMGUI_DISABLE_DEMO_WINDOWS=1
    "GDK_USER_CONFIG=<gdk/gdk_engine_types.h>"
  PRIVATE IMGUI_IMPL_OPENGL_LOADER_GLEW)
target_link_libraries(editor_core PUBLIC gdk)

if (RASTODON_TOOLS)
  add_executable(m3d_viewer
    m3d_viewer/main.cpp
    m3d_viewer/viewer.cpp
    m3d_viewer/viewer_ui.cpp)
  target_link_libraries(m3d_viewer editor_core)
  # (the version, for the window's title; a new one in the file is seen by the next build)
  set(VERSION_FILE ${CMAKE_CURRENT_SOURCE_DIR}/../VERSION)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${VERSION_FILE})
  file(STRINGS ${VERSION_FILE} TOOLS_VERSION LIMIT_COUNT 1)
  target_compile_definitions(m3d_viewer PRIVATE TOOLS_VERSION="${TOOLS_VERSION}")
  rastodon_copy_runtime_dlls(m3d_viewer)
endif()
