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

#include "../Assets/Shaders/PSSL/Interop.h" //Always include this before any PSSL headers
#include "../Assets/Shaders/PSSL/ShaderConstants.psslh"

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
      Rendering::SharedShader LoadShader(const std::string& vertex,
                                         const std::string& fragment) final;

      std::vector<size_t>
      LoadMaterialLayers(const std::vector<GLTFMaterialLayer>& layers);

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

      void WriteCameraData();
      void WriteObjectData();
      void CullObjects();
      void RenderScene();

      void EndFrame();
      void SwapBuffers();

      void setupRenderCore();

      sce::Agc::CxDepthRenderTarget CreateDepthBufferTarget(uint32_t width,
                                                            uint32_t height);
      sce::Agc::CxDepthRenderTarget
      CreateDepthBufferTarget(sce::Agc::Core::DepthRenderTargetSpec& spec);

      sce::Agc::CxRenderTarget CreateColourBufferTarget(uint32_t width,
                                                        uint32_t height,
                                                        bool isFloat = false);

      sce::Agc::CxRenderTarget
      CreateColourBufferTarget(sce::Agc::Core::RenderTargetSpec& spec);
      NCL::PS5::AGCTexture*
      CreateFrameBufferTextureSlot(const std::string& name);

      uint32_t currentSwap = 0;
      int videoHandle = 0;
      int videoOutputSet = 0;

      sce::Agc::Label* swapLabels;
      sce::Agc::Core::BasicContext frameContexts[SWAPCOUNT];

      struct BumpAllocator {
        Allocation<void> allocation;
        uint8_t* data; // Current write point of our memory
        size_t bytesWritten;

        template <typename T> void WriteData(T value) {
          memcpy(data, &value, sizeof(T));
          data += sizeof(T);
          bytesWritten += sizeof(T);
        }
        void WriteData(void* inData, size_t byteCount) {
          memcpy(data, inData, byteCount);
          data += byteCount;
          bytesWritten += byteCount;
        }

        void AlignData(size_t alignment) {
          uint8_t* oldData = data;
          data = (uint8_t*)((((uintptr_t)data + alignment - 1) /
                             (uintptr_t)alignment) *
                            (uintptr_t)alignment);
          bytesWritten += data - oldData;
        }

        void Reset() {
          bytesWritten = 0;
          data = (uint8_t*)allocation.ptr;
        }
      };

      struct InstanceData {
        Matrix4 modelMatrix;
        uint32_t meshIndex;
        uint32_t materialIndex;
      };

      template <typename T = void> struct MappedBuffer {
        Allocation<T> allocation;
        uint8_t* data;
      };

      struct FrameData {
        sce::Agc::Core::Buffer constantBuffer;
        MappedBuffer<components::Camera::Uniforms> cameraBuffer;
        MappedBuffer<InstanceData> instanceBuffer;
      };

      std::array<FrameData, FRAMES_IN_FLIGHT> frameData;
      inline FrameData& currentFrame() { return frameData[currentSwap]; }

      struct Buffers {
        AGCBuffer vertices;
        AGCBuffer indices;
        size_t vertexEnd = 0;
        size_t indexEnd = 0;
      };

      Buffers buffers;

      sce::Agc::Shader* triShaderV = nullptr;
      sce::Agc::Shader* triShaderF = nullptr;

      struct RenderTargetTemp {
        sce::Agc::Core::RenderTargetSpec spec;
        sce::Agc::CxRenderTarget renderTarget;
        sce::Agc::CxRenderTargetMask targetMask;
      };

      RenderTargetTemp backBuffers[SWAPCOUNT];

      sce::Agc::Core::BasicContext* frameContext = nullptr;

      sce::Agc::Core::Sampler defaultSampler;
      sce::Agc::Core::Sampler pixelSampler;

      Allocation<sce::Agc::Core::Texture> bindlessTextures;
      Allocation<sce::Agc::Core::Buffer> bindlessBuffers;
      uint32_t bufferCount;

      sce::Agc::Core::Buffer textureBuffer;
      std::map<std::string, std::shared_ptr<NCL::PS5::AGCTexture>> textureMap;

      sce::Agc::Core::Buffer arrayBuffer;

      sce::Agc::CxDepthRenderTarget depthTarget;

      sce::Agc::CxRenderTarget screenTarget;
      NCL::PS5::AGCTexture* screenTex; // ptr into bindless array
    };
  } // namespace PS5
} // namespace NCL
