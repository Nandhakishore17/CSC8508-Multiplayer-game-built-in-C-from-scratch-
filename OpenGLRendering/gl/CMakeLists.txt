cmake_minimum_required(VERSION 3.15..4.0)

project(gl VERSION 0.1.0 LANGUAGES CXX)

add_library(glad STATIC)
set_target_properties(glad PROPERTIES LINKER_LANGUAGE C)

add_library(${PROJECT_NAME})
add_library(${PROJECT_NAME}::${PROJECT_NAME} ALIAS ${PROJECT_NAME})


message(STATUS "Module path: ${CMAKE_MODULE_PATH}")

option(SHADERS_IN_RUNTIME_DIR "Whether the shaders are located in the runtime dir" FALSE)

if(SHADERS_IN_RUNTIME_DIR)
  target_compile_definitions(${PROJECT_NAME} PUBLIC SHADERS_IN_RUNTIME_DIR)
endif()

include(spdlog)
link_spdlog(${PROJECT_NAME} PUBLIC)

add_subdirectory(src)
add_subdirectory(include)

target_precompile_headers(${PROJECT_NAME} PUBLIC <glad/glad.h>)

target_link_libraries(${PROJECT_NAME} PUBLIC
    glad
    opengl32.lib
    NCL::Core
)
