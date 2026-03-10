project(PS5Core LANGUAGES CXX)

################################################################################
# Source groups
################################################################################
set(Header_Files
 "AGCBuffer.h"
 "AGCTexture.h"
 "AGCRenderer.h"
 "PS5Window.h"
 "PS5memoryAllocator.h"
 "PS5Controller.h"
 "imgui_impl_ps5.h"
)
source_group("Header Files" FILES ${Header_Files})

set(Source_Files
 "AGCTexture.cpp"
 "AGCRenderer.cpp"
 "AGCResourceManagment.cpp"
 "PS5Window.cpp"
 "PS5Controller.cpp"
 "imgui_impl_ps5.cpp"
)
source_group("Source Files" FILES ${Source_Files})

################################################################################
# Target
################################################################################
add_library(${PROJECT_NAME} STATIC)
add_library(PS5::Core ALIAS ${PROJECT_NAME})

target_sources(${PROJECT_NAME}
  PUBLIC
  FILE_SET HEADERS
  FILES
  ${Header_Files}
  PRIVATE
  ${Source_Files}
)

target_precompile_headers(${PROJECT_NAME} PRIVATE
    <memory>
    <unordered_set>
    <map>
    <vector>
    <set>
    <string>
    <fstream>
    <iostream>
    <string>
    <iosfwd>

    <Matrix.h>
    <Vector.h>
    <Quaternion.h>

    <Quaternion.h>
)

set_target_properties(${PROJECT_NAME} PROPERTIES
    INTERPROCEDURAL_OPTIMIZATION_RELEASE "TRUE"
)

################################################################################
# Dependencies
################################################################################
target_link_libraries(${PROJECT_NAME} PUBLIC
  "${ADDITIONAL_LIBRARY_DEPENDENCIES}"
    SceAgcDriver_stub_weak
    SceAgc_stub_weak
    SceVideoOut_stub_weak
    SceAgc_debug_nosubmission
    SceAgcCore_debug_nosubmission
    SceAgcGpuAddress_debug_nosubmission
    ScePad_stub_weak
    SceUserService_stub_weak

  CSC8503::CSC8503
)

target_compile_definitions(${PROJECT_NAME} PUBLIC
  PS5_LOG_LEVEL=LOG_LEVEL_TRACE
  $<$<CONFIG:DEBUG>:SCE_AGC_DEBUG>
)
