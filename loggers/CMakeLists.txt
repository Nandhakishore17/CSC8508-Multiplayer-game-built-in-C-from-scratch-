if (PS5)
  add_library(loggers INTERFACE)
  set(LOG_SOURCES)
else()
  add_library(loggers)
  set(LOG_SOURCES
    ecs-logger.cpp
    gltf-logger.cpp
    net-logger.cpp
    phys-logger.cpp
    ncl-logger.cpp
  )
endif()
add_library(NCL::Loggers ALIAS loggers)

target_sources(loggers
  PUBLIC
  FILE_SET HEADERS
  PRIVATE
  ${LOG_SOURCES}
)

include(spdlog)
if (PS5)
  link_spdlog(loggers INTERFACE)
else()
  link_spdlog(loggers PUBLIC)
endif()
