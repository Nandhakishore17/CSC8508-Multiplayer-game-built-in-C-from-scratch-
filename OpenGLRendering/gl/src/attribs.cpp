#include "gl/attribs.hpp"
#include "gl/ogl-logger.hpp"

namespace gl {
  GLint UNIFORM_BUFFER_OFFSET_ALIGNMENT = 0;
  GLint TEXTURE_MAX_LEVEL = 0;

  void initAttribs() {
    glGetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT,
                  &UNIFORM_BUFFER_OFFSET_ALIGNMENT);
    OGL_DEBUG("Uniform buffer offset alignment: {}",
              UNIFORM_BUFFER_OFFSET_ALIGNMENT);
  }
} // namespace gl
