project(GLTFLoader LANGUAGES CXX)

################################################################################
# Source groups
################################################################################
set(Header_Files
    "GLTFLoader.h"
    "gltf-logger.hpp"
    "json.hpp"
    "tiny_gltf.h"
)
source_group("Header Files" FILES ${Header_Files})

set(Source_Files
    "GLTFLoader.cpp"
    "gltf-logger.cpp"
)
source_group("Source Files" FILES ${Source_Files})

set(GLTF_LOADER_DIR
 ${CMAKE_CURRENT_SOURCE_DIR}
)

################################################################################
# Target
################################################################################
add_library(${PROJECT_NAME} STATIC)
add_library(gltf::loader ALIAS ${PROJECT_NAME})

target_sources(${PROJECT_NAME}
  PUBLIC
  FILE_SET HEADERS
  FILES
  ${Header_Files}
  PRIVATE
  ${Source_Files}
)

set_target_properties(${PROJECT_NAME} PROPERTIES
    INTERPROCEDURAL_OPTIMIZATION_RELEASE "TRUE"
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

target_link_libraries(${PROJECT_NAME} PUBLIC NCL::Core NCL::Loggers "${ADDITIONAL_LIBRARY_DEPENDENCIES}")
