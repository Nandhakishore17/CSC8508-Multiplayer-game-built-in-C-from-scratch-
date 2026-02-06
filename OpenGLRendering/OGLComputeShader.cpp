/******************************************************************************
This file is part of the Newcastle OpenGL Tutorial Series

Author:Rich Davison
Contact:richgdavison@gmail.com
License: MIT (see LICENSE file at the top of the source tree)
*/////////////////////////////////////////////////////////////////////////////
#include "OGLComputeShader.h"
#include "Assets.h"
#include "gl/ogl-logger.hpp"

using namespace NCL;
using namespace Rendering;
using std::string;

OGLComputeShader::OGLComputeShader(const std::string& s) {
  string fileContents = "";
  Assets::ReadTextFile(Assets::SHADERDIR + s, fileContents);

  auto res = gl::Shader::fromSource(fileContents, gl::Shader::COMPUTE);
  OGL_ASSERT(res.has_value(), "Failed to load compute shader {}", s);

  auto programRes = gl::Program::create(*res);
  OGL_ASSERT(programRes.has_value(), "Failed to link compute shader {}", s);

  glGetProgramiv(programRes->id(), GL_COMPUTE_WORK_GROUP_SIZE,
                 &threadsInGroup.x);

  program = std::move(*programRes);
};

void OGLComputeShader::Execute(unsigned int x, unsigned int y,
                               unsigned int z) const {
  program.bind();
  glDispatchCompute(x, y, z);
}

void OGLComputeShader::Bind() const { program.bind(); }

void OGLComputeShader::Unbind() { glUseProgram(0); }
