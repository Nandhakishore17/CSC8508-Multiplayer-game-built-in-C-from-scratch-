#include "GLTFLoader.h"
#include "gltf-logger.hpp"
#define TINYGLTF_IMPLEMENTATION
#define TINYGLTF_USE_CPP14
#define TINYGLTF_NO_INCLUDE_STB_IMAGE
#define TINYGLTF_NO_INCLUDE_STB_IMAGE_WRITE
#define TINYGLTF_NO_EXTERNAL_IMAGE
#define TINYGLTF_NO_STB_IMAGE
#define TINYGLTF_NO_STB_IMAGE_WRITE
#include "tiny_gltf.h"

#include "Maths.h"
#include "Quaternion.h"
#include "Vector.h"

#include "Texture.h"
#include "TextureLoader.h"

#include "Mesh.h"
#include "MeshAnimation.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <stack>

using namespace tinygltf;
using namespace NCL;
using namespace NCL::Maths;
using namespace NCL::Rendering;
using NCL::Rendering::Texture;

GLTFLoader::TextureConstructionFunction GLTFLoader::texFunc = nullptr;

const std::string GLTFAttributeTags[] = {
    "POSITION", "COLOR",     "TEXCOORD_0", "NORMAL",
    "TANGENT",  "WEIGHTS_0", "JOINTS_0",
};

void GLTFLoader::SetTextureConstructionFunction(
    TextureConstructionFunction func) {
  GLTFLoader::texFunc = func;
}

template <typename T, typename F>
void iterateAcessor(const tinygltf::Accessor &accessor,
                    const tinygltf::Model &model, F func) {
  const tinygltf::BufferView &v = model.bufferViews[accessor.bufferView];
  const tinygltf::Buffer &b = model.buffers[v.buffer];
  const unsigned char *data = &(b.data[v.byteOffset + accessor.byteOffset]);
  uint32_t stride = accessor.ByteStride(v);

  for (size_t i = 0; i < accessor.count; ++i) {
    const T *aData = (const T *)(data + (stride * i));
    func(i, *aData);
  }
}

template <class toType, class fromType>
void ReadDataInternal(toType *destination, const Accessor &accessor,
                      const Model &model, int firstElement, int elementCount) {
  const BufferView &v = model.bufferViews[accessor.bufferView];
  const Buffer &b = model.buffers[v.buffer];
  const unsigned char *data = &(b.data[v.byteOffset + accessor.byteOffset]);
  int stride = accessor.ByteStride(v);

  int inAxisCount = 1;

  if (accessor.type == TINYGLTF_TYPE_VEC2) {
    inAxisCount = 2;
  } else if (accessor.type == TINYGLTF_TYPE_VEC3) {
    inAxisCount = 3;
  } else if (accessor.type == TINYGLTF_TYPE_VEC4) {
    inAxisCount = 4;
  }

  size_t realCount = std::min((size_t)elementCount, accessor.count);

  for (int i = firstElement; i < (firstElement + realCount); ++i) {
    fromType *aData = (fromType *)(data + (stride * i));
    for (int j = 0; j < inAxisCount; ++j) {
      *destination = (toType)*aData;
      destination++;
      aData++;
    }
  }
}

template <class toType>
void ReadData(const Accessor &accessor, const Model &model, void *d,
              int firstElement = 0, int elementCount = -1) {
  toType *destination = (toType *)d;
  if (accessor.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT) {
    ReadDataInternal<toType, unsigned int>(destination, accessor, model,
                                           firstElement, elementCount);
  } else if (accessor.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE) {
    ReadDataInternal<toType, unsigned char>(destination, accessor, model,
                                            firstElement, elementCount);
  } else if (accessor.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT) {
    ReadDataInternal<toType, unsigned short>(destination, accessor, model,
                                             firstElement, elementCount);
  } else if (accessor.componentType == TINYGLTF_COMPONENT_TYPE_FLOAT) {
    ReadDataInternal<toType, float>(destination, accessor, model, firstElement,
                                    elementCount);
  } else if (accessor.componentType == TINYGLTF_COMPONENT_TYPE_DOUBLE) {
    ReadDataInternal<toType, double>(destination, accessor, model, firstElement,
                                     elementCount);
  }
}

template <class vecType, class elemType>
void CopyVectorData(std::vector<vecType> &vec, size_t destStart,
                    const Accessor &accessor, const Model &model) {
  ReadData<elemType>(accessor, model, &vec[destStart]);
}

void GetInterpolationData(float forTime, int &indexA, int &indexB, float &t,
                          const Accessor &accessor, const Model &model) {
  const auto &inBufferView = model.bufferViews[accessor.bufferView];
  const auto &inBuffer = model.buffers[inBufferView.buffer];

  const unsigned char *inData =
      inBuffer.data.data() + inBufferView.byteOffset + accessor.byteOffset;
  int stride = accessor.ByteStride(inBufferView);

  float a = 0.0f;
  float b = 0.0f;

  if (accessor.componentType == TINYGLTF_COMPONENT_TYPE_DOUBLE) {
    double *ddata = (double *)inData;
    for (int i = 0; i < accessor.count; ++i) {
      if (ddata[i] > forTime) {
        indexA = i > 1 ? (i - 1) : 0;
        indexB = i;
        b = (float)*((double *)(inData + (stride * indexB)));
        a = (float)*((double *)(inData + (stride * indexA)));
        break;
      }
    }
  } else if (accessor.componentType == TINYGLTF_COMPONENT_TYPE_FLOAT) {
    float *fdata = (float *)inData;
    for (int i = 0; i < accessor.count; ++i) {
      if (fdata[i] > forTime || i == accessor.count - 1) {
        indexA = i > 0 ? (i - 1) : 0;
        indexB = i;
        b = *(float *)(inData + (stride * indexB));
        a = *(float *)(inData + (stride * indexA));
        break;
      }
    }
  }
  if (indexA == indexB) {
    t = 0.0f;
  } else {
    t = std::clamp((forTime - a) / (b - a), 0.0f, 1.0f);
  }
}

Quaternion GetSlerpQuaterion(float t, int indexA, int indexB,
                             const Accessor &accessor, Model &model) {
  Quaternion qa;
  Quaternion qb;

  ReadData<float>(accessor, model, (float *)&qa, indexA, 1);
  ReadData<float>(accessor, model, (float *)&qb, indexB, 1);

  if (indexA == indexB) {
    return qa;
  }
  return Quaternion::Slerp(qa, qb, t);
}

template <class vecType>
vecType GetInterpolatedVector(float t, int indexA, int indexB,
                              const Accessor &accessor, Model &model) {
  vecType a;
  vecType b;
  ReadData<float>(accessor, model, (float *)&a, indexA, 1);
  ReadData<float>(accessor, model, (float *)&b, indexB, 1);

  if (indexA == indexB) {
    return a;
  }

  return (a * (1.0f - t)) + (b * t);
}

bool GLTFLoader::Load(const std::string &filename, GLTFScene &intoScene) {
  TinyGLTF gltf;
  Model model;

  GLTF_ASSERT(
      texFunc,
      "GLTFLoader is missing a texture construction function! Please set one "
      "with "
      "GLTFLoader::SetTextureConstructionFunction before loading any models.");

  std::string err;
  std::string warn;

  if (!gltf.LoadASCIIFromFile(&model, &err, &warn,
                              NCL::Assets::GLTFDIR + filename)) {
    GLTF_ERROR("Failed to load GLTF model {}. Error: {}", filename, err);
    return false;
  }
  if (!warn.empty()) {
    GLTF_WARN("GLTF model {} loaded with warnings: {}", filename, warn);
  }

  BaseState state;
  state.firstAnim = intoScene.animations.size();
  state.firstMat = intoScene.materials.size();
  state.firstMatLayer = intoScene.materialLayers.size();
  state.firstMesh = intoScene.meshes.size();
  state.firstNode = intoScene.sceneNodes.size();
  state.firstTex = intoScene.textures.size();

  LoadImages(model, intoScene, state, filename, texFunc);
  LoadMaterials(model, intoScene, state);
  LoadSceneNodeData(model, intoScene, state);

  LoadVertexData(model, intoScene, state);
  AssignNodeMeshes(model, intoScene, state);

  // LoadSkinningData(model, intoScene, state);

  GLTF_DEBUG("Finished loading GLTF model {}. Meshes: {}, Materials: {}, "
             "Material Layers: {}, "
             "Textures: {}, Animations: {}",
             filename, model.meshes.size(), intoScene.materials.size(),
             intoScene.materialLayers.size(), model.images.size(),
             model.animations.size());

  return true;
}

void GLTFLoader::LoadImages(tinygltf::Model &m, GLTFScene &scene,
                            BaseState state, const std::string &rootFile,
                            TextureConstructionFunction texFunc) {
  std::map<std::string, NCL::Rendering::SharedTexture> loadedTexturesMap;

  std::filesystem::path p = rootFile;
  std::filesystem::path subPath = p.parent_path();

  for (const auto &i : m.images) {
    std::filesystem::path imagePath =
        std::filesystem::path(NCL::Assets::GLTFDIR);
    imagePath += std::filesystem::path(p.parent_path());
    imagePath.append(i.uri);
    std::string pathString = imagePath.string();

    SharedTexture tex = texFunc(pathString);

    scene.textures.push_back(tex);
    loadedTexturesMap.insert({i.uri, tex});
  }
}

void GLTFLoader::LoadMaterials(tinygltf::Model &m, GLTFScene &scene,
                               BaseState state) {
  scene.materialLayers.reserve(scene.materialLayers.size() +
                               m.materials.size());
  for (const auto &m : m.materials) {
    GLTFMaterialLayer layer;
    layer.albedo =
        m.pbrMetallicRoughness.baseColorTexture.index >= 0
            ? scene.textures[state.firstTex +
                             m.pbrMetallicRoughness.baseColorTexture.index]
            : nullptr;
    layer.metallic = m.pbrMetallicRoughness.metallicRoughnessTexture.index >= 0
                         ? scene.textures[state.firstTex +
                                          m.pbrMetallicRoughness
                                              .metallicRoughnessTexture.index]
                         : nullptr;

    layer.bump = m.normalTexture.index >= 0
                     ? scene.textures[state.firstTex + m.normalTexture.index]
                     : nullptr;
    layer.occlusion =
        m.occlusionTexture.index >= 0
            ? scene.textures[state.firstTex + m.occlusionTexture.index]
            : nullptr;
    layer.emission =
        m.emissiveTexture.index >= 0
            ? scene.textures[state.firstTex + m.emissiveTexture.index]
            : nullptr;

    layer.metallicFactor = m.pbrMetallicRoughness.metallicFactor;
    layer.roughnessFactor = m.pbrMetallicRoughness.roughnessFactor;
    layer.alphaCutoff = m.alphaCutoff;

    if (!m.alphaMode.empty()) {
      if (m.alphaMode == "MASK") {
        layer.alphaMode = GLTFAlphaMode::Mask;
      } else if (m.alphaMode == "OPAQUE") {
        layer.alphaMode = GLTFAlphaMode::Opaque;
      } else if (m.alphaMode == "CUTOFF") {
        layer.alphaMode = GLTFAlphaMode::Cutoff;
      }
    }

    if (!m.name.empty()) {
      layer.name = m.name;
    }

    layer.doubleSided = m.doubleSided;

    if (m.pbrMetallicRoughness.baseColorFactor.size() == 4) {
      layer.albedoColour.x = m.pbrMetallicRoughness.baseColorFactor[0];
      layer.albedoColour.y = m.pbrMetallicRoughness.baseColorFactor[1];
      layer.albedoColour.z = m.pbrMetallicRoughness.baseColorFactor[2];
      layer.albedoColour.w = m.pbrMetallicRoughness.baseColorFactor[3];
    }

    scene.materialLayers.push_back(layer);
  }
}

void GLTFLoader::LoadVertexData(tinygltf::Model &model, GLTFScene &scene,
                                BaseState state) {
  std::vector<MeshData::Vertex> vertices;
  std::vector<MeshData::Skin> skinData;
  std::vector<unsigned int> indices;
  std::vector<SubMesh> subMeshes;

  for (const auto &m : model.meshes) {
    auto mesh = MeshData{};

    if (m.primitives.empty()) {
      continue;
    }

    subMeshes.clear();
    vertices.clear();
    skinData.clear();
    indices.clear();

    bool hasAttribute[VertexAttribute::MAX_ATTRIBUTES] = {false};

    Material material;
    material.indices.reserve(m.primitives.size());

    for (const auto &p : m.primitives) {

      subMeshes.push_back(SubMesh{
          .start = (int)indices.size(),
          .count = static_cast<int>(model.accessors[p.indices].count),
      });

      if (p.material >= 0) {
        material.indices.push_back(state.firstMatLayer + p.material);
      } else {
        material.indices.push_back(0);
      }

      auto firstVertex = vertices.size();

      std::map<std::string, int>::const_iterator
          vPrims[VertexAttribute::MAX_ATTRIBUTES];

      for (int i = 0; i < VertexAttribute::MAX_ATTRIBUTES; ++i) {
        vPrims[i] = p.attributes.find(GLTFAttributeTags[i]);
      }

      if (vPrims[VertexAttribute::Positions] != p.attributes.end()) {
        Accessor &a =
            model.accessors[vPrims[VertexAttribute::Positions]->second];

        vertices.resize(firstVertex + a.count);

        iterateAcessor<Vector3>(
            a, model, [&](uint32_t index, const Vector3 &position) {
              vertices[firstVertex + index].position = position;
            });
      }
      if (vPrims[VertexAttribute::TextureCoords] != p.attributes.end()) {
        Accessor &a =
            model.accessors[vPrims[VertexAttribute::TextureCoords]->second];
        iterateAcessor<Vector2>(a, model,
                                [&](uint32_t index, const Vector2 &uv) {
                                  vertices[firstVertex + index].u = uv.x;
                                  vertices[firstVertex + index].v = uv.y;
                                });
      }
      if (vPrims[VertexAttribute::Normals] != p.attributes.end()) {
        Accessor &a = model.accessors[vPrims[VertexAttribute::Normals]->second];
        iterateAcessor<Vector3>(a, model,
                                [&](uint32_t index, const Vector3 &normal) {
                                  vertices[firstVertex + index].normal = normal;
                                });
      }
      if (vPrims[VertexAttribute::Tangents] != p.attributes.end()) {
        Accessor &a =
            model.accessors[vPrims[VertexAttribute::Tangents]->second];
        iterateAcessor<Vector4>(
            a, model, [&](uint32_t index, const Vector4 &tangent) {
              vertices[firstVertex + index].tangent = tangent;
            });
      }

      if (vPrims[VertexAttribute::JointWeights] != p.attributes.end()) {
        if (skinData.empty()) {
          skinData.resize(vertices.size());
        }
        Accessor &a =
            model.accessors[vPrims[VertexAttribute::JointWeights]->second];
        iterateAcessor<Vector4>(
            a, model, [&](uint32_t index, const Vector4 &weights) {
              skinData[firstVertex + index].skinWeight = weights;
            });
      }
      if (vPrims[VertexAttribute::JointIndices] != p.attributes.end()) {
        if (skinData.empty()) {
          skinData.resize(vertices.size());
        }
        Accessor &a =
            model.accessors[vPrims[VertexAttribute::JointIndices]->second];
        iterateAcessor<Vector4i>(
            a, model, [&](uint32_t index, const Vector4i &joints) {
              skinData[firstVertex + index].skinIndex = joints;
            });
      }

      if (p.indices >= 0) {
        Accessor &a = model.accessors[p.indices];

        size_t start = indices.size();
        indices.resize(start + a.count);

        CopyVectorData<unsigned int, unsigned int>(indices, start, a, model);
      }
    }

    if (subMeshes.empty()) {
      subMeshes.push_back(SubMesh{.start = 0, .count = (int)indices.size()});
    }

    mesh.SetVertices(vertices);
    mesh.SetSkinData(skinData);
    mesh.SetIndices(indices);
    mesh.SetSubMeshes(subMeshes);

    std::vector<MeshData::Bounds> subMeshBounds{};
    subMeshBounds.reserve(mesh.GetSubMeshes().size());
    for (const auto &subMesh : mesh.GetSubMeshes()) {
      MeshData::Bounds b{
          .min = Vector3{std::numeric_limits<float>::max(),
                         std::numeric_limits<float>::max(),
                         std::numeric_limits<float>::max()},
          .max = Vector3{std::numeric_limits<float>::lowest(),
                         std::numeric_limits<float>::lowest(),
                         std::numeric_limits<float>::lowest()},
      };
      for (int i = subMesh.start; i < subMesh.start + subMesh.count; ++i) {
        auto index = mesh.GetIndexData()[i];
        const MeshData::Vertex &v = vertices[index];
        if (v.position.x < b.min.x) {
          b.min.x = v.position.x;
        } else if (v.position.x > b.max.x) {
          b.max.x = v.position.x;
        }
        if (v.position.y < b.min.y) {
          b.min.y = v.position.y;
        } else if (v.position.y > b.max.y) {
          b.max.y = v.position.y;
        }
        if (v.position.z < b.min.z) {
          b.min.z = v.position.z;
        } else if (v.position.z > b.max.z) {
          b.max.z = v.position.z;
        }
      }
      subMeshBounds.emplace_back(b);
    }

    mesh.SetSubMeshBounds(subMeshBounds);

    scene.meshes.push_back(std::move(mesh));
    scene.materials.push_back(std::move(material));
  }
}

void GLTFLoader::AssignNodeMeshes(tinygltf::Model &model, GLTFScene &scene,
                                  BaseState state) {
  for (int i = 0; i < model.nodes.size(); ++i) {
    auto &sceneNode = scene.sceneNodes[state.firstNode + i];
    auto &fileNode = model.nodes[i];

    if (fileNode.mesh >= 0) {
      sceneNode->mesh = state.firstMesh + fileNode.mesh;
    }

    if (fileNode.skin >= 0) {
      auto &skin = model.skins[fileNode.skin];

      LoadSkinningData(model, scene, i, fileNode.skin, state);
    }
  }
}

namespace {
struct ParentedNode {
  std::shared_ptr<GLTFNode> node;
  uint32_t parentIndex = ~0u;
  std::vector<uint32_t> children;
};

void processNode(ParentedNode node, std::vector<ParentedNode> &nodes) {
  for (auto child : node.children) {
    auto &cNode = nodes[child];
    cNode.node->worldMatrix = node.node->worldMatrix * cNode.node->localMatrix;
    processNode(cNode, nodes);
  }

  if (node.parentIndex != ~0u) {
    nodes[node.parentIndex].node->children.push_back(node.node);
  }
}
} // namespace

void GLTFLoader::LoadSceneNodeData(tinygltf::Model &m, GLTFScene &scene,
                                   BaseState state) {

  std::vector<ParentedNode> nodes{m.nodes.size()};

  for (int i = 0; i < m.nodes.size(); ++i) {
    auto &pNode = nodes[i];
    pNode.node = std::make_shared<GLTFNode>();
    auto &sceneNode = *pNode.node;
    auto &fileNode = m.nodes[i];

    sceneNode.name = fileNode.name;
    sceneNode.nodeID = state.firstNode + i;
    sceneNode.mesh = fileNode.mesh;

    Matrix4 mat;
    if (!fileNode.matrix.empty()) { // node can be defined with a matrix - never
                                    // targeted by animations!
      float *data = (float *)(&(mat.array));
      for (int j = 0; j < fileNode.matrix.size(); ++j) {
        *data = (float)fileNode.matrix[j];
        ++data;
      }
    } else {
      Matrix4 rotation;
      Matrix4 translation;
      Matrix4 scale;

      if (!fileNode.scale.empty()) {
        Vector3 s = {(float)fileNode.scale[0], (float)fileNode.scale[1],
                     (float)fileNode.scale[2]};
        scale = Matrix::Scale(s);
      }
      if (!fileNode.translation.empty()) {
        Vector3 t = {(float)fileNode.translation[0],
                     (float)fileNode.translation[1],
                     (float)fileNode.translation[2]};
        translation = Matrix::Translation(t);
      }
      if (!fileNode.rotation.empty()) {
        Quaternion q(fileNode.rotation[0], fileNode.rotation[1],
                     fileNode.rotation[2], fileNode.rotation[3]);
        q.Normalise();
        rotation = Quaternion::RotationMatrix<Matrix4>(q);
      }
      mat = translation * rotation * scale;
    }
    sceneNode.localMatrix = mat;
    sceneNode.worldMatrix = mat; // will be sorted out later!

    sceneNode.children.reserve(fileNode.children.size());

    for (int &child : fileNode.children) {
      auto &n = nodes[child];
      n.parentIndex = i;

      pNode.children.push_back(child);
    }
  }

  for (auto &node : nodes) {
    scene.sceneNodes.push_back(node.node);
    if (node.parentIndex != ~0u) {
      processNode(node, nodes);
      scene.rootNodes.push_back(node.node);
    }
  }
}

void GLTFLoader::LoadSkinningData(tinygltf::Model &model, GLTFScene &scene,
                                  int32_t meshNode, int32_t skinID,
                                  BaseState state) {
  auto &skin = model.skins[skinID];
  auto &sceneNode = *scene.sceneNodes[state.firstNode + meshNode];

  GLTF_ASSERT(sceneNode.mesh != ~0u, "Scene node {} has skin {}, but no mesh!",
              sceneNode.name, skinID);

  MeshData &mesh = scene.meshes[sceneNode.mesh];

  // for (auto& skin : model.skins) {
  GLTFSkin skinData;

  // assert(state.firstNode + skin.skeleton < scene.sceneNodes.size());
  // GLTFNode* rootNode = &scene.sceneNodes[state.firstNode + skin.skeleton];

  // assert(rootNode->mesh);

  skinData.globalTransformInverse = Matrix::Inverse(sceneNode.worldMatrix);

  skinData.worldInverseBindPose.resize(skin.joints.size());

  int index = skin.inverseBindMatrices;
  if (index >= 0) {
    Accessor &a = model.accessors[index];

    const auto &inBufferView = model.bufferViews[a.bufferView];
    const auto &inBuffer = model.buffers[inBufferView.buffer];

    const unsigned char *inData =
        inBuffer.data.data() + inBufferView.byteOffset + a.byteOffset;
    Matrix4 *matData = (Matrix4 *)inData;

    size_t count = inBufferView.byteLength / sizeof(Matrix4);

    for (int i = 0; i < count; ++i) {
      skinData.worldInverseBindPose[i] = *matData;
      matData++;
    }
  } else {
    //???
  }

  // Build the correct list for the parent lookup later
  for (int i = 0; i < skin.joints.size(); ++i) {
    auto &node = model.nodes[skin.joints[i]];
    skinData.localJointNames.push_back(node.name);
    skinData.sceneToLocalLookup.insert({skin.joints[i], i});
    skinData.localToSceneLookup.insert({i, skin.joints[i]});
    skinData.worldBindPose.push_back(
        scene.sceneNodes[state.firstNode + skin.joints[i]]->worldMatrix);
  }

  std::vector<int> localParentList;

  for (int i = 0; i < skin.joints.size(); ++i) {
    GLTFNode &node = *scene.sceneNodes[state.firstNode + skin.joints[i]];

    if (node.parent == -1) {
      localParentList.push_back(-1);
    } else {
      auto result = skinData.sceneToLocalLookup.find(node.parent);
      if (result == skinData.sceneToLocalLookup.end()) {
        localParentList.push_back(-1);
      } else {
        localParentList.push_back(result->second);
      }
    }
  }
  mesh.SetJointNames(skinData.localJointNames);
  mesh.SetJointParents(localParentList);
  mesh.SetBindPose(skinData.worldBindPose);
  mesh.SetInverseBindPose(skinData.worldInverseBindPose);
  LoadAnimationData(model, scene, state, mesh, skinData);
  //}
}

void GLTFLoader::LoadAnimationData(tinygltf::Model &model, GLTFScene &scene,
                                   BaseState state, MeshData &mesh,
                                   GLTFSkin &skinData) {
  size_t jointCount = mesh.GetBindPose().size();
  std::vector<int> jointParents = mesh.GetJointParents();

  for (const auto &anim : model.animations) {
    float animLength = 0.0f;
    for (int i = 0; i < anim.samplers.size(); ++i) {
      int timeSrc = anim.samplers[i].input;
      animLength =
          std::max(animLength, (float)(model.accessors[timeSrc].maxValues[0]));
    }
    float time = 0.0f;
    float frameRate = 30.0f;
    float frameTime = 1.0f / frameRate;
    unsigned int frameCount = 0;

    std::vector<Matrix4> localMatrices;
    localMatrices.reserve(jointCount * (animLength * frameRate));

    std::vector<Matrix4> worldMatrices;
    worldMatrices.reserve(jointCount * (animLength * frameRate));

    std::vector<int> inAnim(jointCount,
                            0); // TODO: reduce to only nodes that matter

    static int TRANSLATION_BIT = 1;
    static int ROTATION_BIT = 2;
    static int SCALE_BIT = 4;

    while (time <= animLength) {
      localMatrices.reserve((frameCount + 1) * jointCount);
      worldMatrices.reserve((frameCount + 1) * jointCount);

      std::map<int, Vector3> frameJointTranslations;
      std::map<int, Vector3> frameJointScales;
      std::map<int, Quaternion> frameJointRotations;

      for (auto &anim : inAnim) {
        anim = 0;
      }

      for (const auto &channel : anim.channels) {
        const auto &sampler = anim.samplers[channel.sampler];
        const auto &input = model.accessors[sampler.input];
        const auto &output = model.accessors[sampler.output];

        int indexA = 0;
        int indexB = 0;
        float t = 0.0f;
        GetInterpolationData(time, indexA, indexB, t, input, model);

        int localNodeID = skinData.sceneToLocalLookup[channel.target_node];

        if (channel.target_path == "translation") {
          frameJointTranslations.insert(
              {localNodeID, GetInterpolatedVector<Vector3>(t, indexA, indexB,
                                                           output, model)});
          inAnim[localNodeID] |= TRANSLATION_BIT;
        } else if (channel.target_path == "rotation") {
          Quaternion q = GetSlerpQuaterion(t, indexA, indexB, output, model);
          frameJointRotations.insert({localNodeID, q});
          inAnim[localNodeID] |= ROTATION_BIT;
        } else if (channel.target_path == "scale") {
          frameJointScales.insert(
              {localNodeID, GetInterpolatedVector<Vector3>(t, indexA, indexB,
                                                           output, model)});
          inAnim[localNodeID] |= SCALE_BIT;
        }
      }

      int startMatrix = localMatrices.size();

      // We'll assume that nodes aren't animated by default
      for (int i = 0; i < mesh.GetJointCount(); ++i) {
        int localNodeID = i;
        int sceneNodeID = skinData.localToSceneLookup[localNodeID];
        GLTFNode &node = *scene.sceneNodes[state.firstNode + sceneNodeID];
        localMatrices.push_back(node.worldMatrix);
        worldMatrices.push_back(node.worldMatrix);
      }

      for (int i = 0; i < mesh.GetJointCount(); ++i) {
        int localNodeID = i;
        int in = inAnim[localNodeID];

        if (in > 0) { // This node has a modifier of some sort
          int sceneNodeID = skinData.localToSceneLookup[localNodeID];

          GLTFNode &node = *scene.sceneNodes[state.firstNode + sceneNodeID];

          Vector3 translation;
          Vector3 scale(1, 1, 1);
          Quaternion rotation;

          if (in & TRANSLATION_BIT) {
            translation = frameJointTranslations[localNodeID];
          }
          if (in & ROTATION_BIT) {
            rotation = frameJointRotations[localNodeID];
          }
          if (in & SCALE_BIT) {
            scale = frameJointScales[localNodeID];
          }
          Matrix4 transform = Matrix::Translation(translation) *
                              Quaternion::RotationMatrix<Matrix4>(rotation) *
                              Matrix::Scale(scale);

          localMatrices[startMatrix + i] = transform;

          if (node.parent != ~0u) { // It's a local transform!
            // We need to work out this frame's matrix for the parent node - may
            // have been animated
            GLTFNode *parent = scene.sceneNodes[node.parent].get();
            int localParentID = skinData.sceneToLocalLookup[parent->nodeID];
            transform = worldMatrices[startMatrix + localParentID] * transform;
          }

          worldMatrices[startMatrix + i] = transform;
        }
      }
      time += frameTime;
      frameCount++;
    }

    for (int i = 0; i < worldMatrices.size(); ++i) {
      worldMatrices[i] = skinData.globalTransformInverse * worldMatrices[i];
    }

    scene.animations.push_back(std::make_unique<MeshAnimation>(
        (unsigned int)jointCount, frameCount, frameRate, worldMatrices));
  }
}
