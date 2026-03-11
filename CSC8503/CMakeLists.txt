project(CSC8503 LANGUAGES CXX)

################################################################################
# Source groups
################################################################################
set(Header_Files
    "LoadingScreen.h"
    "MainMenu.h"
    "NetworkedGame.h"
    "NetworkPlayer.h"
    "ScoreHUD.h"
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
)

set(All_Header_Files
  ${Header_Files}
)
source_group("Headers" FILES ${All_Header_Files})

set(Source_Files
    "LoadingScreen.cpp"
    "MainMenu.cpp"
    "NetworkedGame.cpp"
    "NetworkPlayer.cpp"
    "ScoreHUD.cpp"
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
)
set(All_Source_Files
  ${Source_Files}
)
source_group("Sources" FILES ${All_Source_Files})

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
  target_compile_definitions(${PROJECT_NAME} PUBLIC
        "UNICODE;"
        "_UNICODE"
        "WIN32_LEAN_AND_MEAN"
        "_WINSOCKAPI_"
        "_WINSOCK2API_"
        "_WINSOCK_DEPRECATED_NO_WARNINGS"
    )
endif()

if (WIN32)
  target_compile_definitions(${PROJECT_NAME} PUBLIC
    "NOMINMAX"
    "WIN32_LEAN_AND_MEAN"
    _AMD64_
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

target_link_libraries(${PROJECT_NAME} PUBLIC CSC8503::Core gltf::loader imgui::imgui NCL::Physics)

if(WIN32)
  target_link_libraries(${PROJECT_NAME} PUBLIC xinput.lib)
endif()
