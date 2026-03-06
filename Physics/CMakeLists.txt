project(Physics LANGUAGES CXX)

add_library(${PROJECT_NAME} STATIC)
add_library(NCL::Physics ALIAS ${PROJECT_NAME})

target_sources(${PROJECT_NAME}
  PUBLIC
  FILE_SET HEADERS
  FILES
    PhysicsSetup.h
    Jolt/Core/PlatformBlue.h
  PRIVATE
    PhysicsSetup.cpp
)

target_link_libraries(${PROJECT_NAME} PUBLIC Jolt NCL::Loggers)
target_include_directories(${PROJECT_NAME} PUBLIC ${JoltPhysics_SOURCE_DIR}/..)
