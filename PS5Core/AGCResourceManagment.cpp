#include "AGCRenderer.h"

#include <vector>

namespace NCL {
  namespace PS5 {
    std::vector<Rendering::Mesh>
    AGCRenderer::LoadMeshes(const std::vector<std::string>& names) {}
    Rendering::LoadedGLTFScene AGCRenderer::LoadGltf(const std::string& name) {}
    Rendering::SharedTexture AGCRenderer::LoadTexture(const std::string& name) {
    }
    Rendering::SharedShader
    AGCRenderer::LoadShader(const std::string& vertex,
                            const std::string& fragment) {}

    Rendering::SharedTexture
    AGCRenderer::LoadCubemap(const std::string& right, const std::string& left,
                             const std::string& up, const std::string& down,
                             const std::string& front,
                             const std::string& back) {}

  } // namespace PS5
} // namespace NCL
