project(CSC8503 LANGUAGES CXX)

################################################################################
# Source groups
################################################################################

set(Header_Files
    "MainMenu.h"
    "NetTypes.h"
    "InputCommand.h"
    "NetSerialize.h"
    "NetPackets.h"
    "InputToCommand.h"
    "StateGameObject.h"
    "TestGame.h"
    "TutorialGame.h"
    "GameTechRendererInterface.h"
    "gui.hpp"
    "EnemyGameObject.h"
    "ZetaComponents.h"
    "ZetaGame.h"
    "PlayerCharacter.h"
    "ZetaCharacter.h"
    "ThetaCharacter.h"
    "Gamepad.h"
    "InputActions.h"
)

set(Source_Files
    "MainMenu.cpp"
    "StateGameObject.cpp"
    "TestGame.cpp"
    "TutorialGame.cpp"
    "gui.cpp"
    "EnemyGameObject.cpp"
    "GameTechRendererInterface.cpp"
    "ZetaGame.cpp"
    "PlayerCharacter.cpp"
    "ZetaCharacter.cpp"
    "ThetaCharacter.cpp"
    "InputActions.cpp"
)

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

################################################################################
# Platform-specific Gamepad Backends
################################################################################

# Only ONE backend compiled per platform
if (WIN32)
    target_sources(${PROJECT_NAME} PRIVATE "Gamepad_Win32.cpp")
    target_compile_definitions(${PROJECT_NAME} PUBLIC CSC8503_GAMEPAD_XINPUT=1)
    target_link_libraries(${PROJECT_NAME} PRIVATE Xinput)
elseif(ORBIS OR PROSPERO)
    target_sources(${PROJECT_NAME} PRIVATE "Gamepad_PS5.cpp")
    target_compile_definitions(${PROJECT_NAME} PUBLIC CSC8503_GAMEPAD_PS5=1)
    target_link_libraries(${PROJECT_NAME} PRIVATE ScePad SceUserService)
else()
    target_sources(${PROJECT_NAME} PRIVATE "Gamepad.cpp")
endif()

set(ROOT_NAMESPACE CSC8503)

################################################################################
# Compile definitions
################################################################################

if(MSVC)
  target_compile_definitions(${PROJECT_NAME} PUBLIC
        "UNICODE"
        "_UNICODE"
        "WIN32_LEAN_AND_MEAN"
        "_WINSOCKAPI_"
        "_WINSOCK2API_"
        "_WINSOCK_DEPRECATED_NO_WARNINGS"
        "NOMINMAX"
        _AMD64_
    )
endif()

################################################################################
# Precompiled headers
################################################################################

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

target_link_libraries(${PROJECT_NAME} PUBLIC
    CSC8503::Core
    gltf::loader
    imgui::imgui
    NCL::Physics
    PuzzleElements
)

if(WIN32)
  target_link_libraries(${PROJECT_NAME} PUBLIC xinput.lib)
endif()