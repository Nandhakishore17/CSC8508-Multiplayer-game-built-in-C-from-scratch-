project(Physics LANGUAGES CXX)

add_library(${PROJECT_NAME} STATIC)
add_library(NCL::Physics ALIAS ${PROJECT_NAME})

target_sources(${PROJECT_NAME}
  PUBLIC
  FILE_SET HEADERS
  FILES
    PhysicsSetup.h
  PRIVATE
    PhysicsSetup.cpp
)

target_link_libraries(${PROJECT_NAME} PUBLIC Jolt::Jolt NCL::Loggers)
