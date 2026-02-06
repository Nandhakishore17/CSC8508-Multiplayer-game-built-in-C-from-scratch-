#include "gl/ogl-logger.hpp"
#include <filesystem>
#include <fstream>
#include <gl/shaders.hpp>

namespace gl {
  std::optional<Shader> Shader::fromSource(std::string_view str,
                                           Shader::Type type) {
    auto id = glCreateShader(type);
    const char* src = str.data();
    glShaderSource(id, 1, &src, nullptr);
    glCompileShader(id);
    GLint compileSuccess = 0;
    glGetShaderiv(id, GL_COMPILE_STATUS, &compileSuccess);

    if (compileSuccess == GL_TRUE) {
      return Shader(type, id);
    }

    int logLength = 0;
    glGetShaderiv(id, GL_INFO_LOG_LENGTH, &logLength);
    if (logLength) {
      std::string temp(logLength, ' ');
      glGetShaderInfoLog(id, logLength, nullptr, temp.data());
      OGL_ERROR("Failed to compile shader: {}", temp);
    }

    return std::nullopt;
  }

  Shader::~Shader() {
    if (m_id != 0) {
      glDeleteShader(m_id);
    }
  }

  bool Program::handleLinkFail(const GLuint id) {
    GLint success;
    glGetProgramiv(id, GL_LINK_STATUS, &success);
    if (!success) {
      GLint logLength;
      glGetProgramiv(id, GL_INFO_LOG_LENGTH, &logLength);
      if (logLength <= 0)
        return false;
      std::string infoLog(logLength, '\0');
      glGetProgramInfoLog(id, logLength, nullptr, infoLog.data());
      OGL_ERROR("Program linking failed: {}", infoLog);
      glDeleteProgram(id);
      return true;
    }

    return false;
  }
} // namespace gl
