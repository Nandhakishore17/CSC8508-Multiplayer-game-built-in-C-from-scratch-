
file(GLOB_RECURSE SOURCE_FILES "*.h" "*.cpp" "*.hpp")

add_library(PuzzleElements STATIC ${SOURCE_FILES}  "Events/PressurePlateEvents.h" "Components/CableComponent.h" "Events/CableEvents.h" "Systems/CableSystem.h" "Systems/CableSystem.cpp" "Components/GeneratorComponent.h" "Events/GeneratorEvents.h" "Systems/GeneratorSystem.h" "Systems/GeneratorSystem.cpp" )

target_include_directories(PuzzleElements PUBLIC 
    ${CMAKE_CURRENT_SOURCE_DIR} 
)
target_include_directories(PuzzleElements PRIVATE 
    ${PROJECT_SOURCE_DIR}/loggers
)
target_link_libraries(PuzzleElements PUBLIC
    CSC8503::Core
    NCLCoreClasses   
    NCL::ecs             
    EnTT::EnTT
    Jolt::Jolt
    loggers
    CSC8503::CSC8503
)
