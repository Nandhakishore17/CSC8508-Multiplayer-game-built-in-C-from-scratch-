project(NCLCoreClasses LANGUAGES CXX)

################################################################################
# Source groups
################################################################################
set(Asset_Handling_Headers
    "Assets.h"
    "SimpleFont.h"
    "TextureLoader.h"
    "TextureWriter.h"
)
source_group("Asset Handling\\Headers" FILES ${Asset_Handling_Headers})

set(Asset_Handling_Sources
    "Assets.cpp"
    "SimpleFont.cpp"
    "TextureLoader.cpp"
    "TextureWriter.cpp"
)
source_group("Asset Handling\\Sources" FILES ${Asset_Handling_Sources})

set(Header_Files
    "bitflag.hpp"
    "Camera.h"
    "macros.hpp"
)
source_group("Headers" FILES ${Header_Files})

set(Maths_Headers
    "Maths.h"
    "Plane.h"
    "Frustum.h"
    "Quaternion.h"
    "Vector.h"
    "Matrix.h"
)
source_group("Maths\\Headers" FILES ${Maths_Headers})
set(Maths_Sources
    "Maths.cpp"
    "Plane.cpp"
    "Frustum.cpp"
    "Quaternion.cpp"
)
source_group("Maths" FILES ${Maths_Sources})

set(Rendering_Headers
    "MeshAnimation.h"
    "Mesh.h"
    "Buffer.h"
    "MshLoader.h"
    "MeshMaterial.h"
    "RendererBase.h"
    "Shader.h"
    "Texture.h"
)
source_group("Rendering\\Headers" FILES ${Rendering_Headers})
set(Rendering_Sources
    "MeshAnimation.cpp"
    "Mesh.cpp"
    "MshLoader.cpp"
    "MeshMaterial.cpp"
    "RendererBase.cpp"
    "Shader.cpp"
    "Texture.cpp"
)
source_group("Rendering\\Sources" FILES ${Rendering_Sources})


set(Source_Files
    "Camera.cpp"
)
source_group("Source Files" FILES ${Source_Files})

set(Windowing_and_Input_Headers
    "GameTimer.h"
    "Keyboard.h"
    "Mouse.h"
    "Window.h"
    "Controller.h"
    "KeyboardMouseController.h"
)
source_group("Windowing and Input" FILES ${Windowing_and_Input_Headers})
set(Windowing_and_Input_Sources
    "GameTimer.cpp"
    "Keyboard.cpp"
    "Mouse.cpp"
    "Window.cpp"
    "Controller.cpp"
    "KeyboardMouseController.cpp"
)
source_group("Windowing and Input\\Sources" FILES ${Windowing_and_Input_Sources})

set(Windowing_and_Input__Win32_Headers
    "Win32Keyboard.h"
    "Win32Mouse.h"
    "Win32Window.h"
)
source_group("Windowing and Input\\Win32" FILES ${Windowing_and_Input__Win32_Headers})
set(Windowing_and_Input__Win32_Sources
    "Win32Keyboard.cpp"
    "Win32Mouse.cpp"
    "Win32Window.cpp"
)
source_group("Windowing and Input\\Win32" FILES ${Windowing_and_Input__Win32_Sources})

set(ALL_HEADERS
    ${Asset_Handling_Headers}
    ${Header_Files}
    ${Maths_Headers}
    ${Rendering_Headers}
    ${Windowing_and_Input_Headers}
    ${Windowing_and_Input__Win32_Headers}
)
set(ALL_SOURCES
    ${Asset_Handling_Sources}
    ${Maths_Sources}
    ${Rendering_Sources}
    ${Source_Files}
    ${Windowing_and_Input_Sources}
    ${Windowing_and_Input__Win32_Sources}
)

################################################################################
# Target
################################################################################
add_library(${PROJECT_NAME} STATIC)
add_library(NCL::Core ALIAS ${PROJECT_NAME})

target_sources(${PROJECT_NAME}
  PUBLIC
  FILE_SET HEADERS
  FILES
  ${ALL_HEADERS}
  PRIVATE
  ${ALL_SOURCES}
)

set_target_properties(${PROJECT_NAME} PROPERTIES
    INTERPROCEDURAL_OPTIMIZATION_RELEASE "TRUE"
)
target_precompile_headers(${PROJECT_NAME} PRIVATE
    <memory>
    <unordered_set>
    <vector>
    <string>
    <fstream>
    <sstream>
    <iostream>
    <string>
    <iosfwd>
    <set>
    <map>
    <chrono>
    <thread>
    <filesystem>
    <functional>
 <algorithm>
 <assert.h>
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

target_link_libraries(${PROJECT_NAME} PUBLIC NCL::Loggers)
