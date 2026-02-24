add_library(loggers)
add_library(NCL::Loggers ALIAS loggers)

target_sources(loggers
  PUBLIC
  FILE_SET HEADERS
  PRIVATE
    net-logger.cpp
    phys-logger.cpp
    ncl-logger.cpp
)

include(spdlog)
link_spdlog(loggers PUBLIC)
