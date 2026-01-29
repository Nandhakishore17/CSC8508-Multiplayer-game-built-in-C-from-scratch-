
target_sources(glad PRIVATE
  glad.c
  glad_wgl.c
)

target_sources(${PROJECT_NAME}
  PRIVATE
  FILE_SET privateHeaders
  TYPE HEADERS
  PRIVATE
    buffer.cpp
    vao.cpp
    shaders.cpp
    attribs.cpp
    debug.cpp
    texture.cpp
    ogl-logger.cpp
)
