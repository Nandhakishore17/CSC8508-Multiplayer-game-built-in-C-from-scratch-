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
#include <array>
#include <bit>
#include <ps5-logger.hpp>
#include <video_out.h>

#include <stdlib.h>

#define ENABLE_SCE_AGC_IMGUI_IMPL
#include "imgui/imgui_agc.h"

SHADER(BasicShader, gs)
SHADER(BasicShader, ps)
SHADER(PointLightShader, gs)
SHADER(PointLightShader, ps)
SHADER(LightCombineShader, ps)

SHADER(FullscreenShader, gs)
SHADER(BlitShader, ps)
SHADER(FxaaShader, ps)

SHADER(CullShader, cs)
SHADER(LightCullShader, cs)

namespace {
  template <typename... Ts> struct overloaded : Ts... {
    using Ts::operator()...;
  };
} // namespace

namespace {
  uint8_t* allocDmem(sce::Agc::SizeAlign sizeAlign) {
    if (!sizeAlign.m_size) {
      return nullptr;
    }

    static uint32_t allocCount = 0;
    off_t offsetOut;

    const size_t alignment = (sizeAlign.m_align + 0xffffu) & ~0xffffu;
    const uint64_t size = (sizeAlign.m_size + 0xffffu) & ~0xffffu;

    int32_t ret = sceKernelAllocateMainDirectMemory(
        size, alignment, SCE_KERNEL_MTYPE_C_SHARED, &offsetOut);
    if (ret) {
      printf("sceKernelAllocateMainDirectMemory error:0x%x size:0x%zx\n", ret,
             size);
      return nullptr;
    }

    void* ptr = NULL;
    char namedStr[32];
    snprintf_s(namedStr, sizeof(namedStr), "agc_mesh_shader %d_%zuKB",
               allocCount++, size >> 10);
    ret = sceKernelMapNamedDirectMemory(
        &ptr, size, SCE_KERNEL_PROT_GPU_RW | SCE_KERNEL_PROT_CPU_RW, 0,
        offsetOut, alignment, namedStr);
    SCE_AGC_ASSERT_MSG(ret == SCE_OK, "Unable to map memory");
    return (uint8_t*)ptr;
  }

} // namespace

namespace NCL {
  namespace PS5 {

    void AGCRenderer::BeginFrame() {
      float dt = NCL::Window::GetWindow()->GetTimer().GetTimeDeltaSeconds();

      auto size = Window::GetWindow()->GetScreenSize();

      sce::Agc::ImGui_Impl::newFrame(size.x, size.y);
    }

    void AGCRenderer::Render() {
      StartFrame();

      activeScene.view<components::Transform>().each(
          [](components::Transform& transform) {
            transform.resetFrameFlags();
          });

      activeScene.view<components::Transform>().each(
          [](components::Transform& transform) {
            transform.recalculateGlobalTransform();
          });

      activeScene.view<components::Animation>().each(
          [](components::Animation& animation) {
            animation.update(Window::GetTimer().GetTimeDeltaSeconds());
          });

      auto& f = currentFrame();

      auto data = writeFrameData();

      sce::Agc::Core::gpuSyncEvent(
          &frameContext->m_dcb, sce::Agc::Core::SyncWaitMode::kDrainCompute,
          sce::Agc::Core::SyncCacheOp::kFlushWritesToGl2);

      if (!data.cameras.empty() && data.instances > 0) {
        drawDeferred(data);
        drawShadows(data);

        sce::Agc::Core::gpuSyncEvent(
            &frameContext->m_dcb, sce::Agc::Core::SyncWaitMode::kDrainGraphics,
            sce::Agc::Core::SyncCacheOp::kFlushWritesToGl2);

        gBuffer.depth.uncompress(*frameContext);

        drawLights(data);

        sce::Agc::Core::gpuSyncEvent(
            &frameContext->m_dcb, sce::Agc::Core::SyncWaitMode::kDrainGraphics,
            sce::Agc::Core::SyncCacheOp::kFlushWritesToGl2);

        combineLights();

        sce::Agc::Core::gpuSyncEvent(
            &frameContext->m_dcb, sce::Agc::Core::SyncWaitMode::kDrainGraphics,
            sce::Agc::Core::SyncCacheOp::kFlushWritesToGl2);

        postProcess();
      } else {
        frameContext->m_dcb.waitUntilSafeForRendering(videoHandle, currentSwap);
        frameContext->m_sb.setState(backBuffers[currentSwap].renderTarget);
        frameContext->m_sb.setState(backBuffers[currentSwap].targetMask);
        sce::Agc::CxViewport vp;
        sce::Agc::Core::setViewport(&vp, SCREENWIDTH, SCREENHEIGHT, 0, 0, 0.f,
                                    1.f);
        frameContext->m_sb.setState(vp);
      }

      ImGui::Render();
      sce::Agc::ImGui_Impl::renderDrawData(frameContext->m_dcb,
                                           ImGui::GetDrawData());

      EndFrame();
    }

    AGCRenderer::WrittenData AGCRenderer::writeFrameData() {
      WrittenData data{};
      auto& f = currentFrame();

      std::vector<components::Camera::Uniforms> cameraData;
      auto camView =
          activeScene
              .view<components::Transform, components::PerspectiveCameraZO>();
      cameraData.reserve(camView.size_hint());
      data.cameras.reserve(camView.size_hint());

      for (auto [entity, transform, camera] : camView.each()) {
        Matrix4 invView = transform.getGlobal();
        Matrix4 view = Matrix::Inverse(invView);

        camera.recalculateProjectionMatrix();
        Matrix4 projection = camera.getProjectionMatrix();
        projection[1][1] *= -1;
        Matrix4 invProjection = Matrix::Inverse(projection);

        Matrix4 viewProj = projection * view;
        Matrix4 invViewProj = Matrix::Inverse(viewProj);

        auto toPixels = [this](NCL::Size2D<float> size) {
          auto toPixel = [](NCL::Size<float> size, float max) {
            return std::visit(
                overloaded{
                    [](NCL::Pixel<float> pixel) { return pixel.value; },
                    [&](NCL::Proportion<float> proportion) {
                      return proportion.value * max;
                    },
                },
                size);
          };

          return NCL::Maths::Vector2i(
              static_cast<int32_t>(std::round(
                  toPixel(size.x, static_cast<float>(windowSize.x)))),
              static_cast<int32_t>(std::round(
                  toPixel(size.y, static_cast<float>(windowSize.y)))));
        };

        auto offset = toPixels(camera.getViewport().offset);
        auto size = toPixels(camera.getViewport().size);

        data.cameras.push_back(CameraData{
            .offset = offset,
            .size = size,
            .skybox = std::bit_cast<AGCTexture*>(camera.getSkybox().get()),
        });

        cameraData.push_back(components::Camera::Uniforms{
            .projectionMatrix = projection,
            .viewMatrix = view,
            .viewProjectionMatrix = viewProj,
            .invProjectionMatrix = invProjection,
            .invViewMatrix = invView,
            .invViewProjectionMatrix = invViewProj,
            .viewportSize =
                Vector2(static_cast<float>(size.x), static_cast<float>(size.y)),
            .viewportOffset = Vector2(static_cast<float>(offset.x),
                                      static_cast<float>(offset.y)),
        });
      }

      auto pointLightView =
          activeScene.view<components::Transform, components::PointLight>();

      std::vector<Matrix4> shadowMatrices{};
      std::vector<PointLightData> pointLightData{};
      shadowMatrices.reserve(pointLightView.size_hint() * 6);
      pointLightData.reserve(pointLightView.size_hint());
      data.pointLights.reserve(pointLightView.size_hint());

      uint32_t shadowMatrixIndex = 0;
      for (const auto& [eId, transform, pointLight] : pointLightView.each()) {
        const Matrix4& globalTransform = transform.getGlobal();
        Vector4 posCol = globalTransform.GetColumn(3);
        Vector3 pos = {posCol.x, posCol.y, posCol.z};

        PointLightData plData{
            .position = pos,
            .radius = pointLight.radius,
            .color = pointLight.color * pointLight.intensity,
            .shadowMatrixIndex = shadowMatrixIndex,
        };
        shadowMatrixIndex += 6;

        constexpr std::array<Vector3, 6> directions{
            Vector3{1, 0, 0},  Vector3{-1, 0, 0}, Vector3{0, 1, 0},
            Vector3{0, -1, 0}, Vector3{0, 0, 1},  Vector3{0, 0, -1},
        };

        Matrix4 projection =
            Matrix::PerspectiveLH_ZO(.1f, pointLight.radius, 1.f, 90.f);
        for (size_t i = 0; i < directions.size(); ++i) {
          Matrix4 view =
              Matrix::View(pos, pos + directions[i],
                           i == 2 || i == 3 ? Vector3{0.0, 0.0, -1.0}
                                            : Vector3{0.0, 1.0, 0.0});
          shadowMatrices.push_back(projection * view);
        }

        data.pointLights.push_back(eId);

        // TODO: Shadow maps
        plData.shadowMapIndex = ~0u;

        pointLightData.push_back(plData);
      }

      auto view = activeScene.view<components::Transform, Rendering::Mesh>();
      std::vector<InstanceData> instanceData{};
      instanceData.reserve(view.size_hint());

      struct SkinJob {
        uint32_t vertexReadIndex;
        uint32_t skinReadIndex;
        uint32_t vertexWriteIndex;
        uint32_t jointReadIndex;
        uint32_t vertexCount;
      };

      std::vector<SkinJob> skinJobs{};
      std::vector<MeshData> skinOutputs{};

      uint32_t firstVertex =
          buffers.vertexEnd / sizeof(NCL::Rendering::MeshData::Vertex);
      uint32_t firstMesh = buffers.meshDataEnd / sizeof(MeshData);

      uint32_t maxSkinnedVertexCount = 0;

      InstanceData iData{};
      for (const auto& [eId, transform, mesh] : view.each()) {
        ecs::Entity entity{eId, activeScene.getEcs()};

        iData.modelMatrix = transform.getGlobal();

        if (entity.hasAllComponents<components::Color>()) {
          const auto& color = entity.getComponents<components::Color>().color;
          iData.color = color;
        } else {
          iData.color = Vector4{1, 1, 1, 1};
        }

        auto material = entity.tryGetComponents<components::Material>();
        PS5_ASSERT(material == nullptr ||
                       material->indices.size() == mesh.subMeshes.size(),
                   "Mesh has ", mesh.subMeshes.size(),
                   " submeshes but material has ", material->indices.size(),
                   " layers.");

        auto animation = entity.tryGetComponents<components::Animation>();

        if (animation != nullptr) {

          SkinJob job{
              .vertexReadIndex = mesh.firstVertex,
              .skinReadIndex = mesh.skinOffset,
              .vertexWriteIndex = firstVertex,
              .jointReadIndex = animation->getCurrentJointDataIndex(),
              .vertexCount = mesh.vertexCount,
          };

          skinJobs.push_back(job);

          maxSkinnedVertexCount =
              std::max(maxSkinnedVertexCount, mesh.vertexCount);

          for (size_t i = 0; i < mesh.subMeshes.size(); ++i) {
            auto& submesh = mesh.subMeshes[i];

            iData.meshIndex = firstMesh++;

            if (material != nullptr) {
              iData.materialIndex = material->indices[i];
            } else {
              iData.materialIndex = ~0u;
            }

            if (animation != nullptr) {
              MeshData out{
                  .minBounds = submesh.minBounds,
                  .indexCount = static_cast<uint32_t>(submesh.count),
                  .maxBounds = submesh.maxBounds,
                  .firstIndex = mesh.firstIndex + submesh.start,
                  .firstVertex = firstVertex,
              };

              skinOutputs.push_back(out);
            }

            instanceData.push_back(iData);
          }

          firstVertex += mesh.vertexCount;
        } else {
          for (size_t i = 0; i < mesh.subMeshes.size(); ++i) {
            auto& submesh = mesh.subMeshes[i];

            iData.meshIndex = submesh.index;

            if (material != nullptr) {
              iData.materialIndex = material->indices[i];
            } else {
              iData.materialIndex = ~0u;
            }

            instanceData.push_back(iData);
          }
        }
      }

      size_t tempMeshDataSize = skinOutputs.size() * sizeof(MeshData);
      size_t requiredMeshDataBufferSize =
          tempMeshDataSize + buffers.meshDataEnd;
      if (buffers.meshData.GetAllocation().size < requiredMeshDataBufferSize) {
        auto newAlloc = MemoryAllocator::Allocate(requiredMeshDataBufferSize,
                                                  sce::Agc::Alignment::kBuffer);
        sce::Agc::Core::BufferSpec meshBufSpec;
        meshBufSpec.initAsRegularBuffer(newAlloc.ptr, sizeof(MeshData),
                                        requiredMeshDataBufferSize /
                                            sizeof(MeshData));
        sce::Agc::Core::Buffer newBuffer;
        sce::Agc::Core::initialize(&newBuffer, &meshBufSpec);
        memcpy(newAlloc.ptr, buffers.meshData.GetAllocation().ptr,
               buffers.meshDataEnd);
        toDealloc[currentSwap].push_back(std::move(buffers.meshData));
        buffers.meshData = AGCBuffer(newBuffer, std::move(newAlloc));
      }
      memcpy(static_cast<MeshData*>(buffers.meshData.GetAllocation().ptr) +
                 buffers.meshDataEnd,
             skinOutputs.data(), skinOutputs.size() * sizeof(MeshData));

      size_t requiredVertexBufferSize =
          firstVertex * sizeof(NCL::Rendering::MeshData::Vertex);
      if (buffers.vertices.GetAllocation().size < requiredVertexBufferSize) {

        auto newAlloc = MemoryAllocator::Allocate(requiredVertexBufferSize,
                                                  sce::Agc::Alignment::kBuffer);
        sce::Agc::Core::BufferSpec vertexBufSpec;
        vertexBufSpec.initAsRegularBuffer(
            newAlloc.ptr, sizeof(NCL::Rendering::MeshData::Vertex),
            requiredVertexBufferSize /
                sizeof(NCL::Rendering::MeshData::Vertex));
        sce::Agc::Core::Buffer newBuffer;
        sce::Agc::Core::initialize(&newBuffer, &vertexBufSpec);
        memcpy(newAlloc.ptr, buffers.vertices.GetAllocation().ptr,
               buffers.vertexEnd);
        toDealloc[currentSwap].push_back(std::move(buffers.vertices));
        buffers.vertices = AGCBuffer(newBuffer, std::move(newAlloc));
      }

      data.instances = instanceData.size();

      data.cameraDataSize =
          cameraData.size() * sizeof(components::Camera::Uniforms);
      data.instanceDataSize = instanceData.size() * sizeof(InstanceData);
      data.pointLightDataSize = pointLightData.size() * sizeof(PointLightData);
      data.shadowMatrixDataSize = shadowMatrices.size() * sizeof(Matrix4);
      size_t skinDataSize = skinJobs.size() * sizeof(SkinJob);

      using A = sce::Agc::Alignment;
      size_t offset = data.cameraDataSize;
      offset = NCL::Maths::align(offset, A::kBuffer);
      data.instanceDataOffset = static_cast<uint32_t>(offset);
      offset += data.instanceDataSize;
      offset = NCL::Maths::align(offset, A::kBuffer);
      data.pointLightDataOffset = static_cast<uint32_t>(offset);
      offset += data.pointLightDataSize;
      offset = NCL::Maths::align(offset, A::kBuffer);
      data.shadowMatrixDataOffset = static_cast<uint32_t>(offset);
      offset += data.shadowMatrixDataSize;
      offset = NCL::Maths::align(offset, A::kBuffer);
      size_t skinDataOffset = offset;
      offset += skinDataSize;

      sce::Agc::Core::Buffer skinBuffer;
      if (f.allocation.size < offset) {
        PS5_TRACE("Resizing frame buffer from ", f.allocation.size, " to ",
                  offset);
        f.allocation.dealloc();
        f.allocation = MemoryAllocator::Allocate<uint8_t>(
            offset, sce::Agc::Alignment::kBuffer);
        sce::Agc::Core::BufferSpec cameraBufSpec;
        sce::Agc::Core::BufferSpec instanceBufSpec;
        sce::Agc::Core::BufferSpec pointLightBufSpec;
        sce::Agc::Core::BufferSpec shadowMatrixBufSpec;
        sce::Agc::Core::BufferSpec skinBufSpec;
        cameraBufSpec.initAsRegularBuffer(f.allocation.ptr,
                                          sizeof(components::Camera::Uniforms),
                                          cameraData.size());
        instanceBufSpec.initAsRegularBuffer(
            f.allocation.ptr + data.instanceDataOffset, sizeof(InstanceData),
            instanceData.size());
        pointLightBufSpec.initAsRegularBuffer(
            f.allocation.ptr + data.pointLightDataOffset,
            sizeof(PointLightData), pointLightData.size());
        shadowMatrixBufSpec.initAsRegularBuffer(
            f.allocation.ptr + data.shadowMatrixDataOffset, sizeof(Matrix4),
            shadowMatrices.size());
        skinBufSpec.initAsRegularBuffer(f.allocation.ptr + skinDataOffset,
                                        sizeof(SkinJob), skinJobs.size());
        SceError error =
            sce::Agc::Core::initialize(&f.cameraBuffer, &cameraBufSpec);
        PS5_ASSERT(error == SCE_OK, "Failed to create camera AGC Buffer.");
        error = sce::Agc::Core::initialize(&f.instanceBuffer, &instanceBufSpec);
        PS5_ASSERT(error == SCE_OK, "Failed to create instance AGC Buffer.");
        error =
            sce::Agc::Core::initialize(&f.pointLightBuffer, &pointLightBufSpec);
        PS5_ASSERT(error == SCE_OK, "Failed to create point light AGC Buffer.");
        error = sce::Agc::Core::initialize(&f.shadowMatrixBuffer,
                                           &shadowMatrixBufSpec);
        PS5_ASSERT(error == SCE_OK,
                   "Failed to create shadow matrix AGC Buffer.");
        error = sce::Agc::Core::initialize(&skinBuffer, &skinBufSpec);
        PS5_ASSERT(error == SCE_OK, "Failed to create skin AGC Buffer.");
      }

      sce::Agc::Core::BufferSpec cameraBufSpec;
      sce::Agc::Core::BufferSpec instanceBufSpec;
      sce::Agc::Core::BufferSpec pointLightBufSpec;
      sce::Agc::Core::BufferSpec shadowMatrixBufSpec;
      sce::Agc::Core::BufferSpec skinBufSpec;

      cameraBufSpec.initAsRegularBuffer(f.allocation.ptr,
                                        sizeof(components::Camera::Uniforms),
                                        cameraData.size());

      instanceBufSpec.initAsRegularBuffer(
          f.allocation.ptr + data.instanceDataOffset, sizeof(InstanceData),
          instanceData.size()); // <-- count reflects THIS frame

      pointLightBufSpec.initAsRegularBuffer(
          f.allocation.ptr + data.pointLightDataOffset, sizeof(PointLightData),
          pointLightData.size());

      shadowMatrixBufSpec.initAsRegularBuffer(
          f.allocation.ptr + data.shadowMatrixDataOffset, sizeof(Matrix4),
          shadowMatrices.size());

      skinBufSpec.initAsRegularBuffer(f.allocation.ptr + skinDataOffset,
                                      sizeof(SkinJob), skinJobs.size());

      sce::Agc::Core::initialize(&f.cameraBuffer, &cameraBufSpec);
      sce::Agc::Core::initialize(&f.instanceBuffer, &instanceBufSpec);
      sce::Agc::Core::initialize(&f.pointLightBuffer, &pointLightBufSpec);
      sce::Agc::Core::initialize(&f.shadowMatrixBuffer, &shadowMatrixBufSpec);
      sce::Agc::Core::initialize(&skinBuffer, &skinBufSpec);

      memcpy(f.allocation.ptr, cameraData.data(),
             cameraData.size() * sizeof(components::Camera::Uniforms));
      memcpy(f.allocation.ptr + data.instanceDataOffset, instanceData.data(),
             instanceData.size() * sizeof(InstanceData));
      memcpy(f.allocation.ptr + data.pointLightDataOffset,
             pointLightData.data(),
             pointLightData.size() * sizeof(PointLightData));
      memcpy(f.allocation.ptr + data.shadowMatrixDataOffset,
             shadowMatrices.data(), shadowMatrices.size() * sizeof(Matrix4));
      memcpy(f.allocation.ptr + skinDataOffset, skinJobs.data(),
             skinJobs.size() * sizeof(SkinJob));

      if (!skinJobs.empty()) {
        frameContext->setCsShader(skinC);
        frameContext->m_bdr.getStage(sce::Agc::ShaderType::kCs)
            .setBuffers(0, 1, buffers.meshData.GetAGCPointer())
            .setBuffers(1, 1, &skinBuffer)
            .setBuffers(2, 1, buffers.vertices.GetAGCPointer())
            .setBuffers(3, 1, buffers.skinData.GetAGCPointer())
            .setBuffers(4, 1, buffers.jointData.GetAGCPointer());

        frameContext->dispatch(maxSkinnedVertexCount / 64 + 1, skinJobs.size(),
                               1);
      }

      return data;
    }

    void AGCRenderer::drawDeferred(const WrittenData& data) {
      auto view = activeScene.view<components::Transform, Rendering::Mesh>();

      frameContext->setShaders(nullptr, basicShaderV, basicShaderF,
                               sce::Agc::UcPrimitiveType::Type::kTriList);

      sce::Agc::CxViewport viewPort;
      sce::Agc::Core::setViewport(&viewPort, SCREENWIDTH, SCREENHEIGHT, 0, 0,
                                  0.0f, 1.0f);
      frameContext->m_sb.setState(viewPort);
      gBuffer.bind(*frameContext);

      sce::Agc::CxDepthStencilControl depthControl;
      depthControl.init()
          .setDepth(sce::Agc::CxDepthStencilControl::Depth::kEnable)
          .setDepthFunction(
              sce::Agc::CxDepthStencilControl::DepthFunction::kLessEqual)
          .setDepthWrite(sce::Agc::CxDepthStencilControl::DepthWrite::kEnable);
      frameContext->m_sb.setState(depthControl);

      sce::Agc::CxPrimitiveSetup prim;
      prim.init()
          .setCullFace(sce::Agc::CxPrimitiveSetup::CullFace::kBack)
          .setFrontFace(sce::Agc::CxPrimitiveSetup::FrontFace::kCw);
      frameContext->m_sb.setState(prim);

      frameContext->m_bdr.getStage(sce::Agc::ShaderType::kPs)
          .setBuffers(0, 1, buffers.textures.GetAGCPointer())
          .setBuffers(1, 1, buffers.materialData.GetAGCPointer())
          .setConstantBuffers(0, 1, &currentFrame().constantBuffer)
          .setSamplers(0, 1, &defaultSampler);

      auto& gs = frameContext->m_bdr.getStage(sce::Agc::ShaderType::kGs);
      gs.setConstantBuffers(0, 1, &currentFrame().constantBuffer)
          .setBuffers(5, 1, &currentFrame().cameraBuffer)
          .setBuffers(6, 1, &currentFrame().shadowMatrixBuffer)
          .setVertexBuffers(0, 1, buffers.vertices.GetAGCPointer())
          .setVertexBuffers(1, 1, &currentFrame().instanceBuffer)
          .setVertexOffset(0)
          .setInstanceOffset(0);

      frameContext->m_dcb.setIndexBuffer(buffers.indices.GetAllocation().ptr);
      frameContext->m_dcb.setIndexCount(buffers.indexEnd / sizeof(uint32_t));

      std::vector<sce::Agc::DrawIndexIndirectArgs> drawArgs{};
      sce::Agc::DrawIndexIndirectArgs arg{};
      arg.m_instanceCount = 1;
      drawArgs.reserve(view.size_hint());
      for (auto [entity, transform, mesh] : view.each()) {
        arg.m_baseVertexLocation = mesh.firstVertex;
        for (auto& submesh : mesh.subMeshes) {
          arg.m_indexCountPerInstance = submesh.count;
          arg.m_startIndexLocation = submesh.start + mesh.firstIndex;
          arg.m_startInstanceLocation = drawArgs.size();
          drawArgs.push_back(arg);
        }
      }

      size_t drawArgsSize =
          drawArgs.size() * sizeof(sce::Agc::DrawIndexIndirectArgs);
      if (currentFrame().drawArgsAllocation.size < drawArgsSize) {
        PS5_TRACE("Resizing draw args buffer from ",
                  currentFrame().drawArgsAllocation.size, " to ", drawArgsSize);
        auto alloc = MemoryAllocator::Allocate<sce::Agc::DrawIndexIndirectArgs>(
            drawArgsSize, sce::Agc::Alignment::kBuffer);
        frameContext->m_dcb.setBaseDrawIndirectArgs(alloc.ptr);
        currentFrame().drawArgsAllocation.dealloc();
        currentFrame().drawArgsAllocation = std::move(alloc);
      }
      memcpy(currentFrame().drawArgsAllocation.ptr, drawArgs.data(),
             drawArgsSize);

      frameContext->m_dcb.setBaseDrawIndirectArgs(
          currentFrame().drawArgsAllocation.ptr);

      frameContext->drawIndexIndirectMulti(
          0, drawArgs.size(), nullptr, sizeof(sce::Agc::DrawIndexIndirectArgs));
    }

    void AGCRenderer::drawShadows(const WrittenData& data) {
      sce::Agc::CxPrimitiveSetup prim;
      prim.init()
          .setCullFace(sce::Agc::CxPrimitiveSetup::CullFace::kFront)
          .setFrontFace(sce::Agc::CxPrimitiveSetup::FrontFace::kCw);

      frameContext->m_sb.setState(prim);
      drawPointLightShadows(data);
    }

    void AGCRenderer::drawPointLightShadows(const WrittenData& data) {}

    void AGCRenderer::drawLights(const WrittenData& data) {
      lightBuffer.bind(*frameContext);

      sce::Agc::CxBlendControl blendControl;
      blendControl.init()
          .setBlend(sce::Agc::CxBlendControl::Blend::kEnable)
          .setColorSourceMultiplier(
              sce::Agc::CxBlendControl::ColorSourceMultiplier::kOne)
          .setColorDestMultiplier(
              sce::Agc::CxBlendControl::ColorDestMultiplier::kOne)
          .setColorBlendFunc(sce::Agc::CxBlendControl::ColorBlendFunc::kAdd);
      frameContext->m_sb.setState(blendControl);

      sce::Agc::CxDepthStencilControl depthControl;
      depthControl.init()
          .setDepth(sce::Agc::CxDepthStencilControl::Depth::kDisable)
          .setDepthWrite(sce::Agc::CxDepthStencilControl::DepthWrite::kDisable);
      frameContext->m_sb.setState(depthControl);

      sce::Agc::CxClipControl clip;
      clip.init().setClipSpace(sce::Agc::CxClipControl::ClipSpace::kDX);
      frameContext->m_sb.setState(clip);

      frameContext->m_dcb.setIndexBuffer(buffers.indices.GetAllocation().ptr);
      uint32_t indexCount = buffers.indexEnd / sizeof(uint32_t);
      frameContext->m_dcb.setIndexCount(indexCount);

      drawPointLights(data);
    }

    void AGCRenderer::drawPointLights(const WrittenData& data) {
      frameContext->setShaders(nullptr, pointLightV, pointLightF,
                               sce::Agc::UcPrimitiveType::Type::kTriList);

      auto& gs = frameContext->m_bdr.getStage(sce::Agc::ShaderType::kGs);
      gs.setConstantBuffers(0, 1, &currentFrame().constantBuffer)
          .setVertexBuffers(0, 1, buffers.vertices.GetAGCPointer())
          .setVertexBuffers(1, 1, &currentFrame().pointLightBuffer)
          .setBuffers(5, 1, &currentFrame().cameraBuffer)
          .setBuffers(6, 1, &currentFrame().shadowMatrixBuffer)
          .setVertexOffset(0)
          .setInstanceOffset(0);

      auto& ps = frameContext->m_bdr.getStage(sce::Agc::ShaderType::kPs);
      ps.setConstantBuffers(0, 1, &currentFrame().constantBuffer)
          .setBuffers(0, 1, buffers.textures.GetAGCPointer())
          .setBuffers(1, 1, buffers.materialData.GetAGCPointer())
          .setBuffers(5, 1, &currentFrame().cameraBuffer)
          .setBuffers(6, 1, &currentFrame().shadowMatrixBuffer)
          .setTextures(0, 1, &gBuffer.albedo.texture)
          .setTextures(1, 1, &gBuffer.normal.texture)
          .setTextures(2, 1, &gBuffer.material.texture)
          .setTextures(3, 1, &gBuffer.depth.texture)
          .setSamplers(0, 1, &defaultSampler);

      uint32_t indexCount = meshes.sphere.subMeshes[0].count;
      uint32_t indexOffset = meshes.sphere.firstIndex;

      auto* arg = static_cast<sce::Agc::DrawIndexIndirectArgs*>(
          frameContext->m_dcb.allocateTopDown(
              sizeof(sce::Agc::DrawIndexIndirectArgs),
              sce::Agc::Alignment::kBuffer));
      arg->m_baseVertexLocation = meshes.sphere.firstVertex;
      arg->m_indexCountPerInstance = indexCount;
      arg->m_startIndexLocation = indexOffset;
      arg->m_instanceCount = data.pointLights.size();
      arg->m_startInstanceLocation = 0;

      frameContext->m_dcb.setBaseDrawIndirectArgs(
          currentFrame().drawArgsAllocation.ptr);

      frameContext->drawIndexIndirect(0);
    }

    void AGCRenderer::combineLights() {
      lightCombineBuffer.bind(*frameContext);

      frameContext->setShaders(nullptr, fullscreenV, lightCombineF,
                               sce::Agc::UcPrimitiveType::Type::kRectList);

      sce::Agc::CxBlendControl blendControl;
      blendControl.init().setBlend(sce::Agc::CxBlendControl::Blend::kDisable);
      frameContext->m_sb.setState(blendControl);

      sce::Agc::CxPrimitiveSetup prim;
      prim.init().setCullFace(sce::Agc::CxPrimitiveSetup::CullFace::kNone);
      frameContext->m_sb.setState(prim);

      auto& gs = frameContext->m_bdr.getStage(sce::Agc::ShaderType::kGs);
      auto& ps = frameContext->m_bdr.getStage(sce::Agc::ShaderType::kPs);

      gs.setConstantBuffers(0, 1, &currentFrame().constantBuffer)
          .setBuffers(5, 1, &currentFrame().cameraBuffer)
          .setBuffers(6, 1, &currentFrame().shadowMatrixBuffer);

      ps.setConstantBuffers(0, 1, &currentFrame().constantBuffer)
          .setTextures(0, 1, &gBuffer.albedo.texture)
          .setTextures(1, 1, &lightBuffer.diffuse.texture)
          .setTextures(2, 1, &lightBuffer.specular.texture)
          .setSamplers(0, 1, &defaultSampler);

      frameContext->drawIndexAuto(3);
    }

    void AGCRenderer::postProcess() {
      frameContext->setShaders(nullptr, fullscreenV, fxaaF,
                               sce::Agc::UcPrimitiveType::Type::kRectList);

      Vector2* res = (Vector2*)frameContext->m_dcb.allocateTopDown(
          {sizeof(Vector2), sce::Agc::Alignment::kBuffer});
      res->x = static_cast<float>(SCREENWIDTH);
      res->y = static_cast<float>(SCREENHEIGHT);

      auto& gs = frameContext->m_bdr.getStage(sce::Agc::ShaderType::kGs);
      auto& ps = frameContext->m_bdr.getStage(sce::Agc::ShaderType::kPs);

      gs.setConstantBuffers(0, 1, &currentFrame().constantBuffer)
          .setBuffers(5, 1, &currentFrame().cameraBuffer)
          .setBuffers(6, 1, &currentFrame().shadowMatrixBuffer);

      ps.setConstantBuffers(0, 1, &currentFrame().constantBuffer)
          .setUserSrtBuffer(res, sizeof(Vector2) / sizeof(uint32_t))
          .setTextures(0, 1, &lightCombineBuffer.target.texture)
          .setSamplers(0, 1, &defaultSampler);

      frameContext->m_dcb.waitUntilSafeForRendering(videoHandle, currentSwap);
      frameContext->m_sb.setState(backBuffers[currentSwap].renderTarget);
      frameContext->m_sb.setState(backBuffers[currentSwap].targetMask);
      sce::Agc::CxViewport vp;
      sce::Agc::Core::setViewport(&vp, SCREENWIDTH, SCREENHEIGHT, 0, 0, 0.f,
                                  1.f);
      frameContext->m_sb.setState(vp);

      frameContext->drawIndexAuto(3);
    }

    void AGCRenderer::createShaders() {
      PS5_TRACE("Loading shaders");
#define MAKE_SHADER(name, embed)                                               \
  {                                                                            \
    auto err = sce::Agc::createShader(&name, embed##_header, embed##_text);    \
    PS5_ASSERT(err == SCE_OK, "Failed to make " #name " shader");              \
  }
      MAKE_SHADER(basicShaderV, BasicShader::gs);
      MAKE_SHADER(basicShaderF, BasicShader::ps);
      MAKE_SHADER(pointLightV, PointLightShader::gs);
      MAKE_SHADER(pointLightF, PointLightShader::ps);
      MAKE_SHADER(lightCombineF, LightCombineShader::ps);

      MAKE_SHADER(fullscreenV, FullscreenShader::gs);
      MAKE_SHADER(blitF, BlitShader::ps);
      MAKE_SHADER(fxaaF, FxaaShader::ps);

      MAKE_SHADER(cullC, CullShader::cs);
      MAKE_SHADER(lightCullC, LightCullShader::cs);
#undef MAKE_SHADER
      PS5_TRACE("Shaders loaded");
    }

    AGCRenderer::AGCRenderer(Window& w, NCL::Scene& scene)
        : RendererBase(w, scene) {
      setupRenderCore();

      windowSize.x = SCREENWIDTH;
      windowSize.y = SCREENHEIGHT;

      createShaders();

      GLTFLoader::SetTextureConstructionFunction(
          [this](const std::string& str) { return LoadTexture(str); });

      auto mkBuf = [](size_t size, size_t stride) {
        auto alloc =
            MemoryAllocator::Allocate(size, sce::Agc::Alignment::kBuffer);
        sce::Agc::Core::BufferSpec bufSpec;
        bufSpec.initAsRegularBuffer(alloc.ptr, stride, size / stride);
        sce::Agc::Core::Buffer buffer;
        SceError error = sce::Agc::Core::initialize(&buffer, &bufSpec);
        PS5_ASSERT(error == SCE_OK, "Failed to create AGC Buffer.");
        return AGCBuffer(buffer, std::move(alloc));
      };

      PS5_TRACE("Setting up buffers");
      constexpr size_t initialVertexCount = 10'000;
      constexpr size_t sizePerVertex = sizeof(NCL::Rendering::MeshData::Vertex);
      constexpr size_t totalVertexBufferSize =
          initialVertexCount * sizePerVertex;
      buffers.vertices = mkBuf(totalVertexBufferSize, sizePerVertex);
      PS5_TRACE("Vertex buffer AGC buffer created");

      constexpr size_t initialSkinDataCount = 500;
      constexpr size_t sizePerSkinData = sizeof(NCL::Rendering::MeshData::Skin);
      constexpr size_t totalSkinDataBufferSize =
          initialSkinDataCount * sizePerSkinData;
      buffers.skinData = mkBuf(totalSkinDataBufferSize, sizePerSkinData);

      constexpr size_t initialIndexCount = 10'000;
      constexpr size_t sizePerIndex = sizeof(unsigned int);
      constexpr size_t totalIndexBufferSize = initialIndexCount * sizePerIndex;
      buffers.indices = mkBuf(totalIndexBufferSize, sizePerIndex);
      PS5_TRACE("Index buffer AGC buffer created");

      constexpr size_t inititalMeshCount = 10;
      constexpr size_t sizePerMesh = sizeof(MeshData);
      constexpr size_t totalMeshBufferSize = inititalMeshCount * sizePerMesh;
      buffers.meshData = mkBuf(totalMeshBufferSize, sizePerMesh);

      constexpr size_t initialJointDataCount = 100;
      constexpr size_t sizePerJointData = sizeof(NCL::Maths::Matrix4);
      constexpr size_t totalJointDataBufferSize =
          initialJointDataCount * sizePerJointData;
      buffers.jointData = mkBuf(totalJointDataBufferSize, sizePerJointData);

      constexpr size_t initialTextureCount = 100;
      constexpr size_t sizePerTexture = sizeof(sce::Agc::Core::Texture);
      constexpr size_t totalTextureBufferSize =
          initialTextureCount * sizePerTexture;
      buffers.textures = mkBuf(totalTextureBufferSize, sizePerTexture);

      constexpr size_t initialMaterialCount = 10;
      constexpr size_t sizePerMaterial = sizeof(MaterialData);
      constexpr size_t totalMaterialBufferSize =
          initialMaterialCount * sizePerMaterial;
      buffers.materialData = mkBuf(totalMaterialBufferSize, sizePerMaterial);

      PS5_TRACE("ImGui Setup");
      IMGUI_CHECKVERSION();
      PS5_TRACE("Initializing ImGui for PS5");
      sce::Agc::ImGui_Impl::initialize(&allocDmem, SWAPCOUNT, 4);
      ImGuiIO& io = ImGui::GetIO();
      io.ConfigFlags |=
          ImGuiConfigFlags_NavEnableGamepad | ImGuiConfigFlags_NoMouse;
      ImGui::StyleColorsDark();

      const float scale = 0.5f;

      ImGui::GetStyle().ScaleAllSizes(scale);

      io.FontGlobalScale = scale;

      PS5_TRACE("ImGui setup complete");

      PS5_DEBUG("AGC Renderer setup complete");
    }

    AGCRenderer::~AGCRenderer() {}

    void AGCRenderer::OnWindowResize(int w, int h) {}

    void AGCRenderer::StartFrame() {
      while (swapLabels[currentSwap].m_value != 1) {
        sceKernelUsleep(1000);
      }
      // If we get to here, the previous frame is defnitely finished, we can now
      // reset the fence.
      swapLabels[currentSwap].m_value = 0;

      for (auto& buf : toDealloc[currentSwap]) {
        buf.GetAllocation().dealloc();
      }
      toDealloc[currentSwap].clear();

      frameContext = &frameContexts[currentSwap];

      frameContext->reset();

      sce::Agc::CxPrimitiveSetup primState;
      primState.init();
      frameContext->m_sb.setState(primState);

      frameContext->m_dcb.setIndexSize(sce::Agc::IndexSize::k32,
                                       sce::Agc::GeCachePolicy::kBypass);

      sce::Agc::CxClipControl cc;
      cc.init().setClipSpace(sce::Agc::CxClipControl::ClipSpace::kDX);
      frameContext->m_sb.setState(cc);

      sce::Agc::CxDepthBoundsRange depthBounds;
      depthBounds.init().setMinValue(0.f).setMaxValue(1.f);
      frameContext->m_sb.setState(depthBounds);

      //// Clear both color and depth targets by just using toolkit functions.

      // GBuffer
      sce::Agc::Toolkit::Result tk0 = sce::Agc::Toolkit::clearRenderTargetCs(
          &frameContext->m_dcb, &gBuffer.albedo.target,
          sce::Agc::Core::Encoder::encode(
              {sce::Agc::Core::TypedFormat::k8_8_8_8UNorm,
               sce::Agc::Core::Swizzle::kRGBA_R4S4},
              {0, 0, 0, 1}));
      sce::Agc::Toolkit::Result tk1 = sce::Agc::Toolkit::clearRenderTargetCs(
          &frameContext->m_dcb, &gBuffer.normal.target,
          sce::Agc::Core::Encoder::encode(
              {sce::Agc::Core::TypedFormat::k16_16_16_16Float,
               sce::Agc::Core::Swizzle::kRGBA_R4S4},
              {0, 0, 0, 1}));
      sce::Agc::Toolkit::Result tk2 = sce::Agc::Toolkit::clearRenderTargetCs(
          &frameContext->m_dcb, &gBuffer.emissiveAo.target,
          sce::Agc::Core::Encoder::encode(
              {sce::Agc::Core::TypedFormat::k8_8_8_8UNorm,
               sce::Agc::Core::Swizzle::kRGBA_R4S4},
              {0, 0, 0, 1}));
      sce::Agc::Toolkit::Result tk3 = sce::Agc::Toolkit::clearRenderTargetCs(
          &frameContext->m_dcb, &gBuffer.material.target,
          sce::Agc::Core::Encoder::encode(
              {sce::Agc::Core::TypedFormat::k8_8UNorm,
               sce::Agc::Core::Swizzle::k00RG_S4},
              {0, 0, 0, 1}));
      sce::Agc::Toolkit::Result tk4 =
          sce::Agc::Toolkit::clearDepthRenderTargetCs(&frameContext->m_dcb,
                                                      &gBuffer.depth.target);

      // Light Buffer
      sce::Agc::Toolkit::Result tk5 = sce::Agc::Toolkit::clearRenderTargetCs(
          &frameContext->m_dcb, &lightBuffer.diffuse.target,
          sce::Agc::Core::Encoder::encode(
              {sce::Agc::Core::TypedFormat::k16_16_16_16Float,
               sce::Agc::Core::Swizzle::kRGBA_R4S4},
              {0, 0, 0, 1}));
      sce::Agc::Toolkit::Result tk6 = sce::Agc::Toolkit::clearRenderTargetCs(
          &frameContext->m_dcb, &lightBuffer.specular.target,
          sce::Agc::Core::Encoder::encode(
              {sce::Agc::Core::TypedFormat::k16_16_16_16Float,
               sce::Agc::Core::Swizzle::kRGBA_R4S4},
              {0, 0, 0, 1}));

      // Light Combine
      sce::Agc::Toolkit::Result tk7 = sce::Agc::Toolkit::clearRenderTargetCs(
          &frameContext->m_dcb, &lightCombineBuffer.target.target,
          sce::Agc::Core::Encoder::encode(
              {sce::Agc::Core::TypedFormat::k16_16_16_16Float,
               sce::Agc::Core::Swizzle::kRGBA_R4S4},
              {0, 0, 0, 1}));

      sce::Agc::Toolkit::Result wat =
          frameContext->resetToolkitChangesAndSyncToGl2(tk0 | tk1 | tk2 | tk3 |
                                                        tk4 | tk5 | tk6 | tk7);

      PS5_ASSERT(wat.m_errorCode == SCE_OK,
                 "Failed to clear targets with toolkit: 0x", std::hex,
                 wat.m_errorCode);
    }

    void AGCRenderer::EndFrame() {
      ImGui::EndFrame();
      SwapBuffers();
    }
  } // namespace PS5
} // namespace NCL
