/******************************************************************************
This file is part of the Newcastle OpenGL Tutorial Series

Author:Rich Davison
Contact:richgdavison@gmail.com
License: MIT (see LICENSE file at the top of the source tree)
*/////////////////////////////////////////////////////////////////////////////
#pragma once
#include "Shader.h"
#include "gl/shaders.hpp"
#include "glad\glad.h"
#include <memory>
#include <string>

namespace NCL::Rendering {
  using UniqueOGLShader = std::unique_ptr<class OGLShader>;
  using SharedOGLShader = std::shared_ptr<class OGLShader>;

  class OGLShader : public Shader {
  public:
    OGLShader(const std::string& vertex, const std::string& fragment,
              const std::string& geometry = "", const std::string& domain = "",
              const std::string& hull = "");
    ~OGLShader() = default;

    void ReloadShader() override;

    static bool Preprocessor(std::string& shaderFile);

    void bind() const { program.bind(); }

    [[nodiscard]] bool isValid() const { return program.isValid(); }

  protected:
    gl::Program program;

    static GLuint activeProgram;
  };
} // namespace NCL::Rendering
