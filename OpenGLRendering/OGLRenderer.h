/******************************************************************************
This file is part of the Newcastle OpenGL Tutorial Series

Author:Rich Davison
Contact:richgdavison@gmail.com
License: MIT (see LICENSE file at the top of the source tree)
*/////////////////////////////////////////////////////////////////////////////
#pragma once
#include "GLTFLoader.h"
#include "GameTechRendererInterface.h"
#include "OGLTexture.h"
#include "RendererBase.h"
#include "gl/vao.hpp"

#ifdef _DEBUG
#define OPENGL_DEBUGGING
#endif

#include <Window.h>
#include <gl/buffer.hpp>
#include <string>

#ifdef _WIN32
// Include last as it defines some macros which can cause issues with other
// includes (e.g. min/max)
#include "windows.h"
#endif

namespace NCL::Rendering {
  class MeshData;
  class Shader;
  class Texture;

  class OGLMesh;
  class OGLShader;
  class OGLTexture;
  class OGLBuffer;

  class SimpleFont;

  struct OGLDebugScope {
    OGLDebugScope(const std::string& scope);
    ~OGLDebugScope();
  };

  class Renderer final : public RendererBase,
                         public CSC8503::GameTechRendererInterface {
  public:
    Renderer(Window& w, NCL::Scene& scene, const RendererResourceInfo& info);
    ~Renderer() final;

    void OnWindowResize(int w, int h) final;
    [[nodiscard]] bool HasInitialised() const final { return initState; }

    bool SetVerticalSync(VerticalSyncState s) final;

    void BeginFrame() final;
    void Render() final;
    void RenderImGui();

    std::vector<Rendering::Mesh>
    LoadMeshes(const std::vector<std::string>& names) final;

    std::vector<Rendering::Mesh>
    LoadMeshes(const std::vector<Rendering::MeshData>& data);

    LoadedGLTFScene LoadGltf(const std::string& name) final;

    std::vector<uint32_t>
    LoadMaterialLayers(const std::vector<GLTFMaterialLayer>& names);

    SharedTexture LoadTexture(const std::string& name) final {
      return OGLTexture::TextureFromFile(name);
    }
    Rendering::SharedShader LoadShader(const std::string& vertex,
                                       const std::string& fragment) final;

  protected:
#ifdef _WIN32
    void InitWithWin32(Window& w);
    void DestroyWithWin32();
    HDC deviceContext;   //...Device context?
    HGLRC renderContext; // Permanent Rendering Context
#endif

    struct MaterialData {
      uint32_t albedo;
      uint32_t bump;
      uint32_t occlusion;
      uint32_t emission;
      uint32_t metallic;

      Vector4 albedoColour = Vector4(1, 1, 1, 1);
      Vector3 emissionColour = Vector3(0, 0, 0);
      float metallicFactor = 0.0f;
      float roughnessFactor = 1.0f;
      float alphaCutoff = 0.5f;
    };

    struct Buffers {
      gl::Buffer vertices = gl::Buffer::uninitialized();
      gl::Buffer indices = gl::Buffer::uninitialized();
      gl::Buffer textures = gl::Buffer::uninitialized();
      gl::Buffer materials = gl::Buffer::uninitialized();
      GLuint vertexEnd = 0;
      GLuint indexEnd = 0;
      GLuint textureEnd = 0;
      GLuint materialEnd = 0;
    };

    Buffers buffers{};

    std::vector<std::shared_ptr<OGLTexture>> loadedTextures;

    gl::Vao vao = gl::Vao::uninitialized();

    std::shared_ptr<OGLShader> defaultShader;

    // Skybox
    UniqueOGLTexture skyboxCubemap = nullptr;
    std::shared_ptr<OGLShader> skyboxShader = nullptr;
    GLuint skyboxVAO = 0;
    GLuint skyboxVBO = 0;

  private:
    bool initState;
  };
} // namespace NCL::Rendering
