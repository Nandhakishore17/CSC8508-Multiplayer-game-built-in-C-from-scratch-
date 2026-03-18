/*
Part of Newcastle University's Game Engineering source code.

Use as you see fit!

Comments and queries to: richard-gordon.davison AT ncl.ac.uk
https://research.ncl.ac.uk/game/
*/
#pragma once
#include "Matrix.h"
#include "Vector.h"
#include <cstdint>
#include <string>
#include <vector>

namespace NCL {
namespace Rendering {
class RendererBase;

using namespace NCL::Maths;

namespace GeometryPrimitive {
enum Type : uint32_t {
  Points,
  Lines,
  Triangles,
  TriangleFan,
  TriangleStrip,
  Patches,
  MAX_PRIM
};
};

namespace VertexAttribute {
enum Type : uint32_t {
  Positions,
  Colours,
  TextureCoords,
  Normals,
  Tangents,
  JointWeights,
  JointIndices,
  MAX_ATTRIBUTES
};

const std::string Names[VertexAttribute::MAX_ATTRIBUTES] = {
    std::string("Positions"),    std::string("Colours"),
    std::string("Tex Coords"),   std::string("Normals"),
    std::string("Tangents"),     std::string("Joint Weights"),
    std::string("Joint Indices")};
}; // namespace VertexAttribute

struct SubMesh {
  Vector3 minBounds = {std::numeric_limits<float>::max(),
                       std::numeric_limits<float>::max(),
                       std::numeric_limits<float>::max()};
  int start;
  Vector3 maxBounds = {std::numeric_limits<float>::lowest(),
                       std::numeric_limits<float>::lowest(),
                       std::numeric_limits<float>::lowest()};
  int count;
  int index = ~0;
};

class MeshData {
public:
  struct SkinnedVertex {
    Vector3 position;
    float u;
    Vector4 colour = {1.f, 1.f, 1.f, 1.f};
    Vector3 normal = {0.f, 0.f, 1.f};
    float v;
    Vector4 tangent;
    Vector4 skinWeight;
    Vector4i skinIndex;
  };

  struct Vertex {
    Vector3 position;
    float u;
    Vector4 colour = {1.f, 1.f, 1.f, 1.f};
    Vector3 normal = {0.f, 0.f, 1.f};
    float v;
    Vector4 tangent;
  };

  struct Skin {
    Vector4 skinWeight;
    Vector4i skinIndex;
  };

  GeometryPrimitive::Type GetPrimitiveType() const { return primType; }

  void SetPrimitiveType(GeometryPrimitive::Type type) { primType = type; }

  size_t GetPrimitiveCount(size_t subMesh) const {
    if (subMesh >= subMeshes.size()) {
      return 0;
    }

    size_t entryCount = subMeshes[subMesh].count;

    switch (GetPrimitiveType()) {
    case GeometryPrimitive::Points:
      return entryCount;
    case GeometryPrimitive::Lines:
      return entryCount / 2;
    case GeometryPrimitive::Triangles:
      return entryCount / 3;
    case GeometryPrimitive::TriangleFan:
      return 0;
    case GeometryPrimitive::TriangleStrip:
      return 0;
    case GeometryPrimitive::Patches:
      return 0;
    default:
      return 0;
    }
    return 0;
  }

  size_t GetPrimitiveCount() const {
    size_t vertCount = GetVertexCount();
    size_t indexCount = GetIndexCount();

    size_t entryCount = indexCount ? indexCount : vertCount;

    switch (GetPrimitiveType()) {
    case GeometryPrimitive::Points:
      return entryCount;
    case GeometryPrimitive::Lines:
      return entryCount / 2;
    case GeometryPrimitive::Triangles:
      return entryCount / 3;
    case GeometryPrimitive::TriangleFan:
      return 0;
    case GeometryPrimitive::TriangleStrip:
      return 0;
    case GeometryPrimitive::Patches:
      return 0;
    default:
      return 0;
    }
    return 0;
  }

  size_t GetVertexCount() const { return vertices.size(); }

  size_t GetIndexCount() const { return indices.size(); }

  size_t GetJointCount() const { return jointNames.size(); }

  size_t GetSubMeshCount() const { return subMeshes.size(); }

  const SubMesh *GetSubMesh(unsigned int i) const {
    if (i > subMeshes.size()) {
      return nullptr;
    }
    return &subMeshes[i];
  }

  void AddSubMesh(int startIndex, int indexCount, int baseVertex,
                  const std::string &newName = "") {
    SubMesh m;
    m.count = indexCount;
    m.start = startIndex;

    subMeshes.push_back(m);
    subMeshNames.push_back(newName);
  }

  int GetIndexForJoint(const std::string &name) const;

  const std::vector<Matrix4> &GetBindPose() const { return bindPose; }
  const std::vector<Matrix4> &GetInverseBindPose() const {
    return inverseBindPose;
  }

  void SetVertices(const std::vector<Vertex> &verts) { vertices = verts; }
  void SetSkinData(const std::vector<Skin> &skin) { vertexSkinData = skin; }
  void SetIndices(const std::vector<uint32_t> &ind) { indices = ind; }
  void SetVertices(std::vector<Vertex> &&verts) { vertices = std::move(verts); }

  void SetSkinData(std::vector<Skin> &&skin) {
    vertexSkinData = std::move(skin);
  }

  void SetIndices(std::vector<uint32_t> &&ind) { indices = std::move(ind); }

  void SetSubMeshes(const std::vector<SubMesh> &meshes);
  void SetSubMeshes(std::vector<SubMesh> &&meshes) {
    subMeshes = std::move(meshes);
  }
  void SetSubMeshNames(const std::vector<std::string> &newnames);

  void SetJointNames(const std::vector<std::string> &newnames);
  void SetJointParents(const std::vector<int> &newParents);
  void SetBindPose(const std::vector<Matrix4> &newMats);
  void SetInverseBindPose(const std::vector<Matrix4> &newMats);
  void CalculateInverseBindPose();

  bool GetVertexIndicesForTri(unsigned int i, unsigned int &a, unsigned int &b,
                              unsigned int &c) const;
  bool GetTriangle(unsigned int i, Vector3 &a, Vector3 &b, Vector3 &c) const;
  bool GetNormalForTri(unsigned int i, Vector3 &n) const;
  bool HasTriangle(unsigned int i) const;

  const std::vector<int> &GetJointParents() const { return jointParents; }

  const std::vector<std::string> &GetJointNames() const { return jointNames; }

  const std::vector<std::string> &GetSubMeshNames() const {
    return subMeshNames;
  }

  const std::vector<SubMesh> &GetSubMeshes() const { return subMeshes; }
  std::vector<SubMesh> &GetSubMeshes() { return subMeshes; }

  const std::vector<MeshData::Vertex> &GetVertexData() const {
    return vertices;
  }
  const std::vector<MeshData::Skin> &GetSkinData() const {
    return vertexSkinData;
  }
  const std::vector<unsigned int> &GetIndexData() const { return indices; }

  void SetDebugName(const std::string &debugName);

  uint32_t GetAssetID() const { return assetID; }

  void SetAssetID(uint32_t newID) { assetID = newID; }

  explicit MeshData();

protected:
  GeometryPrimitive::Type primType;
  std::string debugName;
  uint32_t assetID;

  std::vector<Vertex> vertices;
  std::vector<Skin> vertexSkinData;
  std::vector<unsigned int> indices;
  std::vector<SubMesh> subMeshes;
  std::vector<std::string> subMeshNames;

  std::vector<std::string> jointNames;
  std::vector<int> jointParents;
  std::vector<Matrix4> bindPose;
  std::vector<Matrix4> inverseBindPose;
};

struct Mesh {
  uint32_t firstVertex;
  uint32_t firstIndex;
  uint32_t vertexCount;
  uint32_t skinOffset;

  std::vector<SubMesh> subMeshes{};
};

}; // namespace Rendering
} // namespace NCL
