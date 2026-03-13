cmake_minimum_required(VERSION 3.15..4.0)

project(ktimgui LANGUAGES CXX)

add_library(ktimgui)
add_library(imgui::imgui ALIAS ktimgui)

if (WIN32)
  target_sources(ktimgui
    PRIVATE
      imgui/imgui.cpp
      imgui/imgui_demo.cpp
      imgui/imgui_draw.cpp
      imgui/imgui_tables.cpp
      imgui/imgui_widgets.cpp
      imgui/misc/cpp/imgui_stdlib.cpp
    PUBLIC
      FILE_SET HEADERS
    PUBLIC
      FILE_SET imGuiHeader
      TYPE HEADERS
      BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/imgui
      FILES
        imgui/imgui.h
)

  target_sources(ktimgui PRIVATE
    imgui/backends/imgui_impl_opengl3.cpp
    imgui/backends/imgui_impl_win32.cpp
  )
  target_include_directories(ktimgui PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/imgui/backends
  )
endif()

if (PS5)
  set(ImGuiSourceFiles
    "ps5/imgui/imgui.cpp"
    "ps5/imgui/imgui_draw.cpp"
    "ps5/imgui/imgui_libfont_prospero.cpp"
    "ps5/imgui/imgui_widgets.cpp"
    "ps5/imgui/sampleutil_common.cpp"
    "ps5/imgui/debug/api_capture.cpp"
    "ps5/imgui/debug/perf.cpp"
    "ps5/imgui/graphics/graphics.cpp"
    "ps5/imgui/graphics/graphics_memory.cpp"
    "ps5/imgui/graphics/material.cpp"
    "ps5/imgui/graphics/mesh.cpp"
    "ps5/imgui/graphics/platform_agc/context_agc.cpp"
    "ps5/imgui/graphics/platform_agc/graphics_memory_agc.cpp"
    # "ps5/imgui/graphics/platform_agc/render_target_agc.cpp"
    "ps5/imgui/graphics/platform_agc/reprojection_prospero.cpp"
    "ps5/imgui/graphics/platform_agc/shader_ags.cpp"
    "ps5/imgui/graphics/platform_agc/sprite_utility_agc.cpp"
    "ps5/imgui/graphics/platform_agc/sprite_utility_font_agc.cpp"
    "ps5/imgui/helper/imgui_helper.cpp"
    "ps5/imgui/helper/prospero/asset_pack_prospero.cpp"
    "ps5/imgui/helper/prospero/async_asset_loader_prospero.cpp"
    "ps5/imgui/memory/heap_allocator.cpp"
    "ps5/imgui/memory/memory.cpp"
    "ps5/imgui/memory/ring_allocator.cpp"
    "ps5/imgui/memory/prospero/dmem_mapper_prospero.cpp"
    "ps5/imgui/system/prospero/user_prospero.cpp"
    "ps5/imgui/thread/thread.cpp"
    "ps5/imgui/ui_framework/ui_framework.cpp"
    "ps5/imgui/ui_framework/imgui/sampleutil/prospero/imgui_impl_agc.cpp"
  )
  source_group("Source" FILES ${ImGuiSourceFiles})

  set(ImGuiHeaderFiles
    "ps5/imgui/imconfig.h"
    "ps5/imgui/imgui.h"
    "ps5/imgui/imgui_agc.h"
    "ps5/imgui/imgui_internal.h"
    "ps5/imgui/imgui_srt_common.h"
    "ps5/imgui/imstb_rectpack.h"
    "ps5/imgui/imstb_textedit.h"
    "ps5/imgui/imstb_truetype.h"
  )
  source_group("Header" FILES ${ImGuiHeaderFiles})

  set(ImGuiShaderFiles
    "ps5/imgui/sampleutil_imgui_p.pssl"
    "ps5/imgui/sampleutil_imgui_vv.pssl"
  )
  source_group("Shader" FILES ${ImGuiShaderFiles})

  # Set the tool and GenerateHeader on PSSL files in ${PSSL_SHADERS}
  set_property(SOURCE ${ImGuiShaderFiles} PROPERTY VS_TOOL_OVERRIDE WavePsslc)
  set_property(SOURCE ${ImGuiShaderFiles} PROPERTY VS_SETTINGS "Embed=true" "OutputFileName=${COMPILE_ASSET_ROOT}Shaders/PSSL/%(FileName).ags" "$<$<CONFIG:DEBUG>:Optimization=Od>" "$<$<CONFIG:DEBUG>:SymbolCacheFile=true>")
  set_property(SOURCE ${ImGuiShaderFiles} PROPERTY OUTPUT_NAME "$(Test)%(FileName).ags")


  # Set FileType to Document for all files using the WavePsslc tool
  set_property(TARGET ktimgui PROPERTY VS_SOURCE_SETTINGS_WavePsslc "FileType=Document")

  target_sources(ktimgui
    PRIVATE
      ${ImGuiSourceFiles}
      ${ImGuiShaderFiles}
    PUBLIC
      FILE_SET HEADERS
      BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/ps5
    PUBLIC
      FILE_SET imGuiHeader
      TYPE HEADERS
      BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/ps5/imgui
      FILES
        ps5/imgui/imgui.h
  )
endif()

# Disable warnings
target_compile_options(ktimgui PRIVATE
  $<$<CXX_COMPILER_ID:MSVC>:/W0>
  $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wno-everything>
)

set_target_properties(ktimgui PROPERTIES
  CXX_CLANG_TIDY ""
)
