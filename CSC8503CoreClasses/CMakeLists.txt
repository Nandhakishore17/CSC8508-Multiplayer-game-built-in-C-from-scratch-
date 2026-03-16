project(CSC8503CoreClasses LANGUAGES CXX)

################################################################################
# Source groups
################################################################################

set(Collision_Detection_Headers
 "AABBVolume.h"
 "CapsuleVolume.h"
 "CollisionDetection.h"
 "CollisionVolume.h"
 "OBBVolume.h"
 "SphereVolume.h"
)
source_group("Collision Detection\\Headers" FILES ${Collision_Detection_Headers})
set(Collision_Detection_Sources
 "CapsuleVolume.cpp"
 "CollisionDetection.cpp"
)
source_group("Collision Detection\\Sources" FILES ${Collision_Detection_Sources})

set(Physics_Headers
 "Constraint.h"
 "OrientationConstraint.h"
 "PhysicsObject.h"
 "PhysicsSystem.h"
 "PositionConstraint.h"
 "Ray.h"
 "State.h"
)
source_group("Physics\\Headers" FILES ${Physics_Headers})
set(Physics_Sources
 "OrientationConstraint.cpp"
 "PhysicsObject.cpp"
 "PhysicsSystem.cpp"
 "PositionConstraint.cpp"
)
source_group("Physics\\Sources" FILES ${Physics_Sources})

set(Networking_Headers
 "GameClient.h"
 "GameServer.h"
 "NetworkBase.h"
 "NetworkSync.h"
 "LobbySession.h"
)
source_group("Networking\\Headers" FILES ${Networking_Headers})
set(Networking_Sources
 "GameClient.cpp"
 "GameServer.cpp"
 "NetworkBase.cpp"
 "NetworkSync.cpp"
 "LobbySession.cpp"
)
source_group("Networking\\Sources" FILES ${Networking_Sources})

set(AI_Behaviour_Tree_Headers
    "BehaviourAction.h"
    "BehaviourNode.h"
    "BehaviourNodeWithChildren.h"
    "BehaviourSelector.h"
    "BehaviourSequence.h"
)
source_group("AI\\Behaviour Trees\\Headers" FILES ${AI_Behaviour_Tree_Headers})
set(AI_Behaviour_Tree_Sources
    "BehaviourSelector.cpp"
    "BehaviourSequence.cpp"
)
source_group("AI\\Behaviour Trees\\Sources" FILES ${AI_Behaviour_Tree_Sources})

set(AI_Pushdown_Automata_Headers
    "PushdownMachine.h"
    "PushdownState.h"
)
source_group("AI\\Pushdown Automata\\Headers" FILES ${AI_Pushdown_Automata_Headers})
set(AI_Pushdown_Automata_Sources
    "PushdownMachine.cpp"
    "PushdownState.cpp"
)
source_group("AI\\Pushdown Automata\\Sources" FILES ${AI_Pushdown_Automata_Sources})

set(AI_State_Machine_Headers
    "State.h"
    "StateMachine.h"
    "StateMachine.h"
    "StateTransition.h"
)
source_group("AI\\State Machine\\Headers" FILES ${AI_State_Machine_Headers})
set(AI_State_Machine_Sources
    "StateMachine.cpp"
)
source_group("AI\\State Machine\\Sources" FILES ${AI_State_Machine_Sources})

set(AI_Pathfinding_Headers
    "NavigationGrid.h"
    "NavigationMesh.h"
    "NavigationMap.h"
    "NavigationPath.h"
)
source_group("AI\\Pathfinding\\Headers" FILES ${AI_Pathfinding_Headers})
set(AI_Pathfinding_Sources
    "NavigationGrid.cpp"
    "NavigationMesh.cpp"
)
source_group("AI\\Pathfinding\\Sources" FILES ${AI_Pathfinding_Sources})

set(Header_Files
 "Debug.h"
 "GameObject.h"
 "GameWorld.h"
 "RenderObject.h"
 "Transform.h"
 "scene.hpp"
 "Notification.h"
)
source_group("Headers" FILES ${Header_Files})

set(Source_Files
 "Debug.cpp"
 "GameObject.cpp"
 "GameWorld.cpp"
 "RenderObject.cpp"
 "Transform.cpp"
 "components/transform.cpp"
 "scene.cpp"
)
source_group("Sources" FILES ${Source_Files})

set(ALL_HEADERS
    ${Header_Files}
    ${Collision_Detection_Headers}
    ${Physics_Headers}
    ${Networking_Headers}
    ${AI_Behaviour_Tree_Headers}
    ${AI_Pushdown_Automata_Headers}
    ${AI_State_Machine_Headers}
    ${AI_Pathfinding_Headers}
)
set(ALL_SOURCES
    ${Source_Files}
    ${Collision_Detection_Sources}
    ${Physics_Sources}
    ${Networking_Sources}
    ${AI_Behaviour_Tree_Sources}
    ${AI_Pushdown_Automata_Sources}
    ${AI_State_Machine_Sources}
    ${AI_Pathfinding_Sources}
)

################################################################################
# Target
################################################################################
add_library(${PROJECT_NAME} STATIC)
add_library(CSC8503::Core ALIAS ${PROJECT_NAME})

target_sources(${PROJECT_NAME}
  PUBLIC
  FILE_SET HEADERS
  PRIVATE
  ${ALL_SOURCES}
 "settings/DoorSettings.h")
add_subdirectory(enet)
target_link_libraries(${PROJECT_NAME} PUBLIC NCL::Core NCL::ecs Jolt enet::enet gltf::loader FMOD::FMOD)

target_include_directories(${PROJECT_NAME} PUBLIC ${JoltPhysics_SOURCE_DIR}/..)

#use_props(${PROJECT_NAME} "${CMAKE_CONFIGURATION_TYPES}" "${DEFAULT_CXX_PROPS}")
set(ROOT_NAMESPACE CSC8503CoreClasses)

target_precompile_headers(${PROJECT_NAME} PRIVATE
 <fstream>
 <sstream>
 <iostream>
 <iosfwd>

 <memory>
 <string>
 <thread>
 <filesystem>
 <functional>
 <assert.h>
 <chrono>

 <unordered_set>
 <set>
 <vector>
 <unordered_map>
 <map>
 <stack>


 "../NCLCoreClasses/Vector.h"
 "../NCLCoreClasses/Quaternion.h"
 "../NCLCoreClasses/Plane.h"
 "../NCLCoreClasses/Matrix.h"
)
