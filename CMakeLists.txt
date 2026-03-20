cmake_minimum_required(VERSION 3.16 FATAL_ERROR)

set(CMAKE_SYSTEM_VERSION 10.0 CACHE STRING "" FORCE)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# Enforce a single C++ standard across all subprojects (C++17 or higher).
set(CMAKE_CXX_STANDARD 20 CACHE STRING "Global C++ standard" FORCE)
set(CMAKE_CXX_STANDARD_REQUIRED ON CACHE BOOL "Require selected C++ standard" FORCE)
set(CMAKE_CXX_EXTENSIONS OFF CACHE BOOL "Disable compiler-specific C++ extensions" FORCE)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(THREADS_PREFER_PTHREAD_FLAG OFF)

# sccache for a better compilation cache, faster rebuilds
find_program(SCCACHE sccache)

if(SCCACHE_FOUND)
  message(STATUS "Using sccache for compilation")
  set(CMAKE_CXX_COMPILER_LAUNCHER ${sccache})
  set(CMAKE_C_COMPILER_LAUNCHER ${sccache})

  # For MSVC debug information format
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT Embedded)
  cmake_policy(SET CMP0141 NEW)
else()
  message(STATUS "sccache not found, using default compiler")
endif()

include(FetchContent)

project(PS5Starter LANGUAGES CXX)

# FMOD configuration for Jenkins build
set(FMOD_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/FMOD")
add_library(FMOD::FMOD SHARED IMPORTED)
set_target_properties(FMOD::FMOD PROPERTIES
    IMPORTED_LOCATION "${FMOD_DIR}/api/core/lib/x64/fmod.dll"
    IMPORTED_IMPLIB "${FMOD_DIR}/api/core/lib/x64/fmod_vc.lib"
    INTERFACE_INCLUDE_DIRECTORIES "${FMOD_DIR}/api/core/inc"
)

set(CMAKE_USE_PTHREADS_INIT 0)

if(NOT CMAKE_VS_PLATFORM_NAME)
  set(CMAKE_VS_PLATFORM_NAME "x64")
endif()
message("${CMAKE_VS_PLATFORM_NAME} architecture in use")
message("Using toolchain: ${CMAKE_TOOLCHAIN_FILE}")

################################################################################
# Use solution folders feature
################################################################################
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

set(ASSET_ROOT "${CMAKE_SOURCE_DIR}/Assets/" CACHE STRING "")

set(RENDERER_DEBUG_LOG_LEVEL DEBUG CACHE STRING "Set the log level for the rendererer")
set(RENDERER_RELEASE_LOG_LEVEL ERROR CACHE STRING "Set the log level for the rendererer")
set(RENDERER_LOG_LEVEL_OPTIONS "TRACE;DEBUG;INFO;WARN;ERROR;CRITICAL")
set_property(CACHE RENDERER_DEBUG_LOG_LEVEL PROPERTY STRINGS ${RENDERER_LOG_LEVEL_OPTIONS})
set_property(CACHE RENDERER_RELEASE_LOG_LEVEL PROPERTY STRINGS ${RENDERER_LOG_LEVEL_OPTIONS})

add_compile_definitions(ASSETROOTLOCATION="${ASSET_ROOT}"
  $<$<CONFIG:Debug>:RENDERER_LOG_LEVEL=SPDLOG_LEVEL_${RENDERER_DEBUG_LOG_LEVEL}>
  $<$<CONFIG:Release>:RENDERER_LOG_LEVEL=SPDLOG_LEVEL_${RENDERER_RELEASE_LOG_LEVEL}>
  $<$<CONFIG:Debug>:SPDLOG_ACTIVE_LEVEL=SPDLOG_LEVEL_DEBUG>
  $<$<CONFIG:Release>:SPDLOG_ACTIVE_LEVEL=SPDLOG_LEVEL_ERROR>
)

if(MSVC)
  add_compile_definitions("NOMINMAX")
  add_compile_definitions("WIN32_LEAN_AND_MEAN")
endif()

if(PS5)
  add_compile_definitions("_PS5" $<$<CONFIG:Debug>:SCE_AGC_DEBUG=1>)
  include_directories(${PROJECT_NAME} PUBLIC
    "$ENV{SCE_ROOT_DIR}\\Prospero SDKs\\12.000\\target\\include\\"
    "$ENV{SCE_ROOT_DIR}\\Prospero SDKs\\12.000\\target\\include_common\\"
  )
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

# add_subdirectory(vendor/FMOD)

add_subdirectory(Physics)

add_subdirectory(Audio)

if(PS5)
  add_subdirectory(PS5Core)
else()
  add_subdirectory(OpenGLRendering)
endif()

add_subdirectory(CSC8503)

add_subdirectory(PS5Starter)

if(NOT PS5)
  add_subdirectory(editor)
endif()

if(MSVC)
  set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT PS5Starter)
endif()


