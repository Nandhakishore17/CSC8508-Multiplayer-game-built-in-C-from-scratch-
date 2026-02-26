#pragma once

#include "GLTFLoader.h"
#include "Mesh.h"
#include "Shader.h"
#include "Texture.h"

namespace NCL {
  namespace CSC8503 {

    class GameTechRendererInterface {
    public:
      virtual ~GameTechRendererInterface() = default;

      ::NCL::Rendering::Mesh LoadMesh(const std::string& name) {
        return LoadMeshes({name})[0];
      }

      virtual std::vector<Rendering::Mesh>
      LoadMeshes(const std::vector<std::string>& names) = 0;
      virtual Rendering::LoadedGLTFScene LoadGltf(const std::string& name) = 0;
      virtual Rendering::SharedTexture LoadTexture(const std::string& name) = 0;
      virtual ::NCL::Rendering::SharedShader
      LoadShader(const std::string& vertex, const std::string& fragment) = 0;

      virtual Rendering::SharedTexture
      LoadCubemap(const std::string& right, const std::string& left,
                  const std::string& up, const std::string& down,
                  const std::string& front, const std::string& back) = 0;

      GameTechRendererInterface& setCubeMesh(const Rendering::Mesh& m) {
        meshes.cube = m;
        return *this;
      }

      GameTechRendererInterface& setSphereMesh(const Rendering::Mesh& m) {
        meshes.sphere = m;
        return *this;
      }

    protected:
      struct Meshes {
        Rendering::Mesh cube;
        Rendering::Mesh sphere;
      };

      Meshes meshes{};
    };
  } // namespace CSC8503
} // namespace NCL
