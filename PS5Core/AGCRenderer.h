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

#include "scene.hpp"
#include <agc.h>
#include <string>
#include <vector>

constexpr uint32_t SWAPCOUNT = 2;

constexpr uint32_t SCREENWIDTH = 1920;
constexpr uint32_t SCREENHEIGHT = 1080;

struct PS5Shader {
  uint8_t* allocation = nullptr;
  sce::Agc::Shader* binary = nullptr;
};

namespace NCL {
  namespace PS5 {
    class AGCRenderer : public NCL::Rendering::RendererBase,
                        public CSC8503::GameTechRendererInterface {
    public:
      AGCRenderer(Window& w, NCL::Scene& scene);
      ~AGCRenderer();

      std::vector<Rendering::Mesh>
      LoadMeshes(const std::vector<std::string>& names) final;
      Rendering::LoadedGLTFScene LoadGltf(const std::string& name) final;
      Rendering::SharedTexture LoadTexture(const std::string& name) final;
      Rendering::SharedShader LoadShader(const std::string& vertex,
                                         const std::string& fragment) final;

      Rendering::SharedTexture
      LoadCubemap(const std::string& right, const std::string& left,
                  const std::string& up, const std::string& down,
                  const std::string& front, const std::string& back) final;

      const MemoryAllocator& GetAllocator() const { return allocator; }

      void BeginFrame() final;
      void Render() final;

    protected:
      void OnWindowResize(int w, int h);
      void OnWindowDetach() {}; // Most renderers won't care about this

      void EndFrame();
      void SwapBuffers();

      sce::Agc::CxDepthRenderTarget CreateDepthBufferTarget(uint32_t width,
                                                            uint32_t height);
      sce::Agc::CxDepthRenderTarget
      CreateDepthBufferTarget(sce::Agc::Core::DepthRenderTargetSpec& spec);

      sce::Agc::CxRenderTarget CreateColourBufferTarget(uint32_t width,
                                                        uint32_t height,
                                                        bool isFloat = false);
      sce::Agc::CxRenderTarget
      CreateColourBufferTarget(sce::Agc::Core::RenderTargetSpec& spec);

      uint32_t currentSwap = 0;
      int videoHandle = 0;
      int videoOutputSet = 0;

      sce::Agc::Label* swapLabels;
      sce::Agc::Core::BasicContext frameContexts[SWAPCOUNT];

      struct RenderTargetTemp {
        sce::Agc::Core::RenderTargetSpec spec;
        sce::Agc::CxRenderTarget renderTarget;
        sce::Agc::CxRenderTargetMask targetMask;
      };

      RenderTargetTemp backBuffers[SWAPCOUNT];

      sce::Agc::Core::BasicContext* frameContext = nullptr;

      sce::Agc::Core::Sampler defaultSampler;
      sce::Agc::Core::Sampler pixelSampler;

      MemoryAllocator allocator;

      sce::Agc::CxDepthRenderTarget depthTarget;
    };
  } // namespace PS5
} // namespace NCL
