/******************************************************************************
This file is part of the Newcastle OpenGL Tutorial Series

Author:Rich Davison
Contact:richgdavison@gmail.com
License: MIT (see LICENSE file at the top of the source tree)
*/////////////////////////////////////////////////////////////////////////////
#include "OGLShader.h"
#include "Assets.h"
#include "gl/ogl-logger.hpp"

using namespace NCL;
using namespace NCL::Rendering;

using std::string;

GLuint OGLShader::activeProgram = 0;

GLuint shaderTypes[(int)ShaderStages::MAX_SIZE] = {
    GL_VERTEX_SHADER, GL_FRAGMENT_SHADER, GL_GEOMETRY_SHADER,
    GL_TESS_CONTROL_SHADER, GL_TESS_EVALUATION_SHADER};

string shaderNames[(int)ShaderStages::MAX_SIZE] = {
    "Vertex", "Fragment", "Geometry", "Tess. Control", "Tess. Eval"};

OGLShader::OGLShader(const string& vertex, const string& fragment,
                     const string& geometry, const string& domain,
                     const string& hull)
    : Shader(vertex, fragment, geometry, domain, hull) {

  ReloadShader();
}

void OGLShader::ReloadShader() {
  string fileContents = "";
  std::vector<gl::Shader> shaders;
  for (int i = 0; i < (int)ShaderStages::MAX_SIZE; ++i) {
    if (!shaderFiles[i].empty()) {
      if (Assets::ReadTextFile(Assets::SHADERDIR + "glsl/" + shaderFiles[i],
                               fileContents)) {
        Preprocessor(fileContents);

        gl::Shader::Type type;
        switch (i) {
        case ShaderStages::Vertex:
          type = gl::Shader::Type::VERTEX;
          break;
        case ShaderStages::Fragment:
          type = gl::Shader::Type::FRAGMENT;
          break;
        case ShaderStages::Geometry:
          type = gl::Shader::Type::GEOMETRY;
          break;
        default:
          OGL_ASSERT(false, "Shader type not supported yet! (Add it to the "
                            "switch statement)");
        }

        auto res = gl::Shader::fromSource(fileContents, type);
        if (!res) {
          OGL_ERROR("Failed to compile {} shader: {}", shaderNames[i],
                    shaderFiles[i]);
          return;
        } else {
          shaders.push_back(std::move(res.value()));
        }
      }
    }
  }

  if (shaders.empty()) {
    OGL_ERROR("No valid shader files provided!");
    return;
  }

  auto programRes = gl::Program::create(shaders);
  if (!programRes) {
    OGL_ERROR("Failed to link shader program");
    return;
  } else {
    program = std::move(programRes.value());
  }
}

bool OGLShader::Preprocessor(string& shaderFile) {
  size_t lineStart = 0;
  size_t lineEnd = 0;

  std::set<std::string> includes;

  while (true) {
    lineEnd = shaderFile.find('\n', lineStart);
    if (lineEnd == string::npos) {
      return true;
    }

    size_t lineLength = lineEnd - lineStart;

    std::string_view substr =
        std::string_view(shaderFile).substr(lineStart, lineLength);

    size_t hasComment = substr.find("//");
    size_t hasInclude = substr.find("#include");

    if (hasComment == string::npos && hasInclude != string::npos) {
      size_t nameStart = substr.find_first_of("\"");
      size_t nameEnd = substr.find_last_of("\"");

      std::string filename =
          std::string(substr.substr(nameStart + 1, nameEnd - nameStart - 1));

      auto search = includes.find(filename);

      if (search != includes.end()) {
        OGL_ERROR("Preprocessor failure! Recursive inclusion of file {}",
                  filename);
        return false;
      }

      includes.insert(filename);

      std::string newFile;
      if (!Assets::ReadTextFile(Assets::SHADERDIR + filename, newFile)) {
        OGL_ERROR("Preprocessor failure! Can't find file {}", filename);
        return false;
      } else {
        shaderFile.replace(lineStart, lineLength, newFile);
        continue; // Don't move on, the replaced file could have additional
                  // includes!
      }
    }
    lineStart = lineEnd + 1;
  }
  return true;
}
