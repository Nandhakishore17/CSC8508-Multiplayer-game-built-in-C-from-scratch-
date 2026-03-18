/*
Part of Newcastle University's Game Engineering source code.

Use as you see fit!

Comments and queries to: richard-gordon.davison AT ncl.ac.uk
https://research.ncl.ac.uk/game/
*/
#pragma once

#include "Vector.h"

namespace NCL {
namespace Rendering {

struct MaterialData {
  std::string albedoTexture;
  std::string bumpTexture;
  std::string occlusionTexture;
  std::string emissionTexture;
  std::string metallicTexture;
  Maths::Vector4 albedoColour = Maths::Vector4(1, 1, 1, 1);
  Maths::Vector3 emissionColour = Maths::Vector3(0, 0, 0);
  float metallicFactor = 0.0f;
  float roughnessFactor = 1.0f;
  float alphaCutoff = 0.5f;
};

class MeshMaterial {
public:
  MeshMaterial(const std::string &filename);
  ~MeshMaterial() {}

  const std::vector<MaterialData> &getLayers() const { return layers; }

protected:
  std::vector<MaterialData> layers;
};
} // namespace Rendering
} // namespace NCL
