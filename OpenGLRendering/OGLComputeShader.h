/******************************************************************************
This file is part of the Newcastle OpenGL Tutorial Series

Author:Rich Davison
Contact:richgdavison@gmail.com
License: MIT (see LICENSE file at the top of the source tree)
*/////////////////////////////////////////////////////////////////////////////
#pragma once

#include "gl/shaders.hpp"
#include <Vector.h>
#include <string>

namespace NCL::Rendering {

  class OGLComputeShader {
  public:
    OGLComputeShader(const std::string& s);

    void Bind() const;
    void Unbind();

    // how many thread groups should be launched?
    // number of threads within a group is determined shader side
    void Execute(unsigned int x, unsigned int y = 1, unsigned int z = 1) const;

    [[nodiscard]] Maths::Vector3i GetThreadGroupSize() const {
      return threadsInGroup;
    }

  protected:
    gl::Program program;
    Maths::Vector3i threadsInGroup;
  };
} // namespace NCL::Rendering
