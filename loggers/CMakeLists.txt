if(PS5)
add_library(loggers INTERFACE)
target_sources(loggers
  INTERFACE
  FILE_SET HEADERS
)
else()
add_library(loggers)
target_sources(loggers
  PUBLIC
  FILE_SET HEADERS
  PRIVATE
    net-logger.cpp
    phys-logger.cpp
    ncl-logger.cpp
    ecs-logger.cpp
    gltf-logger.cpp
)

include(spdlog)
link_spdlog(loggers PUBLIC)
endif()
add_library(NCL::Loggers ALIAS loggers)

if(PS5)
  target_link_libraries(loggers INTERFACE 
    SceAgc_debug_nosubmission
    SceAgcCore_debug_nosubmission
  )
endif()
