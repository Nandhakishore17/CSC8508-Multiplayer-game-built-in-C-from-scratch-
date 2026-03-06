/******************************************************************************
This file is part of the Newcastle OpenGL Tutorial Series

Author:Rich Davison
Contact:richgdavison@gmail.com
License: MIT (see LICENSE file at the top of the source tree)
*/////////////////////////////////////////////////////////////////////////////
#pragma once
#include "GLTFLoader.h"
#include "GameTechRendererInterface.h"
#include "OGLShader.h"
#include "OGLTexture.h"
#include "RendererBase.h"
#include "components/lights.hpp"
#include "gl/framebuffer.hpp"
#include "gl/texture.hpp"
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
#include <ecs/entity.hpp>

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
  OGLDebugScope(const std::string &scope);
  ~OGLDebugScope();
};

constexpr uint32_t SHADOW_MAP_SIZE = 2048;
constexpr float SHADOW_MAP_SIZE_F = static_cast<float>(SHADOW_MAP_SIZE);

class Renderer final : public RendererBase,
                       public CSC8503::GameTechRendererInterface {
public:
  Renderer(Window &w, NCL::Scene &scene, const RendererResourceInfo &info);
  ~Renderer() final;

  void OnWindowResize(int w, int h) final;
  NCL::Maths::Vector2i GetWindowSize() const { return windowSize; }
  [[nodiscard]] bool HasInitialised() const final { return initState; }

  bool SetVerticalSync(VerticalSyncState s) final;

  void BeginFrame() final;
  void Render() final;
  void RenderImGui();

  std::vector<Rendering::Mesh>
  LoadMeshes(const std::vector<std::string> &names) final;

  std::vector<Rendering::Mesh>
  LoadMeshes(const std::vector<Rendering::MeshData> &data);

  LoadedGLTFScene LoadGltf(const std::string &name) final;

  std::vector<uint32_t>
  LoadMaterialLayers(const std::vector<GLTFMaterialLayer> &names);

  SharedTexture LoadTexture(const std::string &name) final;
  SharedTexture LoadCubemap(const std::string &right, const std::string &left,
                            const std::string &up, const std::string &down,
                            const std::string &front,
                            const std::string &back) final;
  Rendering::SharedShader LoadShader(const std::string &vertex,
                                     const std::string &fragment) final;

  struct GBuffer {
    gl::Texture albedo = gl::Texture::uninitialized();
    gl::Texture normal = gl::Texture::uninitialized();
    gl::Texture emissionAo = gl::Texture::uninitialized();
    gl::Texture metallicRoughness = gl::Texture::uninitialized();
    gl::Texture depth = gl::Texture::uninitialized();
    gl::Framebuffer fbo = gl::Framebuffer::uninitialized();
  };

  [[nodiscard]] const GBuffer &getGBuffer() const { return gBuffer; }

  struct LightBuffer {
    gl::Texture diffuse = gl::Texture::uninitialized();
    gl::Texture specular = gl::Texture::uninitialized();
    gl::Framebuffer fbo = gl::Framebuffer::uninitialized();
  };

  [[nodiscard]] const LightBuffer &getLightBuffer() const {
    return lightBuffer;
  }

  struct TexFbo {
    gl::Texture texture = gl::Texture::uninitialized();
    gl::Framebuffer fbo = gl::Framebuffer::uninitialized();
    uint32_t index = ~0u;
  };

  struct CubeMapFbo {
    gl::CubeMap cubemap = gl::CubeMap::uninitialized();
    gl::Framebuffer fbo = gl::Framebuffer::uninitialized();
    uint32_t index = ~0u;
  };

  [[nodiscard]] const TexFbo &getLightCombineBuffer() const {
    return lightCombineBuffer;
  }

#ifndef NDEBUG
  [[nodiscard]] const TexFbo &getFinalOutBuffer() const { return finalOut; }
#endif

    LoadedGLTFScene LoadGltf(const std::string& name) final;

    std::vector<uint32_t>
    LoadMaterialLayers(const std::vector<GLTFMaterialLayer>& names);

    SharedTexture LoadTexture(const std::string& name) final;
    SharedTexture LoadCubemap(const std::string& right, const std::string& left,
                              const std::string& up, const std::string& down,
                              const std::string& front,
                              const std::string& back) final;
    Rendering::SharedShader LoadShader(const std::string& vertex,
                                       const std::string& fragment) final;

    struct GBuffer {
      gl::Texture albedo = gl::Texture::uninitialized();
      gl::Texture normal = gl::Texture::uninitialized();
      gl::Texture emissionAo = gl::Texture::uninitialized();
      gl::Texture metallicRoughness = gl::Texture::uninitialized();
      gl::Texture depth = gl::Texture::uninitialized();
      gl::Framebuffer fbo = gl::Framebuffer::uninitialized();
    };

    [[nodiscard]] const GBuffer& getGBuffer() const { return gBuffer; }

    struct LightBuffer {
      gl::Texture diffuse = gl::Texture::uninitialized();
      gl::Texture specular = gl::Texture::uninitialized();
      gl::Framebuffer fbo = gl::Framebuffer::uninitialized();
    };

    [[nodiscard]] const LightBuffer& getLightBuffer() const {
      return lightBuffer;
    }

    struct TexFbo {
      gl::Texture texture = gl::Texture::uninitialized();
      gl::Framebuffer fbo = gl::Framebuffer::uninitialized();
      uint32_t index = ~0u;
    };

    struct CubeMapFbo {
      gl::CubeMap cubemap = gl::CubeMap::uninitialized();
      gl::Framebuffer fbo = gl::Framebuffer::uninitialized();
      uint32_t index = ~0u;
    };

    [[nodiscard]] const TexFbo& getLightCombineBuffer() const {
      return lightCombineBuffer;
    }

#ifndef NDEBUG
    [[nodiscard]] const TexFbo& getFinalOutBuffer() const { return finalOut; }
#endif

  protected:
#ifdef _WIN32
  void InitWithWin32(Window &w);
  void DestroyWithWin32();
  HDC deviceContext;   //...Device context?
  HGLRC renderContext; // Permanent Rendering Context
#endif
    struct CameraData {
      NCL::Maths::Vector2i offset;
      NCL::Maths::Vector2i size;
      OGLTexture* skybox;
    };

    struct WrittenData {
      std::vector<CameraData> cameras{};
      size_t instances = 0;
      std::vector<ecs::EntityHandle> pointLights = {};
      uint32_t cameraDataSize = 0;
      uint32_t instanceDataOffset = 0;
      uint32_t instanceDataSize = 0;
      uint32_t pointLightDataOffset = 0;
      uint32_t pointLightDataSize = 0;
      size_t shadowMatrices = 0;
      uint32_t shadowMatrixDataOffset = 0;
      uint32_t shadowMatrixDataSize = 0;
    };

    enum class Stage : uint8_t { Deferred, Transparent };

    WrittenData writeFrameData();
    void drawDeferred(const WrittenData& data);
    void drawLights(const WrittenData& data);
    void drawPointLights(const WrittenData& data);

    void combineLights();

    void drawSkybox(const WrittenData& data);

    void renderBloom();

    void postProcess();

#ifndef NDEBUG
    void drawDebug();
#endif

    inline void recreateFrameBuffers() {
      recreateGBuffer();
      recreateLightBuffer();
      recreateLightCombineBuffer();
      recreatePostProcessBuffer();
      recreateBloomMips();
    }

    void createShaders();

    void recreateGBuffer();
    void recreateLightBuffer();
    void recreateLightCombineBuffer();
    void recreatePostProcessBuffer();
    void recreateBloomMips();

    struct MaterialData {
      Vector4 albedoColour = Vector4(1, 1, 1, 1);
      Vector3 emissionColour = Vector3(0, 0, 0);
      uint32_t albedo = ~0u;
      uint32_t bump = ~0u;
      uint32_t occlusion = ~0u;
      uint32_t emission = ~0u;
      uint32_t metallic = ~0u;

      float metallicFactor = 0.0f;
      float roughnessFactor = 1.0f;
      float alphaCutoff = 0.5f;
      float padding = 0.f;
    };

    struct InstanceData {
      NCL::Maths::Matrix4 modelMatrix;
      NCL::Maths::Vector4 color = {1.f, 1.f, 1.f, 1.f};
      uint32_t materialIndex = ~0u;
      uint32_t meshIndex = ~0u;
      NCL::Maths::Vector2 padding{};
    };

    struct MeshData {
      NCL::Maths::Vector3 minBounds{};
      uint32_t indexCount = 0;
      NCL::Maths::Vector3 maxBounds{};
      uint32_t firstIndex = 0;
      NCL::Maths::Vector3 padding{};
      uint32_t firstVertex = 0;
    };

    struct PointLightData {
      NCL::Maths::Vector3 position;
      float radius;
      NCL::Maths::Vector3 color;
      uint32_t shadowMatrixIndex;
      uint32_t shadowMapIndex;
    };

    struct Buffers {
      gl::Buffer vertices = gl::Buffer::uninitialized();
      gl::Buffer indices = gl::Buffer::uninitialized();
      gl::Buffer meshData = gl::Buffer::uninitialized();
      gl::Buffer textures = gl::Buffer::uninitialized();
      gl::Buffer materials = gl::Buffer::uninitialized();
      gl::Buffer indirectDraw = gl::Buffer::uninitialized();
      gl::Buffer frameData = gl::Buffer::uninitialized();
      GLuint vertexEnd = 0;
      GLuint indexEnd = 0;
      GLuint meshDataEnd = 0;
      GLuint textureEnd = 0;
      GLuint materialEnd = 0;
    };

    Buffers buffers{};

    std::vector<std::shared_ptr<OGLTexture>> loadedTextures{};

    GBuffer gBuffer{};
    LightBuffer lightBuffer{};

    TexFbo lightCombineBuffer{};

    uint32_t nextTextureIndex = 0;

    gl::Vao meshVao = gl::Vao::uninitialized();
    gl::Vao blankVao = gl::Vao::uninitialized();

    gl::Program cullComputeShader{};
    std::shared_ptr<OGLShader> defaultShader;
    gl::Program pointLightCullShader{};
    std::shared_ptr<OGLShader> pointLightShadowShader;
    std::shared_ptr<OGLShader> pointLightShader;
    std::shared_ptr<OGLShader> lightCombineShader;
    std::shared_ptr<OGLShader> skyboxShader;

    std::shared_ptr<OGLShader> downsampleShader;
    std::shared_ptr<OGLShader> upsampleShader;
    std::shared_ptr<OGLShader> bloomShader;

    std::shared_ptr<OGLShader> fxaaShader;

    static constexpr size_t bloomMipCount = 5;
    static constexpr float bloomFilterRadius = 0.005f;
    struct BloomMip {
      TexFbo tf;
      Vector2 size;
      Vector2i sizei;
    };
    std::array<BloomMip, bloomMipCount> bloomMips{};

    std::array<TexFbo, 2> postProcessBuffers{};

    std::unordered_map<ecs::EntityHandle, CubeMapFbo> shadowMaps{};

#ifndef NDEBUG
    TexFbo finalOut{};

    struct DebugLine {
      Vector4 color;
      Vector3 position;
    };
    gl::Buffer debugLines = gl::Buffer::uninitialized();
    gl::Vao debugLineVao = gl::Vao::uninitialized();
    SharedOGLShader debugLineShader;
#endif

  private:
    bool initState;
  };

  struct WrittenData {
    std::vector<CameraData> cameras{};
    size_t instances = 0;
    std::vector<ecs::EntityHandle> pointLights = {};
    uint32_t cameraDataSize = 0;
    uint32_t instanceDataOffset = 0;
    uint32_t instanceDataSize = 0;
    uint32_t pointLightDataOffset = 0;
    uint32_t pointLightDataSize = 0;
    size_t shadowMatrices = 0;
    uint32_t shadowMatrixDataOffset = 0;
    uint32_t shadowMatrixDataSize = 0;
  };

  enum class Stage : uint8_t { Deferred, Transparent };

  WrittenData writeFrameData();
  void drawDeferred(const WrittenData &data);
  void drawShadows(const WrittenData &data);
  void drawPointLightShadows(const WrittenData &data);
  void drawLights(const WrittenData &data);
  void drawPointLights(const WrittenData &data);

  void combineLights();

  void drawSkybox(const WrittenData &data);

  void renderBloom();

  void postProcess();

#ifndef NDEBUG
  void drawDebug();
#endif

  inline void recreateFrameBuffers() {
    recreateGBuffer();
    recreateLightBuffer();
    recreateLightCombineBuffer();
    recreatePostProcessBuffer();
    recreateBloomMips();
  }

  void createShaders();

  void recreateGBuffer();
  void recreateLightBuffer();
  void recreateLightCombineBuffer();
  void recreatePostProcessBuffer();
  void recreateBloomMips();

  struct MaterialData {
    Vector4 albedoColour = Vector4(1, 1, 1, 1);
    Vector3 emissionColour = Vector3(0, 0, 0);
    uint32_t albedo = ~0u;
    uint32_t bump = ~0u;
    uint32_t occlusion = ~0u;
    uint32_t emission = ~0u;
    uint32_t metallic = ~0u;

    float metallicFactor = 0.0f;
    float roughnessFactor = 1.0f;
    float alphaCutoff = 0.5f;
    float padding = 0.f;
  };

  struct InstanceData {
    NCL::Maths::Matrix4 modelMatrix;
    NCL::Maths::Vector4 color = {1.f, 1.f, 1.f, 1.f};
    uint32_t materialIndex = ~0u;
    uint32_t meshIndex = ~0u;
    NCL::Maths::Vector2 padding{};
  };

  struct MeshData {
    NCL::Maths::Vector3 minBounds{};
    uint32_t indexCount = 0;
    NCL::Maths::Vector3 maxBounds{};
    uint32_t firstIndex = 0;
    NCL::Maths::Vector3 padding{};
    uint32_t firstVertex = 0;
  };

  struct PointLightData {
    NCL::Maths::Vector3 position;
    float radius;
    NCL::Maths::Vector3 color;
    uint32_t shadowMatrixIndex;
    uint32_t shadowMapIndex;
  };

  struct Buffers {
    gl::Buffer vertices = gl::Buffer::uninitialized();
    gl::Buffer indices = gl::Buffer::uninitialized();
    gl::Buffer meshData = gl::Buffer::uninitialized();
    gl::Buffer textures = gl::Buffer::uninitialized();
    gl::Buffer materials = gl::Buffer::uninitialized();
    gl::Buffer indirectDraw = gl::Buffer::uninitialized();
    gl::Buffer frameData = gl::Buffer::uninitialized();
    GLuint vertexEnd = 0;
    GLuint indexEnd = 0;
    GLuint meshDataEnd = 0;
    GLuint textureEnd = 0;
    GLuint materialEnd = 0;
  };

  Buffers buffers{};

  std::vector<std::shared_ptr<OGLTexture>> loadedTextures{};

  GBuffer gBuffer{};
  LightBuffer lightBuffer{};

  TexFbo lightCombineBuffer{};

  uint32_t nextTextureIndex = 0;

  gl::Vao meshVao = gl::Vao::uninitialized();
  gl::Vao blankVao = gl::Vao::uninitialized();

  gl::Program cullComputeShader{};
  std::shared_ptr<OGLShader> defaultShader;
  gl::Program pointLightCullShader{};
  std::shared_ptr<OGLShader> pointLightShadowShader;
  std::shared_ptr<OGLShader> pointLightShader;
  std::shared_ptr<OGLShader> lightCombineShader;
  std::shared_ptr<OGLShader> skyboxShader;

  std::shared_ptr<OGLShader> downsampleShader;
  std::shared_ptr<OGLShader> upsampleShader;
  std::shared_ptr<OGLShader> bloomShader;

  std::shared_ptr<OGLShader> fxaaShader;

  static constexpr size_t bloomMipCount = 5;
  static constexpr float bloomFilterRadius = 0.005f;
  struct BloomMip {
    TexFbo tf;
    Vector2 size;
    Vector2i sizei;
  };
  std::array<BloomMip, bloomMipCount> bloomMips{};

  std::array<TexFbo, 2> postProcessBuffers{};

  std::unordered_map<ecs::EntityHandle, CubeMapFbo> shadowMaps{};

#ifndef NDEBUG
  TexFbo finalOut{};

  struct DebugLine {
    Vector4 color;
    Vector3 position;
  };
  gl::Buffer debugLines = gl::Buffer::uninitialized();
  gl::Vao debugLineVao = gl::Vao::uninitialized();
  SharedOGLShader debugLineShader;
#endif

private:
  bool initState;
};
} // namespace NCL::Rendering
