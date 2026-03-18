cmake_minimum_required(VERSION 3.15..4.0)

project(ktimgui LANGUAGES CXX)

add_library(ktimgui)
add_library(imgui::imgui ALIAS ktimgui)

target_include_directories(ktimgui
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/imgui
)

set(IMGUI_CORE_SOURCES
  imgui/imgui.cpp
  imgui/imgui_draw.cpp
  imgui/imgui_tables.cpp
  imgui/imgui_widgets.cpp
  imgui/misc/cpp/imgui_stdlib.cpp
)

set(IMGUI_PUBLIC_HEADERS
  imgui/imgui.h
)

# Keep backend compilation explicit so SDL/Vulkan backends and examples are not built.
set(IMGUI_PLATFORM_BACKEND_SOURCES)
if(WIN32)
  list(APPEND IMGUI_PLATFORM_BACKEND_SOURCES
    imgui/backends/imgui_impl_opengl3.cpp
    imgui/backends/imgui_impl_win32.cpp
  )
endif()

target_sources(ktimgui
  PRIVATE
    ${IMGUI_CORE_SOURCES}
    ${IMGUI_PLATFORM_BACKEND_SOURCES}
  PUBLIC
    FILE_SET HEADERS
    TYPE HEADERS
    BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/imgui
    FILES ${IMGUI_PUBLIC_HEADERS}
)

if (WIN32)
  target_include_directories(ktimgui PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/imgui/backends
  )
endif()

target_compile_features(ktimgui PUBLIC cxx_std_17)

target_compile_definitions(ktimgui PRIVATE 
IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS=1
)

# Disable warnings
target_compile_options(ktimgui PRIVATE
  $<$<CXX_COMPILER_ID:MSVC>:/W0>
  $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wno-everything>
)

set_target_properties(ktimgui PROPERTIES
  CXX_CLANG_TIDY ""
)
