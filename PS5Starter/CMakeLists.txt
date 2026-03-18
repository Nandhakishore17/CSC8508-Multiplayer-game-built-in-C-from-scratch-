project(PS5Starter LANGUAGES CXX)

################################################################################
# Source groups
################################################################################

set(Source_Files
  main.cpp
)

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
    VS_DEBUGGER_WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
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
    NCL::Audio
    FMOD::FMOD
)

if(PS5)
  file(GLOB_RECURSE ALL_SHADERS CONFIGURE_DEPENDS
  ${COMPILE_ASSET_ROOT}Shaders/PSSL/*.pssl
  )
  file(GLOB_RECURSE SHADER_HEADERS CONFIGURE_DEPENDS
  ${COMPILE_ASSET_ROOT}Shaders/PSSL/*.psslh
  )
  source_group("Shader Files" FILES ${ALL_SHADERS})
  source_group("Shader Headers" FILES ${SHADER_HEADERS})
  message("Found shader files:")
  message("${ALL_SHADERS}")

  # Set the tool and GenerateHeader on PSSL files in ${PSSL_SHADERS}
  set_property(SOURCE ${ALL_SHADERS} PROPERTY VS_TOOL_OVERRIDE WavePsslc)
  set_property(SOURCE ${ALL_SHADERS} PROPERTY VS_SETTINGS "Embed=true" "OutputFileName=${COMPILE_ASSET_ROOT}Shaders/PSSL/%(FileName).ags" "$<$<CONFIG:DEBUG>:Optimization=Od>" "$<$<CONFIG:DEBUG>:SymbolCacheFile=true>")
  set_property(SOURCE ${ALL_SHADERS} PROPERTY OUTPUT_NAME "$(Test)%(FileName).ags")


  # Set FileType to Document for all files using the WavePsslc tool
  set_property(TARGET PS5Starter PROPERTY VS_SOURCE_SETTINGS_WavePsslc "FileType=Document")

  add_library(
    Shaders
    STATIC
    ${ALL_SHADERS}
    ${SHADER_HEADERS}
  )
  set_target_properties(Shaders PROPERTIES LINKER_LANGUAGE WavePsslc)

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
    Textures
  )

  target_link_libraries(${PROJECT_NAME}
  PRIVATE
        PS5::Core
        Shaders
  )

  set(PRX_DIR "${CMAKE_SOURCE_DIR}/prx")
  set(SCE_MODULE_DIR "${PRX_DIR}/sce")
  set(FMOD_MODULE_DIR "${PRX_DIR}/fmod")
  set(SDK_PRX_PATH "$ENV{SCE_PROSPERO_SDK_DIR}/target/sce_module")

  add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E echo "Copying sce Libc"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${SCE_MODULE_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
      "${SDK_PRX_PATH}/"
      "${SCE_MODULE_DIR}/"
  )

  add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E echo "Copying FMOD PRX files ${FMOD_PRX_FILES}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${FMOD_MODULE_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      ${FMOD_PRX_FILES}
      "${FMOD_MODULE_DIR}/"
  )

  target_compile_definitions(${PROJECT_NAME} PRIVATE PRX_DIR="/app0/prx")
else()
  target_link_libraries(${PROJECT_NAME}
    PRIVATE
      CSC8503::OGL
  )
endif()

if(WIN32)
  if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(FMOD_ARCH_DIR "x64")
  else()
    set(FMOD_ARCH_DIR "x86")
  endif()

  set(FMOD_DLL_DIR "${CMAKE_SOURCE_DIR}/vendor/FMOD/api/core/lib/${FMOD_ARCH_DIR}")

  file(GLOB FMOD_DLLS "${FMOD_DLL_DIR}/*.dll")

  if(NOT FMOD_DLLS)
    message(WARNING "No FMOD DLLs found in ${FMOD_DLL_DIR} - check your vendor path")
  else()
    message(STATUS "Found FMOD DLLs: ${FMOD_DLLS}")
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${FMOD_DLLS}
        "$<TARGET_FILE_DIR:${PROJECT_NAME}>"
      COMMENT "Copying FMOD DLLs to output directory"
    )
  endif()
endif()

include_directories(${COMPILE_ASSET_ROOT})
