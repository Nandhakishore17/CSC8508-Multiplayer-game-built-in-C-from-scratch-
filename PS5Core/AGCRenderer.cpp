/******************************************************************************
This file is part of the Newcastle PS5 Tutorial Series

Author:Rich Davison
Contact:richgdavison@gmail.com
License: MIT (see LICENSE file at the top of the source tree)
*//////////////////////////////////////////////////////////////////////////////
#include "AGCRenderer.h"
#include "GameTimer.h"
#include "Mesh.h"
#include "Window.h"
#include "components.hpp"
#include "imgui_impl_ps5.h"
#include "scene.hpp"
#include <ps5-logger.hpp>
#include <video_out.h>

SHADER(TriangleShader, gs)
SHADER(TriangleShader, ps)

namespace NCL {
  namespace PS5 {

    void AGCRenderer::BeginFrame() {
      PS5_TRACE("Begin Frame");
      float dt = NCL::Window::GetWindow()->GetTimer().GetTimeDeltaSeconds();
      ImGui_ImplPS5_NewFrame(dt);
      ImGui::NewFrame();
    }

    void AGCRenderer::Render() {
      PS5_TRACE("Render");
      StartFrame();

      auto& f = currentFrame();

      ShaderConstants frame{};

      WriteCameraData();
      WriteObjectData();

      RenderScene();

      frameContext->setShaders(nullptr, triShaderV, triShaderF,
                               sce::Agc::UcPrimitiveType::Type::kTriList);

      frameContext->m_sb.setState(backBuffers[currentSwap].targetMask);
      sce::Agc::CxViewport viewPort;
      sce::Agc::Core::setViewport(&viewPort, SCREENWIDTH, SCREENHEIGHT, 0, 0,
                                  -1.0f, 1.0f);
      frameContext->m_sb.setState(viewPort);
      frameContext->m_sb.setState(backBuffers[currentSwap].renderTarget);
      frameContext->m_sb.setState(depthTarget);

      sce::Agc::CxDepthStencilControl depthControl;
      depthControl.init()
          .setDepth(sce::Agc::CxDepthStencilControl::Depth::kDisable)
          .setDepthWrite(sce::Agc::CxDepthStencilControl::DepthWrite::kDisable);
      frameContext->m_sb.setState(depthControl);

      frameContext->m_bdr.getStage(sce::Agc::ShaderType::kGs)
          .setConstantBuffers(0, 1, &currentFrame().constantBuffer);
      frameContext->m_bdr.getStage(sce::Agc::ShaderType::kPs)
          .setConstantBuffers(0, 1, &currentFrame().constantBuffer);

      frameContext->drawIndexAuto(3);

      EndFrame();
    }

    void AGCRenderer::WriteCameraData() {
      auto& f = currentFrame();
      std::vector<components::Camera::Uniforms> cameraData;
      auto view = activeScene.view<components::Transform, components::Camera>();
    }

    void AGCRenderer::WriteObjectData() {}

    void AGCRenderer::CullObjects() {}

    void AGCRenderer::RenderScene() {}

    AGCRenderer::AGCRenderer(Window& w, NCL::Scene& scene)
        : RendererBase(w, scene) {
      setupRenderCore();

      PS5_TRACE("Loading shaders");
      {
        auto err = sce::Agc::createShader(
            &triShaderV, TriangleShader::gs_header, TriangleShader::gs_text);
        PS5_ASSERT(err == SCE_OK, "Failed to make triangle GS shader");
      }
      {
        auto err = sce::Agc::createShader(
            &triShaderF, TriangleShader::ps_header, TriangleShader::ps_text);
        PS5_ASSERT(err == SCE_OK, "Failed to make triangle PS shader");
      }
      PS5_TRACE("Shaders loaded");

      PS5_TRACE("Tri Gs type: ", (int)triShaderV->m_type);
      PS5_TRACE("Tri Ps type: ", (int)triShaderF->m_type);

      PS5_ASSERT(triShaderV->m_type == sce::Agc::ShaderType::kGs,
                 "Triangle shader vertex shader was not of type geometry!");
      PS5_ASSERT(triShaderF->m_type == sce::Agc::ShaderType::kPs,
                 "Triangle shader fragment shader was not of type pixel!");

      PS5_TRACE("Setting up buffers");
      constexpr size_t initialVertexCount = 10'000;
      constexpr size_t sizePerVertex =
          sizeof(NCL::Rendering::MeshData::SkinnedVertex);
      constexpr size_t totalVertexBufferSize =
          initialVertexCount * sizePerVertex;
      auto vertexData = MemoryAllocator::Allocate(totalVertexBufferSize,
                                                  sce::Agc::Alignment::kBuffer);
      PS5_TRACE("Vertex buffer allocated, setting up AGC buffer");
      sce::Agc::Core::BufferSpec vertexBufSpec;
      vertexBufSpec.initAsRegularBuffer(vertexData.ptr, sizePerVertex,
                                        initialVertexCount);

      {
        SceError error = sce::Agc::Core::initialize(
            buffers.vertices.GetAGCPointer(), &vertexBufSpec);
        PS5_ASSERT(error == SCE_OK, "Failed to create vertex AGC Buffer.");
      }
      PS5_TRACE("Vertex buffer AGC buffer created");

      constexpr size_t initialIndexCount = 10'000;
      constexpr size_t sizePerIndex = sizeof(unsigned int);
      constexpr size_t totalIndexBufferSize = initialIndexCount * sizePerIndex;

      auto indexData = MemoryAllocator::Allocate(totalIndexBufferSize,
                                                 sce::Agc::Alignment::kBuffer);
      PS5_TRACE("Index buffer allocated, setting up AGC buffer");
      sce::Agc::Core::BufferSpec indexBufSpec;
      indexBufSpec.initAsRegularBuffer(indexData.ptr, sizePerIndex,
                                       initialIndexCount);
      {
        SceError error = sce::Agc::Core::initialize(
            buffers.indices.GetAGCPointer(), &indexBufSpec);
        PS5_ASSERT(error == SCE_OK, "Failed to create index AGC Buffer.");
      }
      PS5_TRACE("Index buffer AGC buffer created");

      PS5_TRACE("ImGui Setup");
      IMGUI_CHECKVERSION();
      PS5_TRACE("Creating ImGui context");
      ImGui::CreateContext();
      PS5_TRACE("Setting ImGui config flags and style");
      ImGuiIO& io = ImGui::GetIO();
      io.ConfigFlags |=
          ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;
      ImGui::StyleColorsDark();
      PS5_TRACE("Initializing ImGui for PS5");
      ImGui_ImplPS5_Init();
      PS5_TRACE("ImGui setup complete");

      PS5_DEBUG("AGC Renderer setup complete");
    }

    AGCRenderer::~AGCRenderer() {
      ImGui_ImplPS5_Shutdown();
      ImGui::DestroyContext();
    }

    void AGCRenderer::OnWindowResize(int w, int h) {}

    void AGCRenderer::StartFrame() {
      while (swapLabels[currentSwap].m_value != 1) {
        sceKernelUsleep(1000);
      }
      // If we get to here, the previous frame is defnitely finished, we can now
      // reset the fence.
      swapLabels[currentSwap].m_value = 0;

      frameContext = &frameContexts[currentSwap];

      frameContext->reset();
      frameContext->m_dcb.resetBuffer();
      frameContext->m_dcb.waitUntilSafeForRendering(videoHandle, currentSwap);

      sce::Agc::CxViewport viewPort;
      sce::Agc::Core::setViewport(&viewPort, SCREENWIDTH, SCREENHEIGHT, 0, 0,
                                  -1.0f, 1.0f);

      frameContext->m_sb.reset();
      frameContext->m_sb.setState(viewPort);
      frameContext->m_sb.setState(backBuffers[currentSwap].targetMask);
      frameContext->m_sb.setState(backBuffers[currentSwap].renderTarget);
      frameContext->m_sb.setState(depthTarget);

      sce::Agc::ShUserDataGs userData;
      userData.init().setData(0xffffffff);
      frameContext->m_dcb.setShRegisterDirect(userData.m_regs[0]);

      sce::Agc::CxPrimitiveSetup primState;
      primState.init();
      frameContext->m_sb.setState(primState);

      frameContext->m_dcb.setIndexSize(sce::Agc::IndexSize::k32,
                                       sce::Agc::GeCachePolicy::kBypass);

      //// Clear both color and depth targets by just using toolkit functions.
      sce::Agc::Core::Encoder::EncoderValue clearColor =
          sce::Agc::Core::Encoder::encode(
              backBuffers[currentSwap].spec.getFormat(), {0, 0, 0, 1});
      sce::Agc::Toolkit::Result tk0 = sce::Agc::Toolkit::clearRenderTargetCs(
          &frameContext->m_dcb, &backBuffers[currentSwap].renderTarget,
          clearColor);
      sce::Agc::Toolkit::Result tk1 =
          sce::Agc::Toolkit::clearDepthRenderTargetCs(&frameContext->m_dcb,
                                                      &depthTarget);
      sce::Agc::Toolkit::Result wat =
          frameContext->resetToolkitChangesAndSyncToGl2(tk0 | tk1);

      if (wat.m_errorCode != SCE_OK) {
        PS5_ERROR("Failed to clear targets with toolkit: error code 0x%X",
                  wat.m_errorCode);
      }
    }

    void AGCRenderer::EndFrame() {
      ImGui::Render();
      ImGui_ImplPS5_RenderDrawData(ImGui::GetDrawData());
      ImGui::EndFrame();
      SwapBuffers();
    }

    /*
    void AGCRenderer::DrawBoundMesh(sce::Agc::Core::BasicContext& context,
    AGCMesh& m) { if (m.GetIndexCount() > 0) {
    context.drawIndex(m.GetIndexCount(), m.GetAGCIndexData());
            }
            else {
                    context.drawIndexAuto(m.GetVertexCount());
            }
    }

    void AGCRenderer::DrawBoundMeshInstanced(sce::Agc::Core::BasicContext&
    context, AGCMesh& m, uint32_t instanceCount) {
            context.m_dcb.setNumInstances(instanceCount);
            if (m.GetIndexCount() > 0) {
                    context.drawIndex(m.GetIndexCount(), m.GetAGCIndexData());
            }
            else {
                    context.drawIndexAuto(m.GetVertexCount());
            }
            context.m_dcb.setNumInstances(1);
    }
    */
  } // namespace PS5
} // namespace NCL
