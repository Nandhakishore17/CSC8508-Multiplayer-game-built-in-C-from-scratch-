#pragma once

#include "GLTFLoader.h"
#include "Mesh.h"
#include "Shader.h"
#include "Texture.h"

namespace NCL::CSC8503 {

  class GameTechRendererInterface {
  public:
    Rendering::Mesh LoadMesh(const std::string& name) {
      return LoadMeshes({name})[0];
    }

    virtual std::vector<Rendering::Mesh>
    LoadMeshes(const std::vector<std::string>& names) = 0;
    virtual Rendering::LoadedGLTFScene LoadGltf(const std::string& name) = 0;
    virtual Rendering::SharedTexture LoadTexture(const std::string& name) = 0;
    virtual Rendering::SharedShader LoadShader(const std::string& vertex,
                                               const std::string& fragment) = 0;
  };
} // namespace NCL::CSC8503
