
file(GLOB_RECURSE SOURCE_FILES "*.h" "*.cpp" "*.hpp")

add_library(PuzzleElements STATIC ${SOURCE_FILES} )

target_include_directories(PuzzleElements PUBLIC 
    ${CMAKE_CURRENT_SOURCE_DIR} 
)

target_link_libraries(PuzzleElements PUBLIC
    CSC8503::Core
    NCLCoreClasses   
    NCL::ecs             
    EnTT::EnTT
)
