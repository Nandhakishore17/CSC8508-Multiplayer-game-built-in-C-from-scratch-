cmake_minimum_required(VERSION 3.16.0 FATAL_ERROR)

set(CMAKE_SYSTEM_VERSION 10.0 CACHE STRING "" FORCE)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

set(CMAKE_CXX_STANDARD 20) # Was originally 17
# add_compile_options(-std=c++17) # Should be set because of above

set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# sccache for a better compilation cache, faster rebuilds
find_program(SCCACHE sccache)

if(SCCACHE_FOUND)
  message(STATUS "Using sccache for compilation")
  set(CMAKE_CXX_COMPILER_LAUNCHER ${SCCACHED})
  set(CMAKE_C_COMPILER_LAUNCHER ${SCCACHE})

  # For MSVC debug information format
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT Embedded)
  cmake_policy(SET CMP0141 NEW)
else()
  message(STATUS "sccache not found, using default compiler")
endif()

include(FetchContent)

project(PS5Starter LANGUAGES CXX)

if(NOT CMAKE_VS_PLATFORM_NAME)
  set(CMAKE_VS_PLATFORM_NAME "x64")
endif()
message("${CMAKE_VS_PLATFORM_NAME} architecture in use")

################################################################################
# Use solution folders feature
################################################################################
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

set(COMPILE_ASSET_ROOT "${CMAKE_SOURCE_DIR}/Assets/" CACHE STRING "")

set(DEBUG_ASSET_ROOT "${CMAKE_SOURCE_DIR}/Assets/" CACHE STRING "")
set(RELEASE_ASSET_ROOT "${CMAKE_SOURCE_DIR}/Assets/" CACHE STRING "")

set(RENDERER_LOG_LEVEL DEBUG CACHE STRING "Set the log level for the rendererer")
set(RENDERER_LOG_LEVEL_OPTIONS "TRACE;DEBUG;INFO;WARN;ERROR;CRITICAL")
set_property(CACHE RENDERER_LOG_LEVEL PROPERTY STRINGS ${RENDERER_LOG_LEVEL_OPTIONS})

add_compile_definitions(ASSETROOTLOCATION="${DEBUG_ASSET_ROOT}" RENDERER_LOG_LEVEL=SPDLOG_LEVEL_${RENDERER_LOG_LEVEL})

if(MSVC)
  add_compile_definitions("NOMINMAX")
  add_compile_definitions("WIN32_LEAN_AND_MEAN")
endif()

if(PS5)
  add_compile_definitions("USEAGC")
  add_compile_definitions("_PS5")
endif()

include (Jolt)

################################################################################
# Sub-projects
################################################################################
add_subdirectory(loggers)
add_subdirectory(NCLCoreClasses)
add_subdirectory(GLTFLoader)

add_subdirectory(ecs)

add_subdirectory(PuzzleElements)

add_subdirectory(CSC8503CoreClasses)

add_subdirectory(vendor/imgui)

add_subdirectory(Physics)

if(PS5)
  add_subdirectory(PS5Core)
elseif(USEVULKAN)
  add_subdirectory(VulkanRendering)
else()
  add_subdirectory(OpenGLRendering)
endif()

add_subdirectory(CSC8503)

add_subdirectory(PS5Starter)

if(MSVC)
  set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT PS5Starter)
endif()
