project(Physics LANGUAGES CXX)

add_library(${PROJECT_NAME} STATIC)
add_library(NCL::Physics ALIAS ${PROJECT_NAME})

set(PHYS_HEADERS
  "PhysicsSetup.h"
)

if (PS5)
list(APPEND PHYS_HEADERS "Jolt/Core/PlatformBlue.h")
endif()

target_sources(${PROJECT_NAME}
  PUBLIC
  FILE_SET HEADERS
  FILES
    ${PHYS_HEADERS}
  PRIVATE
    PhysicsSetup.cpp
)

target_link_libraries(${PROJECT_NAME} PUBLIC Jolt NCL::Loggers CSC8503::Core NCL::Core)
target_include_directories(${PROJECT_NAME} PUBLIC ${JoltPhysics_SOURCE_DIR}/..)
