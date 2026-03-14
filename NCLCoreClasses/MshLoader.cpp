#include "MshLoader.h"
#include "Assets.h"

#include "Matrix.h"
#include "Vector.h"

#include "Maths.h"

#include "Mesh.h"
#include "ncl-logger.hpp"

using namespace NCL;
using namespace Rendering;
using namespace Maths;

bool MshLoader::LoadMesh(const std::string &filename,
                         MeshData &destinationMesh) {
  std::filesystem::path path = Assets::MESHDIR + filename;

  if (!std::filesystem::exists(path)) {
    NCL_ERROR("Mesh file {} does not exist!", path.string());
    return false;
  }

  std::ifstream file(path);

  if (!file.is_open()) {
    NCL_ERROR("Failed to open mesh file {}", path.string());
    return false;
  }

  std::string filetype;
  int fileVersion;

  file >> filetype;

  if (filetype != "MeshGeometry") {
    NCL_ERROR("File {} is not a valid mesh file! Expected \"MeshGeometry\" got "
              "\"{}\"",
              filename, filetype);
    return false;
  }

  file >> fileVersion;

  if (fileVersion != 1) {
    NCL_ERROR("File {} is an unsupported mesh version! Expected version '1', "
              "got '{}'",
              filename, fileVersion);
    return false;
  }

  int numMeshes = 0;   // read
  int numVertices = 0; // read
  int numIndices = 0;  // read
  int numChunks = 0;   // read

  file >> numMeshes;
  file >> numVertices;
  file >> numIndices;
  file >> numChunks;

  vector<Vector3> positions;
  vector<Vector4> colours;
  vector<Vector3> normals;
  vector<Vector4> tangents;
  vector<Vector2> texCoords;
  vector<Vector4> skinWeights;
  vector<Vector4i> skinIndices;

  for (int i = 0; i < numChunks; ++i) {
    int chunkType = (int)GeometryChunkTypes::VPositions;

    file >> chunkType;

    switch ((GeometryChunkTypes)chunkType) {
    case GeometryChunkTypes::VPositions: {
      ReadTextFloats(file, positions, numVertices);
    } break;
    case GeometryChunkTypes::VColors: {
      ReadTextFloats(file, colours, numVertices);
    } break;
    case GeometryChunkTypes::VNormals: {
      ReadTextFloats(file, normals, numVertices);
    } break;
    case GeometryChunkTypes::VTangents: {
      ReadTextFloats(file, tangents, numVertices);

    } break;
    case GeometryChunkTypes::VTex0: {
      ReadTextFloats(file, texCoords, numVertices);

    } break;
    case GeometryChunkTypes::Indices: {
      vector<unsigned int> indices;
      ReadIntegers(file, indices, numIndices);
      destinationMesh.SetIndices(std::move(indices));
    } break;

    case GeometryChunkTypes::VWeightValues: {
      ReadTextFloats(file, skinWeights, numVertices);
    } break;
    case GeometryChunkTypes::VWeightIndices: {
      ReadTextInts(file, skinIndices, numVertices);
    } break;
    case GeometryChunkTypes::JointNames: {
      std::vector<std::string> jointNames;
      ReadJointNames(file, jointNames);
      destinationMesh.SetJointNames(jointNames);
    } break;
    case GeometryChunkTypes::JointParents: {
      vector<int> parents;
      ReadJointParents(file, parents);
      destinationMesh.SetJointParents(parents);
    } break;
    case GeometryChunkTypes::BindPose: {
      vector<Matrix4> bindPose;
      ReadRigPose(file, bindPose);
      destinationMesh.SetBindPose(bindPose);
    } break;
    case GeometryChunkTypes::BindPoseInv: {
      vector<Matrix4> inverseBindPose;
      ReadRigPose(file, inverseBindPose);
      destinationMesh.SetInverseBindPose(inverseBindPose);
    } break;
    case GeometryChunkTypes::SubMeshes: {
      vector<SubMesh> subMeshes;
      ReadSubMeshes(file, numMeshes, subMeshes);

      destinationMesh.SetSubMeshes(std::move(subMeshes));
    } break;
    case GeometryChunkTypes::SubMeshNames: {
      std::vector<std::string> subMeshNames;
      ReadSubMeshNames(file, numMeshes, subMeshNames);
      destinationMesh.SetSubMeshNames(subMeshNames);
    } break;
    }
  }

  NCL_ASSERT(positions.size() != 0, "Mesh has no positions.");
  NCL_ASSERT(colours.empty() || colours.size() == positions.size(),
             "Mesh has colours but does not match position count.")
  NCL_ASSERT(normals.empty() || normals.size() == positions.size(),
             "Mesh has normals but does not match position count.")
  NCL_ASSERT(tangents.empty() || tangents.size() == positions.size(),
             "Mesh has tangents but does not match position count.")
  NCL_ASSERT(texCoords.empty() || texCoords.size() == positions.size(),
             "Mesh has tex coords but does not match position count.")
  NCL_ASSERT(skinWeights.empty() || skinWeights.size() == positions.size(),
             "Mesh has skin weights but does not match position count.")
  NCL_ASSERT(skinIndices.empty() || skinIndices.size() == positions.size(),
             "Mesh has skin indices but does not match position count.")

  std::vector<MeshData::Vertex> vertices{};
  std::vector<MeshData::Skin> skinData{};
  vertices.resize(positions.size());

  for (size_t i = 0; i < positions.size(); ++i) {
    MeshData::Vertex &v = vertices[i];

    v.position = positions[i];
    v.colour = colours.empty() ? Vector4{1.f, 1.f, 1.f, 1.f} : colours[i];
    v.normal = normals.empty() ? Vector3{0.f, 0.f, 1.f} : normals[i];
    v.tangent = tangents.empty() ? Vector4{1.f, 0.f, 0.f, 1.f} : tangents[i];
    if (texCoords.empty()) {
      v.u = 0.f;
      v.v = 0.f;
    } else {
      v.u = texCoords[i].x;
      v.v = texCoords[i].y;
    }
  }
  if (!skinWeights.empty()) {
    skinData.resize(positions.size());
    for (size_t i = 0; i < positions.size(); ++i) {
      MeshData::Skin &s = skinData[i];
      s.skinWeight = skinWeights[i];
      s.skinIndex = skinIndices[i];
    }
  }

  std::vector<MeshData::Bounds> subMeshBounds{};
  subMeshBounds.reserve(destinationMesh.GetSubMeshes().size());
  for (const auto &subMesh : destinationMesh.GetSubMeshes()) {
    MeshData::Bounds b{
        .min = Vector3{std::numeric_limits<float>::max(),
                       std::numeric_limits<float>::max(),
                       std::numeric_limits<float>::max()},
        .max = Vector3{std::numeric_limits<float>::lowest(),
                       std::numeric_limits<float>::lowest(),
                       std::numeric_limits<float>::lowest()},
    };
    for (int i = subMesh.start; i < subMesh.start + subMesh.count; ++i) {
      auto index = destinationMesh.GetIndexData()[i];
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

  destinationMesh.SetVertices(std::move(vertices));
  destinationMesh.SetSkinData(std::move(skinData));

  destinationMesh.SetSubMeshBounds(subMeshBounds);

  if (!destinationMesh.GetBindPose().empty() &&
      destinationMesh.GetInverseBindPose().empty()) {
    destinationMesh.CalculateInverseBindPose();
  }

  destinationMesh.SetPrimitiveType(GeometryPrimitive::Triangles);

  return true;
}

void MshLoader::ReadRigPose(std::ifstream &file, vector<Matrix4> &into) {
  int matCount = 0;
  file >> matCount;

  for (int m = 0; m < matCount; ++m) {
    Matrix4 mat;

    for (int i = 0; i < 4; ++i) {
      for (int j = 0; j < 4; ++j) {
        file >> mat.array[i][j];
      }
    }

    into.emplace_back(mat);
  }
}

void MshLoader::ReadJointParents(std::ifstream &file,
                                 std::vector<int> &parentIDs) {
  int jointCount = 0;
  file >> jointCount;

  for (int i = 0; i < jointCount; ++i) {
    int id = -1;
    file >> id;
    parentIDs.emplace_back(id);
  }
}

void MshLoader::ReadJointNames(std::ifstream &file,
                               std::vector<std::string> &jointNames) {
  int jointCount = 0;
  file >> jointCount;
  std::string jointName;
  std::getline(file, jointName);

  for (int i = 0; i < jointCount; ++i) {
    std::string jointName;
    std::getline(file, jointName);
    jointNames.emplace_back(jointName);
  }
}

void MshLoader::ReadSubMeshes(std::ifstream &file, int count,
                              std::vector<SubMesh> &subMeshes) {
  for (int i = 0; i < count; ++i) {
    SubMesh m;
    file >> m.start;
    file >> m.count;
    subMeshes.emplace_back(m);
  }
}

void MshLoader::ReadSubMeshNames(std::ifstream &file, int count,
                                 std::vector<std::string> &subMeshNames) {
  std::string scrap;
  std::getline(file, scrap);

  for (int i = 0; i < count; ++i) {
    std::string meshName;
    std::getline(file, meshName);
    subMeshNames.emplace_back(meshName);
  }
}

void *MshLoader::ReadVertexData(GeometryChunkData dataType,
                                GeometryChunkTypes chunkType, int numVertices) {
  int numElements = 3;

  if (chunkType == GeometryChunkTypes::VTex0 ||
      chunkType == GeometryChunkTypes::VTex1) {
    numElements = 2;
  } else if (chunkType == GeometryChunkTypes::VColors) {
    numElements = 4;
  }

  int bytesPerElement = 4;

  if (dataType == GeometryChunkData::dShort) {
    bytesPerElement = 2;
  } else if (dataType == GeometryChunkData::dByte) {
    bytesPerElement = 1;
  }

  char *data = new char[numElements * bytesPerElement];

  return data;
}

void MshLoader::ReadTextInts(std::ifstream &file, vector<Vector2i> &element,
                             int numVertices) {
  for (int i = 0; i < numVertices; ++i) {
    Vector2i temp;
    file >> temp[0];
    file >> temp[1];
    element.emplace_back(temp);
  }
}

void MshLoader::ReadTeReadTextIntsxtFloats(std::ifstream &file,
                                           vector<Vector3i> &element,
                                           int numVertices) {
  for (int i = 0; i < numVertices; ++i) {
    Vector3i temp;
    file >> temp[0];
    file >> temp[1];
    file >> temp[2];
    element.emplace_back(temp);
  }
}

void MshLoader::ReadTextInts(std::ifstream &file, vector<Vector4i> &element,
                             int numVertices) {
  for (int i = 0; i < numVertices; ++i) {
    Vector4i temp;
    file >> temp[0];
    file >> temp[1];
    file >> temp[2];
    file >> temp[3];
    element.emplace_back(temp);
  }
}

void MshLoader::ReadTextFloats(std::ifstream &file, vector<Vector2> &element,
                               int numVertices) {
  for (int i = 0; i < numVertices; ++i) {
    Vector2 temp;
    file >> temp.x;
    file >> temp.y;
    element.emplace_back(temp);
  }
}

void MshLoader::ReadTextFloats(std::ifstream &file, vector<Vector3> &element,
                               int numVertices) {
  for (int i = 0; i < numVertices; ++i) {
    Vector3 temp;
    file >> temp.x;
    file >> temp.y;
    file >> temp.z;
    element.emplace_back(temp);
  }
}

void MshLoader::ReadTextFloats(std::ifstream &file, vector<Vector4> &element,
                               int numVertices) {
  for (int i = 0; i < numVertices; ++i) {
    Vector4 temp;
    file >> temp.x;
    file >> temp.y;
    file >> temp.z;
    file >> temp.w;
    element.emplace_back(temp);
  }
}

void MshLoader::ReadIntegers(std::ifstream &file,
                             vector<unsigned int> &elements, int intCount) {
  for (int i = 0; i < intCount; ++i) {
    unsigned int temp;
    file >> temp;
    elements.emplace_back(temp);
  }
}

void MshLoader::WriteTextFloats(std::ofstream &file,
                                const vector<Maths::Vector2> &elements) {
  for (const auto &v : elements) {
    file << v.x << " " << v.y << "\n";
  }
}

void MshLoader::WriteTextFloats(std::ofstream &file,
                                const vector<Maths::Vector3> &elements) {
  for (const auto &v : elements) {
    file << v.x << " " << v.y << " " << v.z << "\n";
  }
}

void MshLoader::WriteTextFloats(std::ofstream &file,
                                const vector<Maths::Vector4> &elements) {
  for (const auto &v : elements) {
    file << v.x << " " << v.y << " " << v.z << " " << v.w << "\n";
  }
}

void MshLoader::WriteIntegers(std::ofstream &file,
                              const vector<unsigned int> &elements) {
  for (const auto &i : elements) {
    file << i << "\n";
  }
}

void MshLoader::WriteIntegers(std::ofstream &file,
                              const vector<Maths::Vector4i> &elements) {
  for (const auto &v : elements) {
    file << v.x << " " << v.y << " " << v.z << " " << v.w << "\n";
  }
}

void MshLoader::WriteMatrices(std::ofstream &file,
                              const vector<Matrix4> &elements) {
  for (const auto &m : elements) {
    for (int i = 0; i < 4; ++i) {
      for (int j = 0; j < 4; ++j) {
        file << m.array[i][j] << " ";
      }
    }
    file << "\n";
  }
}

void MshLoader::WriteSubMeshes(std::ofstream &file,
                               const vector<struct SubMesh> &elements) {
  for (const auto &m : elements) {
    file << m.start << " " << m.count << "\n";
  }
}
