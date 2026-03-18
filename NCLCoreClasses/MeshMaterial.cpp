#include "MeshMaterial.h"
#include "Assets.h"
#include "TextureLoader.h"

using namespace NCL;
using namespace NCL::Rendering;
using std::ifstream;

MeshMaterial::MeshMaterial(const std::string &filename) {
  ifstream file(Assets::MESHDIR + filename);

  std::string dataType;
  file >> dataType;

  if (dataType != "MeshMat") {
    std::cout << __FUNCTION__ << " File " << filename
              << " is not a MeshMaterial!\n";
    return;
  }
  int version;
  file >> version;

  if (version != 2) {
    std::cout << __FUNCTION__ << " File " << filename
              << " has incompatible version " << version << "!\n";
    return;
  }

  int matCount;
  file >> matCount;

  layers.resize(matCount);

  auto readLayer = [&]() {
    MaterialData layer;
    file >> layer.albedoTexture >> layer.bumpTexture >>
        layer.occlusionTexture >> layer.emissionTexture >>
        layer.metallicTexture;

    if (layer.albedoTexture == "-") {
      layer.albedoTexture = "";
    }
    if (layer.bumpTexture == "-") {
      layer.bumpTexture = "";
    }
    if (layer.occlusionTexture == "-") {
      layer.occlusionTexture = "";
    }
    if (layer.emissionTexture == "-") {
      layer.emissionTexture = "";
    }
    if (layer.metallicTexture == "-") {
      layer.metallicTexture = "";
    }

    file >> layer.albedoColour.x >> layer.albedoColour.y >>
        layer.albedoColour.z >> layer.albedoColour.w;
    file >> layer.emissionColour.x >> layer.emissionColour.y >>
        layer.emissionColour.z;

    file >> layer.metallicFactor >> layer.roughnessFactor >> layer.alphaCutoff;

    return layer;
  };

  for (int i = 0; i < matCount; ++i) {
    layers[i] = readLayer();
  }
}
