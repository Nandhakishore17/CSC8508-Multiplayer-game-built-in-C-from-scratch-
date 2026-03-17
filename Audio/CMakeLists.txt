project(Audio LANGUAGES CXX)

add_library(${PROJECT_NAME} STATIC)
add_library(NCL::Audio ALIAS ${PROJECT_NAME})

set(PHYS_HEADERS
  "AudioManager.h"
)

target_sources(${PROJECT_NAME}
  PUBLIC
  FILE_SET HEADERS
  FILES
    ${PHYS_HEADERS}
  PRIVATE
    AudioManager.cpp
)

target_link_libraries(${PROJECT_NAME} PUBLIC NCL::Loggers CSC8503::Core NCL::Core)
target_include_directories(${PROJECT_NAME} PUBLIC ${JoltPhysics_SOURCE_DIR}/..)
