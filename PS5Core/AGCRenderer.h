/******************************************************************************
This file is part of the Newcastle PS5 Tutorial Series

Author:Rich Davison
Contact:richgdavison@gmail.com
License: MIT (see LICENSE file at the top of the source tree)
*//////////////////////////////////////////////////////////////////////////////
#pragma once
#include "AGCTexture.h"
#include "GameTechRendererInterface.h"
#include "Mesh.h"
#include "PS5MemoryAllocator.h"
#include "RendererBase.h"

#include "AGCBuffer.h"
#include "AGCShader.h"
#include "components/camera.hpp"
#include "scene.hpp"
#include <AGCTexture.h>
#include <agc.h>
#include <array>
#include <string>
#include <vector>

constexpr uint32_t SWAPCOUNT = 2;

constexpr uint32_t SCREENWIDTH = 1920;
constexpr uint32_t SCREENHEIGHT = 1080;

#define SHADER(_NAMESPACE, _NAME)                                              \
  namespace _NAMESPACE {                                                       \
    extern char _NAME##_header[];                                              \
    extern const char _NAME##_text[];                                          \
  }

struct PS5Shader {
  uint8_t* allocation = nullptr;
  sce::Agc::Shader* binary = nullptr;
};

namespace NCL {
  namespace PS5 {
    const uint32_t DCB_SIZE = 1024 * 1024; // 10KB command buffer storage

    const int SHADOW_SIZE = 8192;
    const int FRAMES_IN_FLIGHT = 2;

    const int BINDLESS_TEX_COUNT = 128;
    const int BINDLESS_BUFFER_COUNT = 128;

    const size_t LINE_STRIDE = sizeof(Vector4) + sizeof(Vector4);
    const size_t TEXT_STRIDE =
        sizeof(Vector2) + sizeof(Vector2) + sizeof(Vector4);

    class AGCRenderer : public NCL::Rendering::RendererBase,
                        public CSC8503::GameTechRendererInterface {
    public:
      AGCRenderer(Window& w, NCL::Scene& scene);
      ~AGCRenderer();

      std::vector<Rendering::Mesh>
      LoadMeshes(const std::vector<std::string>& names) final;
      std::vector<Rendering::Mesh>
      LoadMeshes(const std::vector<Rendering::MeshData>& meshData);
      Rendering::LoadedGLTFScene LoadGltf(const std::string& name) final;
      Rendering::SharedTexture LoadTexture(const std::string& name) final;
      components::Animation
      LoadAnimation(const Rendering::MeshData& meshData,
                    const Rendering::MeshAnimation& animation) final;

      Rendering::Material
      LoadMaterial(const NCL::Rendering::MeshMaterial& mat) final;

      std::vector<uint32_t>
      LoadMaterialLayers(const std::vector<GLTFMaterialLayer>& layers) final;

      Rendering::SharedTexture
      LoadCubemap(const std::string& right, const std::string& left,
                  const std::string& up, const std::string& down,
                  const std::string& front, const std::string& back) final;

      void BeginFrame() final;
      void Render() final;

    protected:
      void OnWindowResize(int w, int h);
      void OnWindowDetach() {}; // Most renderers won't care about this

      void StartFrame();

      struct CameraData {
        NCL::Maths::Vector2i offset;
        NCL::Maths::Vector2i size;
        AGCTexture* skybox;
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
      };

      enum class Stage : uint8_t { Deferred, Transparent };

      WrittenData writeFrameData();
      void drawDeferred(const WrittenData& data);
      void drawLights(const WrittenData& data);
      void drawPointLights(const WrittenData& data);

      void combineLights();

      void postProcess();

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

      struct TexTarget {
        sce::Agc::Core::Texture texture;
        sce::Agc::CxRenderTarget target;

        void initTex();
      };

      struct DepthTexTarget {
        sce::Agc::Core::Texture texture;
        sce::Agc::CxDepthRenderTarget target;

        void initTex();
        void uncompress(sce::Agc::Core::BasicContext&);
      };

      struct GBuffer {
        TexTarget albedo;
        TexTarget normal;
        TexTarget emissiveAo;
        TexTarget material;
        DepthTexTarget depth;
        sce::Agc::CxRenderTargetMask mask;

        void bind(sce::Agc::Core::BasicContext& context) const;
      };
      struct LightBuffer {
        TexTarget diffuse;
        TexTarget specular;
        sce::Agc::CxRenderTargetMask mask;

        void bind(sce::Agc::Core::BasicContext& context) const;
      };
      struct MaskedTarget {
        TexTarget target;
        sce::Agc::CxRenderTargetMask mask;

        void bind(sce::Agc::Core::BasicContext& context) const;
      };

      GBuffer gBuffer;
      LightBuffer lightBuffer;
      MaskedTarget lightCombineBuffer;

      MaskedTarget createFbo(sce::Agc::Core::DataFormat format, uint32_t width,
                             uint32_t height);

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
        NCL::Maths::Vector3 padding;
        uint32_t shadowMapIndex;
      };

      void EndFrame();
      void SwapBuffers();

      void setupRenderCore();

      sce::Agc::CxDepthRenderTarget CreateDepthBufferTarget(uint32_t width,
                                                            uint32_t height);
      sce::Agc::CxDepthRenderTarget
      CreateDepthBufferTarget(sce::Agc::Core::DepthRenderTargetSpec& spec);

      sce::Agc::CxRenderTarget
      CreateColourBufferTarget(uint32_t width, uint32_t height,
                               sce::Agc::Core::DataFormat format = {
                                   sce::Agc::Core::TypedFormat::k8_8_8_8UNorm,
                                   sce::Agc::Core::Swizzle::kRGBA_R4S4});

      sce::Agc::CxRenderTarget
      CreateColourBufferTarget(sce::Agc::Core::RenderTargetSpec& spec);

      uint32_t currentSwap = 0;
      int videoHandle = 0;
      int videoOutputSet = 0;

      sce::Agc::Label* swapLabels;
      sce::Agc::Core::BasicContext frameContexts[SWAPCOUNT];

      template <typename T = void> struct MappedBuffer {
        Allocation<T> allocation;
        sce::Agc::Core::Buffer buffer;
      };

      struct FrameData {
        sce::Agc::Core::Buffer constantBuffer;
        Allocation<uint8_t> allocation;
        sce::Agc::Core::Buffer cameraBuffer;
        sce::Agc::Core::Buffer instanceBuffer;
        sce::Agc::Core::Buffer pointLightBuffer;
        Allocation<sce::Agc::DrawIndexIndirectArgs> drawArgsAllocation;
        size_t drawCount;
      };

      std::array<FrameData, FRAMES_IN_FLIGHT> frameData;
      inline FrameData& currentFrame() { return frameData[currentSwap]; }

      struct Buffers {
        AGCBuffer vertices;
        AGCBuffer skinData;
        AGCBuffer indices;
        AGCBuffer meshData;
        AGCBuffer jointData;
        AGCBuffer textures;
        AGCBuffer materialData;
        size_t vertexEnd = 0;
        size_t skinDataEnd = 0;
        size_t indexEnd = 0;
        size_t meshDataEnd = 0;
        size_t jointDataEnd = 0;
        size_t texturesEnd = 0;
        size_t materialDataEnd = 0;
      };

      Buffers buffers;

      Allocation<sce::Agc::DrawIndexIndirectArgs> pointLightIndirectArg;

      sce::Agc::Shader* basicShaderV = nullptr;
      sce::Agc::Shader* basicShaderF = nullptr;
      sce::Agc::Shader* pointLightV = nullptr;
      sce::Agc::Shader* pointLightF = nullptr;
      sce::Agc::Shader* lightCombineF = nullptr;

      sce::Agc::Shader* fullscreenV = nullptr;
      sce::Agc::Shader* blitF = nullptr;
      sce::Agc::Shader* fxaaF = nullptr;

      sce::Agc::Shader* cullC = nullptr;
      sce::Agc::Shader* lightCullC = nullptr;
      sce::Agc::Shader* skinC = nullptr;

      struct RenderTargetTemp {
        sce::Agc::Core::RenderTargetSpec spec;
        sce::Agc::CxRenderTarget renderTarget;
        sce::Agc::CxRenderTargetMask targetMask;
      };

      RenderTargetTemp backBuffers[SWAPCOUNT];

      sce::Agc::Core::BasicContext* frameContext = nullptr;

      sce::Agc::Core::Sampler defaultSampler;
      sce::Agc::Core::Sampler pixelSampler;

      std::map<std::string, std::shared_ptr<NCL::PS5::AGCTexture>> textureMap;

      std::array<std::vector<AGCBuffer>, FRAMES_IN_FLIGHT> toDealloc{};
    };
  } // namespace PS5
} // namespace NCL
