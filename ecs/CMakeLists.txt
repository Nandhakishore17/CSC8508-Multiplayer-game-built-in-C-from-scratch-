cmake_minimum_required(VERSION 3.15..4.0)

project(ECS LANGUAGES CXX)

add_library(${PROJECT_NAME} STATIC)
add_library(NCL::ecs ALIAS ${PROJECT_NAME})

set_target_properties(${PROJECT_NAME}
    PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

# Deps

FetchContent_Declare(
  entt
  GIT_REPOSITORY https://github.com/skypjack/entt.git
  GIT_TAG v3.16.0
  SYSTEM
)
FetchContent_MakeAvailable(entt)

target_link_libraries(${PROJECT_NAME}
  PUBLIC
    EnTT::EnTT
    NCL::Loggers
)

# Sources

target_sources(${PROJECT_NAME}
   PUBLIC
    FILE_SET HEADERS
    BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
   PRIVATE
    src/ecs-logger.cpp
)
