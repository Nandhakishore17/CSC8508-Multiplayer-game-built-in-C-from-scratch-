#include "OGLRenderer.h"

#include "Debug.h"
#include "OGLShader.h"
#include "components.hpp"
#include "gl/fence.hpp"
#include "gl/structs.hpp"
#include "scene.hpp"

#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_win32.h"

namespace {
  template <typename... Ts> struct overloaded : Ts... {
    using Ts::operator()...;
  };
} // namespace

namespace NCL::Rendering {
  void Renderer::BeginFrame() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
  }

  void Renderer::RenderImGui() {
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
  }

  void Renderer::Render() {
    activeScene.view<components::Transform>().each(
        [](components::Transform& transform) {
          transform.recalculateGlobalTransform();
        });

    auto cameraViewports = writeCameraData();
    size_t instanceCount = writeInstanceData();

    drawDeferred(cameraViewports, instanceCount);

    drawLights(cameraViewports);

    combineLights();

    drawSkybox(cameraViewports);

    postProcess();

#ifndef NDEBUG
    drawDebug();
#endif

    gl::Framebuffer::unbind();
    lightCombineBuffer.fbo.blit(0, 0, 0, windowSize.x, windowSize.y, 0, 0,
                                windowSize.x, windowSize.y, GL_COLOR_BUFFER_BIT,
                                GL_LINEAR);

    RenderImGui();
    ::SwapBuffers(deviceContext);
  }

  std::vector<Renderer::CameraData> Renderer::writeCameraData() {
    std::vector<components::Camera::Uniforms> cameraUniforms;
    std::vector<CameraData> cameraViewports;

    for (auto [entity, transform, camera] :
         activeScene
             .view<components::Transform, components::PerspectiveCameraZO>()
             .each()) {
      Matrix4 invView = transform.getGlobal();
      Matrix4 view = Matrix::Inverse(invView);

      camera.recalculateProjectionMatrix();
      const Matrix4& projection = camera.getProjectionMatrix();
      Matrix4 invProjection = Matrix::Inverse(projection);

      Matrix4 viewProjection = projection * view;
      Matrix4 invViewProjection = invView * invProjection;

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
            static_cast<int32_t>(
                std::round(toPixel(size.x, static_cast<float>(windowSize.x)))),
            static_cast<int32_t>(
                std::round(toPixel(size.y, static_cast<float>(windowSize.y)))));
      };

      auto offset = toPixels(camera.getViewport().offset);
      auto size = toPixels(camera.getViewport().size);

      cameraViewports.push_back(CameraData{
          .offset = offset,
          .size = size,
          .skybox = std::bit_cast<OGLTexture*>(camera.getSkybox().get()),
      });

      cameraUniforms.push_back(components::Camera::Uniforms{
          .projectionMatrix = projection,
          .viewMatrix = view,
          .viewProjectionMatrix = viewProjection,
          .invProjectionMatrix = invProjection,
          .invViewMatrix = invView,
          .invViewProjectionMatrix = invViewProjection,
          .resolution =
              Vector2(static_cast<float>(size.x), static_cast<float>(size.y)),
      });
    }

    auto requiredCameraBufferSize = cameraUniforms.size() * sizePerCamera;
    if (buffers.cameraUniforms.size() < requiredCameraBufferSize) {
      buffers.cameraUniforms.reallocate(requiredCameraBufferSize);
      buffers.cameraUniformsMapping = buffers.cameraUniforms.map(
          gl::Buffer::Mapping::WRITE | gl::Buffer::Mapping::PERSISTENT |
          gl::Buffer::Mapping::FLUSH_EXPLICIT);
    }

    for (size_t i = 0; i < cameraUniforms.size(); ++i) {
      buffers.cameraUniformsMapping.write(&cameraUniforms[i],
                                          sizeof(components::Camera::Uniforms),
                                          i * sizePerCamera);
    }
    buffers.cameraUniforms.flush(requiredCameraBufferSize);

    glMemoryBarrier(GL_CLIENT_MAPPED_BUFFER_BARRIER_BIT);

    return cameraViewports;
  }

  size_t Renderer::writeInstanceData() {
    auto view = activeScene.view<components::Transform, Mesh>();

    std::vector<InstanceData> instanceData;
    instanceData.reserve(view.size_hint());

    InstanceData data{};

    for (const auto& [eId, transform, mesh] : view.each()) {
      ecs::Entity entity{eId, activeScene.getEcs()};

      data.modelMatrix = transform.getGlobal();

      if (entity.hasAllComponents<components::Color>()) {
        const auto& color = entity.getComponents<components::Color>().color;
        data.color = color;
      } else {
        data.color = Vector4{1.0f, 1.0f, 1.0f, 1.0f};
      }

      auto material = entity.tryGetComponents<components::Material>();
      OGL_ASSERT(material == nullptr ||
                     material->indices.size() == mesh.subMeshes.size(),
                 "Mesh has {} submeshes but material has {} layers",
                 mesh.subMeshes.size(),
                 material != nullptr ? material->indices.size() : 0);

      for (size_t i = 0; i < mesh.subMeshes.size(); ++i) {
        auto& submesh = mesh.subMeshes[i];
        OGL_TRACE("Drawing submesh (start={}, count={})", submesh.start,
                  submesh.count);

        data.meshIndex = submesh.index;

        if (material != nullptr) {
          data.materialIndex = material->indices[i];
        } else {
          data.materialIndex = ~0u;
        }

        instanceData.push_back(data);
      }
    }

    if (instanceData.empty())
      return 0;

    auto instanceDataSize = instanceData.size() * sizeof(InstanceData);

    if (buffers.instanceData.size() < instanceDataSize) {
      buffers.instanceData.reallocate(instanceDataSize);
      buffers.instanceDataMapping = buffers.instanceData.map(
          gl::Buffer::Mapping::WRITE | gl::Buffer::Mapping::PERSISTENT |
          gl::Buffer::Mapping::FLUSH_EXPLICIT);
      meshVao.bindVertexBuffer(1, buffers.instanceData.id(), 0,
                               sizeof(InstanceData));
    }

    buffers.instanceDataMapping.write(instanceData.data(), instanceDataSize);
    buffers.instanceData.flush(instanceDataSize);

    glMemoryBarrier(GL_CLIENT_MAPPED_BUFFER_BARRIER_BIT);

    return instanceData.size();
  }

  void Renderer::cullMeshes(Stage, uint32_t instanceCount) {
    cullComputeShader.bind();
    OGLShader::setActiveProgram(cullComputeShader.id());

    size_t drawDataSize =
        instanceCount * sizeof(gl::DrawElementsIndirectCommand);
    if (buffers.indirectDraw.size() < drawDataSize) {
      buffers.indirectDraw.reallocate(drawDataSize);
    }

    buffers.instanceData.bindBase(gl::Buffer::StorageTarget::STORAGE, 0);
    buffers.meshData.bindBase(gl::Buffer::StorageTarget::STORAGE, 1);
    buffers.indirectDraw.bindBase(gl::Buffer::StorageTarget::STORAGE, 2);

    cullComputeShader.dispatchCompute(instanceCount, 1, 1);

    glMemoryBarrier(GL_COMMAND_BARRIER_BIT);
  }

  void Renderer::drawDeferred(std::vector<CameraData>& cameraViewports,
                              size_t instanceCount) {
    constexpr std::array<float, 4> clearColor = {0.0f, 0.0f, 0.0f, 1.0f};
    constexpr std::array<float, 3> clearNormal = {0.0f, 0.0f, 0.0f};
    constexpr std::array<float, 4> clearEmissionAo = {0.0f, 0.0f, 0.0f, 1.0f};
    constexpr std::array<float, 4> clearMetallicRoughness = {0.0f, 0.0f, 0.0f,
                                                             1.0f};
    constexpr float clearDepth = 1.0f;
    gBuffer.fbo.clear(GL_COLOR, 0, clearColor.data());
    gBuffer.fbo.clear(GL_COLOR, 1, clearNormal.data());
    gBuffer.fbo.clear(GL_COLOR, 2, clearEmissionAo.data());
    gBuffer.fbo.clear(GL_COLOR, 3, clearMetallicRoughness.data());
    gBuffer.fbo.clear(GL_DEPTH, 0, &clearDepth);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    if (instanceCount == 0) {
      return;
    }

    gBuffer.fbo.bind();

    meshVao.bind();
    buffers.instanceData.bindBase(gl::Buffer::StorageTarget::STORAGE, 0);
    buffers.textures.bindBase(gl::Buffer::StorageTarget::STORAGE, 1);
    buffers.materials.bindBase(gl::Buffer::StorageTarget::STORAGE, 2);
    buffers.indirectDraw.bind(gl::Buffer::BasicTarget::DRAW_INDIRECT);

    for (size_t i = 0; i < cameraViewports.size(); ++i) {
      buffers.cameraUniforms.bindRange(gl::Buffer::StorageTarget::UNIFORM, 0,
                                       i * sizePerCamera,
                                       sizeof(components::Camera::Uniforms));

      cullMeshes(Stage::Deferred, instanceCount);

      defaultShader->bind();
      buffers.cameraUniforms.bindRange(gl::Buffer::StorageTarget::UNIFORM, 0,
                                       i * sizePerCamera,
                                       sizeof(components::Camera::Uniforms));
      buffers.instanceData.bindBase(gl::Buffer::StorageTarget::STORAGE, 0);
      buffers.textures.bindBase(gl::Buffer::StorageTarget::STORAGE, 1);
      buffers.materials.bindBase(gl::Buffer::StorageTarget::STORAGE, 2);

      auto& viewport = cameraViewports[i];
      glViewport(viewport.offset.x, viewport.offset.y, viewport.size.x,
                 viewport.size.y);
      glScissor(viewport.offset.x, viewport.offset.y, viewport.size.x,
                viewport.size.y);

      glMultiDrawElementsIndirect(GL_TRIANGLES, GL_UNSIGNED_INT, nullptr,
                                  static_cast<GLsizei>(instanceCount), 0);
    }
  }

  void Renderer::drawLights(std::vector<CameraData>& cameraViewports) {
    drawPointLights(cameraViewports);
  }

  void Renderer::drawPointLights(std::vector<CameraData>& cameraViewports) {
    gBuffer.albedo.bind(0);
    gBuffer.normal.bind(1);
    gBuffer.emissionAo.bind(2);
    gBuffer.metallicRoughness.bind(3);
    gBuffer.depth.bind(4);

    auto view =
        activeScene.view<components::Transform, components::PointLight>();

    std::vector<PointLightData> pointLights{};
    pointLights.reserve(view.size_hint());

    for (const auto& [eId, transform, pointLight] : view.each()) {
      auto& globalTransform = transform.getGlobal();
      auto posCol = globalTransform.GetColumn(3);

      PointLightData data{
          .position = {posCol.x, posCol.y, posCol.z},
          .radius = pointLight.radius,
          .color = pointLight.color,
          .intensity = pointLight.intensity,
      };

      pointLights.push_back(data);
    }

    if (pointLights.empty()) {
      return;
    }

    size_t pointLightDataSize = pointLights.size() * sizeof(PointLightData);
    if (buffers.pointLights.size() < pointLightDataSize) {
      buffers.pointLights.reallocate(pointLightDataSize);
    }

    gl::Buffer stagingBuffer{static_cast<GLuint>(pointLightDataSize),
                             pointLights.data()};

    stagingBuffer.copyTo(buffers.pointLights, 0, 0, stagingBuffer.size());

    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

    meshVao.bind();
    lightBuffer.fbo.bind();
    constexpr std::array<float, 4> clearColor = {0.0f, 0.0f, 0.0f, 1.0f};
    lightBuffer.fbo.clear(GL_COLOR, 0, clearColor.data());
    lightBuffer.fbo.clear(GL_COLOR, 1, clearColor.data());
    buffers.pointLights.bindBase(gl::Buffer::StorageTarget::STORAGE, 0);
    buffers.textures.bindBase(gl::Buffer::StorageTarget::STORAGE, 1);
    pointLightShader->bind();

    auto& submesh = meshes.sphere.subMeshes[0];
    uintptr_t indexOffset = submesh.start + meshes.sphere.firstIndex;
    indexOffset *= sizeof(unsigned int);

    glDisable(GL_DEPTH_TEST);
    glCullFace(GL_FRONT);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);

    for (size_t i = 0; i < cameraViewports.size(); ++i) {
      buffers.cameraUniforms.bindRange(gl::Buffer::StorageTarget::UNIFORM, 0,
                                       i * sizePerCamera,
                                       sizeof(components::Camera::Uniforms));

      auto& viewport = cameraViewports[i];
      glViewport(viewport.offset.x, viewport.offset.y, viewport.size.x,
                 viewport.size.y);
      glScissor(viewport.offset.x, viewport.offset.y, viewport.size.x,
                viewport.size.y);

      glDrawElementsInstancedBaseVertex(
          GL_TRIANGLES, meshes.sphere.subMeshes[0].count, GL_UNSIGNED_INT,
          std::bit_cast<void*>(indexOffset),
          static_cast<GLsizei>(pointLights.size()), meshes.sphere.firstVertex);
    }
  }

  void Renderer::combineLights() {
    lightCombineBuffer.fbo.bind();
    constexpr std::array<float, 4> clearColor = {0.0f, 0.0f, 0.0f, 1.0f};
    lightCombineBuffer.fbo.clear(GL_COLOR, 0, clearColor.data());
    lightCombineShader->bind();
    blankVao.bind();

    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);

    lightBuffer.diffuse.bind(5);
    lightBuffer.specular.bind(6);

    glDrawArrays(GL_TRIANGLES, 0, 3);
  }

  void Renderer::drawSkybox(const std::vector<CameraData>& cameraViewports) {
    skyboxShader->bind();
    blankVao.bind();

    for (size_t i = 0; i < cameraViewports.size(); ++i) {
      buffers.cameraUniforms.bindRange(gl::Buffer::StorageTarget::UNIFORM, 0,
                                       i * sizePerCamera,
                                       sizeof(components::Camera::Uniforms));
      if (!cameraViewports[i].skybox)
        continue;

      cameraViewports[i].skybox->bind(7);

      auto& viewport = cameraViewports[i];
      glViewport(viewport.offset.x, viewport.offset.y, viewport.size.x,
                 viewport.size.y);
      glScissor(viewport.offset.x, viewport.offset.y, viewport.size.x,
                viewport.size.y);

      glDrawArrays(GL_TRIANGLES, 0, 3);
    }
  }

  void Renderer::postProcess() {}

#ifndef NDEBUG
  void Renderer::drawDebug() {
    auto& lines = Debug::GetDebugLines();
    if (lines.empty())
      return;

    if (debugLines.size() < sizeof(DebugLine) * lines.size() * 2) {
      debugLines.reallocate(sizeof(DebugLine) * lines.size() * 2);
      debugLineMapping = debugLines.map(gl::Buffer::Mapping::WRITE |
                                        gl::Buffer::Mapping::PERSISTENT |
                                        gl::Buffer::Mapping::COHERENT);
      debugLineVao.bindVertexBuffer(0, debugLines.id(), 0, sizeof(DebugLine));
    }
    DebugLine* mapping = debugLineMapping.as<DebugLine>();
    for (const auto& line : lines) {
      mapping->position = line.start;
      mapping->color = line.colourA;
      ++mapping;
      mapping->position = line.end;
      mapping->color = line.colourB;
    }
    glMemoryBarrier(GL_CLIENT_MAPPED_BUFFER_BARRIER_BIT);
    debugLineVao.bind();
    debugLineShader->bind();

    for (size_t i = 0; i < debugLines.size() / sizeof(DebugLine); i += 2) {
      glDrawArrays(GL_LINES, static_cast<GLint>(i), 2);
    }
  }
#endif
} // namespace NCL::Rendering
