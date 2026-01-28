project(CSC8503 LANGUAGES CXX)

################################################################################
# Source groups
################################################################################
set(Header_Files
    "NetworkedGame.h"
    "NetworkPlayer.h"
    "StateGameObject.h"
    "TutorialGame.h"
    "GameTechRendererInterface.h"
)

set(All_Header_Files
  ${Header_Files}
  "GameTechRenderer.h"
  "GameTechVulkanRenderer.h"
)
source_group("Headers" FILES ${All_Header_Files})

set(Source_Files
    "Main.cpp"
    "NetworkedGame.cpp"
    "NetworkPlayer.cpp"
    "StateGameObject.cpp"
    "TutorialGame.cpp"
)
set(All_Source_Files
  ${Source_Files}
  "GameTechRenderer.cpp"
  "GameTechVulkanRenderer.cpp"
)
source_group("Sources" FILES ${All_Source_Files})

if(PS5)
  # No-Op
elseif(USEVULKAN)
  list(APPEND Header_Files "GameTechVulkanRenderer.h")
  list(APPEND Source_Files "GameTechVulkanRenderer.cpp")
else()
  list(APPEND Header_Files "GameTechRenderer.h")
  list(APPEND Source_Files "GameTechRenderer.cpp")
endif()

################################################################################
# Target
################################################################################
add_library(${PROJECT_NAME} STATIC)
add_library(CSC8503::CSC8503 ALIAS ${PROJECT_NAME})

target_sources(${PROJECT_NAME}
  PUBLIC
  FILE_SET HEADERS
  FILES
  ${Header_Files}
  PRIVATE
  ${Source_Files}
)

set(ROOT_NAMESPACE CSC8503)

################################################################################
# Compile definitions
################################################################################
if(MSVC)
  target_compile_definitions(${PROJECT_NAME} PRIVATE
        "UNICODE;"
        "_UNICODE"
        "WIN32_LEAN_AND_MEAN"
        "_WINSOCKAPI_"
        "_WINSOCK2API_"
        "_WINSOCK_DEPRECATED_NO_WARNINGS"
    )
endif()

target_precompile_headers(${PROJECT_NAME} PRIVATE
    <vector>
    <map>
    <stack>
    <string>
    <list>
    <thread>
    <atomic>
    <functional>
    <iostream>
    <set>

    "../NCLCoreClasses/Vector.h"
    "../NCLCoreClasses/Quaternion.h"
    "../NCLCoreClasses/Plane.h"
    "../NCLCoreClasses/Matrix.h"
    "../NCLCoreClasses/GameTimer.h"
)

################################################################################
# Dependencies
################################################################################

target_link_libraries(${PROJECT_NAME} PUBLIC CSC8503::Core)

if(PS5)
  target_link_libraries(${PROJECT_NAME} PUBLIC PS5::Core)
elseif(USEVULKAN)
  target_link_libraries(${PROJECT_NAME} PUBLIC CSC8503::Vulkan)
else()
  target_link_libraries(${PROJECT_NAME} PUBLIC CSC8503::OGL)
endif()
