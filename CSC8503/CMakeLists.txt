cmake_minimum_required(VERSION 3.23)

project(CSC8503 LANGUAGES CXX)

################################################################################
# Source groups
################################################################################
set(Header_Files
    "MainMenu.h"
    "NetworkedGame.h"
    "NetworkPlayer.h"
    "StateGameObject.h"
    "TestGame.h"
    "TutorialGame.h"
    "GameTechRendererInterface.h"
    "Gamepad.h"
)

set(Source_Files
    "MainMenu.cpp"
    "NetworkedGame.cpp"
    "NetworkPlayer.cpp"
    "StateGameObject.cpp"
    "TestGame.cpp"
    "TutorialGame.cpp"
    "Gamepad.cpp"
)

# Platform-specific gamepad backends
if(WIN32)
    list(APPEND Source_Files "Gamepad_Win32.cpp")
else()
    # Optional: stub backend for non-Windows (safe build)
    # list(APPEND Source_Files "Gamepad_Null.cpp")
endif()

source_group("Headers" FILES ${Header_Files})
source_group("Sources" FILES ${Source_Files})

################################################################################
# Target
################################################################################
add_library(${PROJECT_NAME} STATIC)
add_library(CSC8503::CSC8503 ALIAS ${PROJECT_NAME})

target_sources(${PROJECT_NAME}
  PUBLIC
    FILE_SET HEADERS
    FILES ${Header_Files}
  PRIVATE
    ${Source_Files}
)

set(ROOT_NAMESPACE CSC8503)

################################################################################
# Compile definitions
################################################################################
if(MSVC)
  target_compile_definitions(${PROJECT_NAME} PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    _WINSOCKAPI_
    _WINSOCK2API_
    _WINSOCK_DEPRECATED_NO_WARNINGS
  )
endif()

# If you want to gate backend selection in code:
if(WIN32)
  target_compile_definitions(${PROJECT_NAME} PRIVATE CSC8503_GAMEPAD_XINPUT=1)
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
target_link_libraries(${PROJECT_NAME}
  PUBLIC
    CSC8503::Core
    gltf::loader
    imgui::imgui
)

# Windows XInput library (for Gamepad_Win32.cpp)
if(WIN32)
  target_link_libraries(${PROJECT_NAME} PRIVATE Xinput)
endif()