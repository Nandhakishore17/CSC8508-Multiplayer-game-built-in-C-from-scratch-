project(OpenGLRendering LANGUAGES C CXX)

################################################################################
# Source groups
################################################################################
set(Header_Files
    "OGLTexture.h"
    "OGLShader.h"
    "OGLRenderer.h"
    "OGLMesh.h"
    "OGLComputeShader.h"
    "ogl-logger.hpp"
)
source_group("Header Files" FILES ${Header_Files})

set(Source_Files
    "OGLTexture.cpp"
    "OGLShader.cpp"
    "OGLRenderer.cpp"
    "OGLMesh.cpp"
    "OGLComputeShader.cpp"
    "ogl-logger.cpp"
)
source_group("Source Files" FILES ${Source_Files})

set(GLAD
  KHR/khrplatform.h
  glad/glad.h
  glad/glad.c
  glad/glad_wgl.h
  glad/glad_wgl.c
)
source_group("GLAD" FILES ${GLAD})

add_library(ogl_glad STATIC)

target_sources(ogl_glad
  PUBLIC
  FILE_SET HEADERS
  FILES
  glad/glad.h
  glad/glad_wgl.h
  KHR/khrplatform.h
  PRIVATE
  glad/glad.c
  glad/glad_wgl.c
)
set_target_properties(ogl_glad PROPERTIES LINKER_LANGUAGE C)

################################################################################
# Target
################################################################################
add_library(${PROJECT_NAME} STATIC)
add_library(CSC8503::OGL ALIAS ${PROJECT_NAME})

target_sources(${PROJECT_NAME}
  PUBLIC
  FILE_SET HEADERS
  FILES
  ${Header_Files}
  PRIVATE
  ${Source_Files}
)

#use_props(${PROJECT_NAME} "${CMAKE_CONFIGURATION_TYPES}" "${DEFAULT_CXX_PROPS}")

set(ROOT_NAMESPACE OpenGLRendering)

target_precompile_headers(${PROJECT_NAME} PRIVATE
    <chrono>
    <memory>
    <unordered_set>
    <vector>
    <string>
    <fstream>
    <iostream>
    <string>
    <iosfwd>
    <set>
    <assert.h>
    <functional>

    <Vector.h>
    <Matrix.h>
    <Quaternion.h>

    "glad/glad.h"
    "glad/glad_wgl.h"
)

################################################################################
# Dependencies
################################################################################
set(ADDITIONAL_LIBRARY_DEPENDENCIES
    "opengl32.lib"
)

target_link_libraries(${PROJECT_NAME} PUBLIC "${ADDITIONAL_LIBRARY_DEPENDENCIES}" ogl_glad NCL::Core)
