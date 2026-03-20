#pragma once

#include "GLTFLoader.h"
#include "Mesh.h"
#include "MeshMaterial.h"
#include "Shader.h"
#include "Texture.h"
#include "components/animation.hpp"
#include "ncl-logger.hpp"

namespace NCL {
  namespace CSC8503 {

    class GameTechRendererInterface {
    public:
      virtual ~GameTechRendererInterface() = default;

      ::NCL::Rendering::Mesh LoadMesh(const std::string& name) {
        auto meshes = LoadMeshes({name});
        NCL_ASSERT(meshes.size() == 1,
                   "Load mesh did not return 1 mesh, returned: {}",
                   meshes.size());
        return meshes.front();
      }

      virtual std::vector<Rendering::Mesh>
      LoadMeshes(const std::vector<std::string>& names) = 0;
      std::vector<Rendering::Mesh> virtual LoadMeshes(
          const std::vector<Rendering::MeshData>& data) = 0;
      virtual Rendering::LoadedGLTFScene LoadGltf(const std::string& name) = 0;
      virtual Rendering::SharedTexture LoadTexture(const std::string& name) = 0;
      virtual components::Animation
      LoadAnimation(const Rendering::MeshData& meshData,
                    const Rendering::MeshAnimation& animation) = 0;
      virtual Rendering::Material
      LoadMaterial(const NCL::Rendering::MeshMaterial& mat) = 0;

      virtual std::vector<uint32_t> LoadMaterialLayers(
          const std::vector<Rendering::GLTFMaterialLayer>& layers) = 0;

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
