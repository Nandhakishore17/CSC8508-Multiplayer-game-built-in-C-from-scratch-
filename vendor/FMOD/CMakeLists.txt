cmake_minimum_required(VERSION 3.16)
project(FMODWrapper NONE)

# Skip FMOD entirely for PS5 builds
if(PS5)
    message(STATUS "PS5 build detected - FMOD audio disabled")
    
    # Create dummy target so linking doesn't fail
    add_library(FMOD::FMOD INTERFACE IMPORTED GLOBAL)
    set_target_properties(FMOD::FMOD PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}"
    )
    
    # Set dummy cache variables
    set(FMOD_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}" CACHE PATH "FMOD include directory (dummy for PS5)")
    set(FMOD_LIB_FILE "" CACHE FILEPATH "FMOD library file (unused on PS5)")
    set(FMOD_RUNTIME_LIBRARY_PATH "" CACHE FILEPATH "FMOD runtime library (unused on PS5)")
    
    message(STATUS "FMOD audio disabled for PS5 build")
    return()
endif()

# Default FMOD root is this folder; can be overridden from top-level CMake if needed
set(FMOD_ROOT "${CMAKE_CURRENT_SOURCE_DIR}" CACHE PATH "Path to FMOD root (vendor/FMOD)")

# Try common include locations inside the FMOD vendor layout
set(_inc_candidates
  "${FMOD_ROOT}/api/core/inc"
  "${FMOD_ROOT}/api/inc"
  "${FMOD_ROOT}/inc"
)

set(FMOD_INCLUDE_DIR "")
foreach(_c IN LISTS _inc_candidates)
  if(EXISTS "${_c}")
    set(FMOD_INCLUDE_DIR "${_c}")
    break()
  endif()
endforeach()

if(NOT FMOD_INCLUDE_DIR)
  message(FATAL_ERROR "FMOD include directory not found under ${FMOD_ROOT}. Checked: ${_inc_candidates}")
endif()

# Helper: create imported target from a chosen library file
function(_create_fmod_imported_target libfile runtimefile)
  add_library(FMOD::FMOD UNKNOWN IMPORTED GLOBAL)
  set_target_properties(FMOD::FMOD PROPERTIES
    IMPORTED_LOCATION "${libfile}"
    INTERFACE_INCLUDE_DIRECTORIES "${FMOD_INCLUDE_DIR}"
  )

  if(runtimefile)
    set(FMOD_RUNTIME_LIBRARY_PATH "${runtimefile}" CACHE FILEPATH "FMOD runtime library (shared) or DLL (if present)")
  else()
    set(FMOD_RUNTIME_LIBRARY_PATH "" CACHE FILEPATH "FMOD runtime library (shared) or DLL (if present)")
  endif()
endfunction()

# Platform specific search
if(WIN32)
  if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(_platform_subdir "x64")
  else()
    set(_platform_subdir "x86")
  endif()

  set(_lib_candidates
    "${FMOD_ROOT}/api/core/lib/${_platform_subdir}"
    "${FMOD_ROOT}/api/lib/${_platform_subdir}"
    "${FMOD_ROOT}/lib/${_platform_subdir}"
  )

  set(FMOD_LIB_DIR "")
  foreach(_l IN LISTS _lib_candidates)
    if(EXISTS "${_l}")
      set(FMOD_LIB_DIR "${_l}")
      break()
    endif()
  endforeach()

  if(NOT FMOD_LIB_DIR)
    message(FATAL_ERROR "FMOD lib directory not found for platform ${_platform_subdir}. Checked: ${_lib_candidates}")
  endif()

  # Prefer .lib
  file(GLOB _found_libs "${FMOD_LIB_DIR}/*.lib")
  if(NOT _found_libs)
    message(FATAL_ERROR "No .lib found in ${FMOD_LIB_DIR}")
  endif()
  list(GET _found_libs 0 FMOD_LIB_FILE)

  # Try to locate a runtime DLL (optional)
  file(GLOB _found_dlls "${FMOD_LIB_DIR}/*.dll")
  if(_found_dlls)
    list(GET _found_dlls 0 FMOD_RUNTIME_DLL)
  else()
    set(FMOD_RUNTIME_DLL "")
  endif()

  _create_fmod_imported_target("${FMOD_LIB_FILE}" "${FMOD_RUNTIME_DLL}")

elseif(APPLE)
  # Common macOS FMOD layout (try a few sensible locations)
  set(_lib_candidates
    "${FMOD_ROOT}/api/macos/lib"
    "${FMOD_ROOT}/api/osx/lib"
    "${FMOD_ROOT}/api/lib"
    "${FMOD_ROOT}/lib"
  )

  set(FMOD_LIB_DIR "")
  foreach(_l IN LISTS _lib_candidates)
    if(EXISTS "${_l}")
      set(FMOD_LIB_DIR "${_l}")
      break()
    endif()
  endforeach()

  if(NOT FMOD_LIB_DIR)
    message(FATAL_ERROR "FMOD lib directory not found on macOS. Checked: ${_lib_candidates}")
  endif()

  # Prefer dynamic libs (.dylib) then static (.a)
  file(GLOB _found_dylibs "${FMOD_LIB_DIR}/*.dylib")
  file(GLOB _found_as "${FMOD_LIB_DIR}/*.a")

  if(_found_dylibs)
    list(GET _found_dylibs 0 FMOD_LIB_FILE)
    set(FMOD_RUNTIME_LIB "${FMOD_LIB_FILE}")
  elseif(_found_as)
    list(GET _found_as 0 FMOD_LIB_FILE)
    set(FMOD_RUNTIME_LIB "")
  else()
    message(FATAL_ERROR "No FMOD .dylib or .a found in ${FMOD_LIB_DIR}")
  endif()

  _create_fmod_imported_target("${FMOD_LIB_FILE}" "${FMOD_RUNTIME_LIB}")

elseif(UNIX AND NOT PS5)  # Added NOT PS5 to be safe
  # Try common Linux FMOD locations
  set(_lib_candidates
    "${FMOD_ROOT}/api/linux/lib/x86_64"
    "${FMOD_ROOT}/api/lib/x64"
    "${FMOD_ROOT}/lib/x64"
    "${FMOD_ROOT}/lib"
    "${FMOD_ROOT}/api/lib"
  )

  set(FMOD_LIB_DIR "")
  foreach(_l IN LISTS _lib_candidates)
    if(EXISTS "${_l}")
      set(FMOD_LIB_DIR "${_l}")
      break()
    endif()
  endforeach()

  if(NOT FMOD_LIB_DIR)
    message(FATAL_ERROR "FMOD lib directory not found on UNIX. Checked: ${_lib_candidates}")
  endif()

  # Prefer shared object (.so) then static (.a)
  file(GLOB _found_sos "${FMOD_LIB_DIR}/*.so" "${FMOD_LIB_DIR}/*.so.*")
  file(GLOB _found_as "${FMOD_LIB_DIR}/*.a")

  if(_found_sos)
    list(GET _found_sos 0 FMOD_LIB_FILE)
    set(FMOD_RUNTIME_LIB "${FMOD_LIB_FILE}")
  elseif(_found_as)
    list(GET _found_as 0 FMOD_LIB_FILE)
    set(FMOD_RUNTIME_LIB "")
  else()
    message(FATAL_ERROR "No FMOD .so or .a found in ${FMOD_LIB_DIR}")
  endif()

  _create_fmod_imported_target("${FMOD_LIB_FILE}" "${FMOD_RUNTIME_LIB}")

else()
  message(STATUS "Unsupported platform for vendor/FMOD - creating dummy target")
  # Create dummy target for other platforms
  add_library(FMOD::FMOD INTERFACE IMPORTED GLOBAL)
  set_target_properties(FMOD::FMOD PROPERTIES
      INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}"
  )
  set(FMOD_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}" CACHE PATH "FMOD include directory (dummy)")
endif()

# Inform user where FMOD was found
if(FMOD_INCLUDE_DIR AND NOT PS5)
  message(STATUS "FMOD include dir: ${FMOD_INCLUDE_DIR}")
  if(DEFINED FMOD_LIB_FILE)
    message(STATUS "FMOD library file: ${FMOD_LIB_FILE}")
  endif()
  if(DEFINED FMOD_RUNTIME_LIBRARY_PATH AND FMOD_RUNTIME_LIBRARY_PATH)
    message(STATUS "FMOD runtime library path: ${FMOD_RUNTIME_LIBRARY_PATH}")
  endif()
endif()