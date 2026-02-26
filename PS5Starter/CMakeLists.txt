project(PS5Starter LANGUAGES CXX)

################################################################################
# Source groups
################################################################################

set(Source_Files
  main.cpp
)

if(PS5)
  list(APPEND Source_Files "GameTechAGCRenderer.cpp")
endif()

file(GLOB_RECURSE ALL_TEXTURES CONFIGURE_DEPENDS
 ${COMPILE_ASSET_ROOT}Textures/*.jpg
 ${COMPILE_ASSET_ROOT}Textures/*.png
 ${COMPILE_ASSET_ROOT}Textures/*.dds
)
source_group("Texture Files" FILES ${ALL_TEXTURES})

################################################################################
# Target
################################################################################
add_executable(${PROJECT_NAME})



target_sources(${PROJECT_NAME}
  PUBLIC
  FILE_SET HEADERS
  PRIVATE
  ${Source_Files}
)

target_precompile_headers(${PROJECT_NAME} PRIVATE
    <memory>
    <unordered_set>
    <vector>
    <map>
    <set>

    <string>
    <fstream>
    <iostream>
    <iosfwd>

    <Matrix.h>
    <Vector.h>
    <Quaternion.h>

    <Plane.h>
    <Frustum.h>

    <Camera.h>
    <GameTimer.h>
    <TextureLoader.h>
)

set_target_properties(${PROJECT_NAME} PROPERTIES
    INTERPROCEDURAL_OPTIMIZATION_RELEASE "TRUE"
 VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
)
################################################################################
# Compile and link options
################################################################################
if(MSVC)
  target_compile_options(${PROJECT_NAME} PRIVATE
        ${DEFAULT_CXX_DEBUG_INFORMATION_FORMAT};
        ${DEFAULT_CXX_EXCEPTION_HANDLING};
    )
endif()

################################################################################
# Dependencies
################################################################################

target_link_libraries(${PROJECT_NAME}
  PRIVATE
    CSC8503::CSC8503
    NCL::Physics
)

if(PS5)
  file(GLOB_RECURSE ALL_SHADERS CONFIGURE_DEPENDS
  ${COMPILE_ASSET_ROOT}Shaders/PSSL/*.pssl
  )
  source_group("Shader Files" FILES ${ALL_SHADERS})

  # Set the tool and GenerateHeader on PSSL files in ${PSSL_SHADERS}
  set_property(SOURCE ${ALL_SHADERS} PROPERTY VS_TOOL_OVERRIDE WavePsslc)
  set_property(SOURCE ${ALL_SHADERS} PROPERTY VS_SETTINGS "GenerateHeader=false")
  set_property(SOURCE ${ALL_SHADERS} PROPERTY VS_SETTINGS "OutputFileName=${COMPILE_ASSET_ROOT}Shaders/PSSL/%(FileName).ags")
  set_property(SOURCE ${ALL_SHADERS} PROPERTY OUTPUT_NAME "$(Test)%(FileName).ags")


  # Set FileType to Document for all files using the WavePsslc tool
  set_property(TARGET PS5Starter PROPERTY VS_SOURCE_SETTINGS_WavePsslc "FileType=Document")

  add_custom_target(
    Shaders
  )

  foreach (file ${ALL_TEXTURES})
    get_filename_component(file_name ${file} NAME)
    get_filename_component(file_ext ${file} EXT)

    message("Adding custom command to ${file}")
    get_filename_component(file_dir ${file} ABSOLUTE)
    #set(SPIRV_OUTPUT ${file_name}.spv)
    set(TEX_INPUT ${file_dir})
    set(TEX_OUTPUT ${file_dir}.gnf)

    message("Reading from ${TEX_INPUT}")
    message("Writing to ${TEX_OUTPUT}")

    add_custom_command(
      OUTPUT ${TEX_OUTPUT}

      COMMENT "Generating GNF for texture ${file}"
      COMMAND image2gnf.exe -g 1 -i "${file}" -o ${TEX_OUTPUT} -f Bc1UNorm
      DEPENDS ${file}
      VERBATIM
    )
    list(APPEND TEX_GNF_FILES ${TEX_OUTPUT})
  endforeach()

  add_custom_target(
    Textures
    DEPENDS ${TEX_GNF_FILES}
  )

  add_dependencies(${PROJECT_NAME}
    Shaders
    Textures
  )

  target_link_libraries(${PROJECT_NAME}
  PRIVATE
    SceAgcDriver_stub_weak
    SceAgc_stub_weak
    SceVideoOut_stub_weak
    SceAgc_debug_nosubmission
    SceAgcCore_debug_nosubmission
    SceAgcGpuAddress_debug_nosubmission
    ScePad_stub_weak
    SceUserService_stub_weak
  )
else()
  target_link_libraries(${PROJECT_NAME}
    PRIVATE
      CSC8503::OGL
  )
endif()

include_directories(${COMPILE_ASSET_ROOT})
