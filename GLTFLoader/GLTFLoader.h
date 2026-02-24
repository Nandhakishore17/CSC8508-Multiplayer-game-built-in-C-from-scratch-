#pragma once
#include <functional>
#include <iostream>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "Assets.h"
#include "Material.h"
#include "Matrix.h"
#include "Mesh.h"
#include "MeshAnimation.h"
#include "Texture.h"

#include "Texture.h"
#include "Vector.h"

namespace tinygltf {
  class Model;
}

namespace NCL {
  namespace Assets {
    const ::std::string GLTFDIR(ASSETROOT + "GLTF/");
  }
} // namespace NCL

namespace NCL {
  namespace Rendering {
    class MeshAnimation;
    class Texture;

    enum GLTFAlphaMode { Opaque, Mask, Cutoff };

    struct GLTFMaterialLayer {
      SharedTexture albedo;
      SharedTexture bump;
      SharedTexture occlusion;
      SharedTexture emission;
      SharedTexture metallic;

      Vector4 albedoColour = Vector4(1, 1, 1, 1);
      Vector3 emissionColour = Vector3(0, 0, 0);
      float metallicFactor = 0.0f;
      float roughnessFactor = 1.0f;
      float alphaCutoff = 0.5f;
      bool doubleSided = false;

      GLTFAlphaMode alphaMode = GLTFAlphaMode::Opaque;
      std::string name = "Unnamed Material Layer";
    };

    struct GLTFMaterial {
      std::vector<GLTFMaterialLayer> allLayers;
    };

    struct GLTFNode {
      std::string name;
      uint32_t nodeID = 0;

      uint32_t mesh = ~0u;
      uint32_t material = ~0u;

      Matrix4 localMatrix;
      Matrix4 worldMatrix;

      uint32_t parent = ~0u;
      std::vector<std::shared_ptr<GLTFNode>> children;
    };

    struct GLTFScene {
      std::vector<MeshData> meshes;
      std::vector<SharedMeshAnim> animations;
      std::vector<SharedTexture> textures;

      std::vector<GLTFMaterial> materials;
      std::vector<GLTFMaterialLayer> materialLayers;

      std::vector<std::shared_ptr<GLTFNode>> sceneNodes;
      std::vector<std::shared_ptr<GLTFNode>> rootNodes;
    };

    struct LoadedGLTFNode {
      std::string name;
      uint32_t nodeID = 0;
      std::optional<Mesh> mesh;
      std::optional<Material> material;

      Matrix4 localMatrix;
      Matrix4 worldMatrix;

      std::vector<LoadedGLTFNode> children;
    };

    struct LoadedGLTFScene {
      std::vector<LoadedGLTFNode> nodes;
    };

    class GLTFLoader {
    public:
      using TextureConstructionFunction =
          std::function<NCL::Rendering::SharedTexture(const std::string&)>;

      static bool Load(const std::string& filename, GLTFScene& intoScene);
      static void
      SetTextureConstructionFunction(TextureConstructionFunction func);

      GLTFLoader() = delete;
      ~GLTFLoader() = delete;

    protected:
      struct GLTFSkin {
        std::vector<std::string> localJointNames;
        std::map<int, int> sceneToLocalLookup;
        std::map<int, int> localToSceneLookup;
        std::vector<Maths::Matrix4> worldBindPose;
        std::vector<Maths::Matrix4> worldInverseBindPose;
        Maths::Matrix4 globalTransformInverse;
      };

      struct BaseState {
        uint32_t firstNode;
        uint32_t firstMesh;
        uint32_t firstTex;
        uint32_t firstMat;
        uint32_t firstAnim;
        uint32_t firstMatLayer;
      };

      static void LoadImages(tinygltf::Model& m, GLTFScene& scene,
                             BaseState state, const std::string& rootFile,
                             TextureConstructionFunction texFunc);
      static void LoadMaterials(tinygltf::Model& m, GLTFScene& scene,
                                BaseState state);
      static void LoadSceneNodeData(tinygltf::Model& m, GLTFScene& scene,
                                    BaseState state);
      static void LoadVertexData(tinygltf::Model& m, GLTFScene& scene,
                                 BaseState state);
      static void LoadSkinningData(tinygltf::Model& model, GLTFScene& scene,
                                   int32_t nodeID, int32_t skinID,
                                   BaseState state);
      static void LoadAnimationData(tinygltf::Model& m, GLTFScene& scene,
                                    BaseState state, MeshData& mesh,
                                    GLTFSkin& skin);

      static void AssignNodeMeshes(tinygltf::Model& m, GLTFScene& scene,
                                   BaseState state);

      static TextureConstructionFunction texFunc;
    };
  } // namespace Rendering
} // namespace NCL
