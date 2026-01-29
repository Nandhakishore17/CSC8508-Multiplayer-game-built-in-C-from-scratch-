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
)
source_group("Header Files" FILES ${Header_Files})

set(Source_Files
    "OGLTexture.cpp"
    "OGLShader.cpp"
    "OGLRenderer.cpp"
    "OGLMesh.cpp"
    "OGLComputeShader.cpp"
)
source_group("Source Files" FILES ${Source_Files})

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
)

################################################################################
# Dependencies
################################################################################
add_subdirectory(gl)


target_link_libraries(${PROJECT_NAME} PUBLIC gl::gl)
