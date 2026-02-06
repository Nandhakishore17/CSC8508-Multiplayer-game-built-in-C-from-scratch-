#include "Mesh.h"
#include "Assets.h"
#include "Matrix.h"
#include "Vector.h"

#include "Maths.h"

using namespace NCL;
using namespace Rendering;
using namespace Maths;

MeshData::MeshData() {
  primType = GeometryPrimitive::Triangles;
  assetID = 0;
}

bool MeshData::HasTriangle(unsigned int i) const {
  int triCount = 0;
  if (GetIndexCount() > 0) {
    triCount = GetIndexCount() / 3;
  } else {
    triCount = GetVertexCount() / 3;
  }
  return i < (unsigned int)triCount;
}

bool MeshData::GetVertexIndicesForTri(unsigned int i, unsigned int& a,
                                      unsigned int& b, unsigned int& c) const {
  if (!HasTriangle(i)) {
    return false;
  }
  if (GetIndexCount() > 0) {
    a = indices[(i * 3)];
    b = indices[(i * 3) + 1];
    c = indices[(i * 3) + 2];
  } else {
    a = (i * 3);
    b = (i * 3) + 1;
    c = (i * 3) + 2;
  }
  return true;
}

bool MeshData::GetTriangle(unsigned int i, Vector3& va, Vector3& vb,
                           Vector3& vc) const {
  bool hasTri = false;
  unsigned int a, b, c;
  hasTri = GetVertexIndicesForTri(i, a, b, c);
  if (!hasTri) {
    return false;
  }

  va = vertices[a].position;
  vb = vertices[b].position;
  vc = vertices[c].position;

  return true;
}

bool MeshData::GetNormalForTri(unsigned int i, Vector3& n) const {
  Vector3 a, b, c;

  bool hasTri = GetTriangle(i, a, b, c);
  if (!hasTri) {
    return false;
  }

  Vector3 ba = b - a;
  Vector3 ca = c - a;
  n = Vector::Cross(ba, ca);
  n = Vector::Normalise(n);
  return true;
}

int MeshData::GetIndexForJoint(const std::string& name) const {
  for (int i = 0; i < jointNames.size(); ++i) {
    if (jointNames[i] == name) {
      return i;
    }
  }
  return -1;
}

void MeshData::SetDebugName(const std::string& newName) { debugName = newName; }

void MeshData::SetJointNames(const std::vector<std::string>& newNames) {
  jointNames = newNames;
}

void MeshData::SetJointParents(const std::vector<int>& newParents) {
  jointParents = newParents;
}

void MeshData::SetBindPose(const std::vector<Matrix4>& newMats) {
  bindPose = newMats;
}

void MeshData::SetInverseBindPose(const std::vector<Matrix4>& newMats) {
  inverseBindPose = newMats;
}

void MeshData::SetSubMeshes(const std::vector<SubMesh>& meshes) {
  subMeshes = meshes;
}

void MeshData::SetSubMeshNames(const std::vector<std::string>& newNames) {
  subMeshNames = newNames;
}

void MeshData::CalculateInverseBindPose() {
  inverseBindPose.resize(bindPose.size());

  for (int i = 0; i < bindPose.size(); ++i) {
    inverseBindPose[i] = Matrix::Inverse(bindPose[i]);
  }
}
