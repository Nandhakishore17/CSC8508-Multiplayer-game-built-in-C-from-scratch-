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

#include "../Assets/Shaders/glsl/bindings.h"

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
      [](components::Transform &transform) {
        transform.resetFrameFlags();
      });

  activeScene.view<components::Transform>().each(
      [](components::Transform &transform) {
        transform.recalculateGlobalTransform();
      });

  buffers.textures.bindBase(gl::Buffer::StorageTarget::STORAGE,
                            TEXTURE_BIND_POINT);
  buffers.meshData.bindBase(gl::Buffer::StorageTarget::STORAGE,
                            MESH_DATA_BIND_POINT);
  buffers.materials.bindBase(gl::Buffer::StorageTarget::STORAGE,
                             MATERIAL_BIND_POINT);

  auto data = writeFrameData();

  drawDeferred(data);

  drawShadows(data);

  drawLights(data);

  combineLights();

  drawSkybox(data);

  postProcess();

#ifndef NDEBUG
  drawDebug();
#endif

    RenderImGui();
    ::SwapBuffers(deviceContext);
  }

  auto pointLightView =
      activeScene.view<components::Transform, components::PointLight>();

  std::vector<Matrix4> shadowMatrices{};
  shadowMatrices.reserve(pointLightView.size_hint() * 6);
  std::vector<PointLightData> pointLights{};
  pointLights.reserve(pointLightView.size_hint());
  data.pointLights.reserve(pointLightView.size_hint());

  uint32_t shadowMatrixIndex = 0;
  for (const auto &[eId, transform, pointLight] : pointLightView.each()) {
    auto &globalTransform = transform.getGlobal();
    auto posCol = globalTransform.GetColumn(3);

    PointLightData plData{
        .position = {posCol.x, posCol.y, posCol.z},
        .radius = pointLight.radius,
        .color = pointLight.color * pointLight.intensity,
        .shadowMatrixIndex = shadowMatrixIndex,
    };
    shadowMatrixIndex += 6;

    Vector3 position = plData.position;

    constexpr std::array<Vector3, 6> directions = {
        Vector3{1.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}, {0.0, 1.0, 0.0},
        {0.0, -1.0, 0.0},          {0.0, 0.0, 1.0},     {0.0, 0.0, -1.0},
    };

    Matrix4 projection =
        Matrix::PerspectiveLH_ZO(.1f, pointLight.radius, 1.f, 90.f);

    for (size_t i = 0; i < directions.size(); ++i) {
      auto &dir = directions[i];
      Matrix4 view = Matrix::View(position, position + dir,
                                  i == 2 || i == 3 ? Vector3{0.0, 0.0, -1.0}
                                                   : Vector3{0.0f, 1.0f, 0.0f});

      Matrix4 viewProjection = projection * view;

      shadowMatrices.push_back(viewProjection);
    }

    data.pointLights.push_back(eId);

    if (!shadowMaps.contains(eId)) {
      CubeMapFbo shadowMap{};
      shadowMap.cubemap.init();
      shadowMap.cubemap.storage(1, GL_DEPTH_COMPONENT24,
                                {SHADOW_MAP_SIZE, SHADOW_MAP_SIZE});
      shadowMap.cubemap.setParameter(GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      shadowMap.cubemap.setParameter(GL_TEXTURE_MAG_FILTER, GL_LINEAR);

      shadowMap.fbo.init();
      shadowMap.fbo.attachTexture(GL_DEPTH_ATTACHMENT, shadowMap.cubemap);
      shadowMap.fbo.readBuffer(GL_NONE);
      shadowMap.fbo.drawBuffers(GL_NONE);

      shadowMap.cubemap.createHandle().use();
      gl::RawTextureHandle handle = shadowMap.cubemap.rawHandle();

      Vector3 position = plData.position;

      constexpr std::array<Vector3, 6> directions = {
          Vector3{1.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}, {0.0, 1.0, 0.0},
          {0.0, -1.0, 0.0},          {0.0, 0.0, 1.0},     {0.0, 0.0, -1.0},
      };

      Matrix4 projection =
          Matrix::PerspectiveLH_ZO(.1f, pointLight.radius, 1.f, 90.f);

      for (size_t i = 0; i < directions.size(); ++i) {
        auto& dir = directions[i];
        Matrix4 view =
            Matrix::View(position, position + dir,
                         i == 2 || i == 3 ? Vector3{0.0, 0.0, -1.0}
                                          : Vector3{0.0f, -1.0f, 0.0f});

        Matrix4 viewProjection = projection * view;

        shadowMatrices.push_back(viewProjection);
      }

      gl::Buffer stagingBuffer(sizeof(handle), &handle);
      stagingBuffer.copyTo(buffers.textures, 0, buffers.textureEnd,
                           sizeof(handle));

      shadowMap.index = nextTextureIndex++;
      OGL_DEBUG("Created shadow map for point light with index {}, handle {}",
                shadowMap.index, handle);
      buffers.textureEnd += sizeof(handle);

      shadowMaps[eId] = std::move(shadowMap);
    }

    plData.shadowMapIndex = shadowMaps[eId].index;

    pointLights.push_back(plData);
  }

  data.cameraDataSize =
      cameraUniforms.size() * sizeof(components::Camera::Uniforms);

  data.pointLightDataSize = pointLights.size() * sizeof(PointLightData);

  data.instanceDataOffset = gl::Buffer::roundToAlignment(
      data.cameraDataSize, gl::UNIFORM_BUFFER_OFFSET_ALIGNMENT);

  auto view = activeScene.view<components::Transform, Mesh>();

  std::vector<InstanceData> instanceData;
  instanceData.reserve(view.size_hint());

  InstanceData iData{};

  for (const auto &[eId, transform, mesh] : view.each()) {
    ecs::Entity entity{eId, activeScene.getEcs()};

    iData.modelMatrix = transform.getGlobal();

    if (entity.hasAllComponents<components::Color>()) {
      const auto &color = entity.getComponents<components::Color>().color;
      iData.color = color;
    } else {
      iData.color = Vector4{1.0f, 1.0f, 1.0f, 1.0f};
    }

    auto material = entity.tryGetComponents<components::Material>();
    OGL_ASSERT(material == nullptr ||
                   material->indices.size() == mesh.subMeshes.size(),
               "Mesh has {} submeshes but material has {} layers",
               mesh.subMeshes.size(),
               material != nullptr ? material->indices.size() : 0);

    for (size_t i = 0; i < mesh.subMeshes.size(); ++i) {
      auto &submesh = mesh.subMeshes[i];
      OGL_TRACE("Drawing submesh (start={}, count={})", submesh.start,
                submesh.count);

      iData.meshIndex = submesh.index;

      if (material != nullptr) {
        iData.materialIndex = material->indices[i];
      } else {
        iData.materialIndex = ~0u;
      }

      instanceData.push_back(iData);
    }

    data.instances = instanceData.size();
    data.instanceDataSize = instanceData.size() * sizeof(InstanceData);
    data.pointLightDataOffset = gl::Buffer::roundToAlignment(
        data.instanceDataOffset + data.instanceDataSize,
        gl::UNIFORM_BUFFER_OFFSET_ALIGNMENT);

    data.shadowMatrices = shadowMatrices.size();
    data.shadowMatrixDataSize = shadowMatrices.size() * sizeof(Matrix4);
    data.shadowMatrixDataOffset = gl::Buffer::roundToAlignment(
        data.pointLightDataOffset + data.pointLightDataSize,
        gl::UNIFORM_BUFFER_OFFSET_ALIGNMENT);

    uint32_t totalDataSize =
        data.shadowMatrixDataSize + data.shadowMatrixDataOffset;

    if (buffers.frameData.size() < totalDataSize) {
      buffers.frameData.reallocate(totalDataSize);
    }

    const gl::Mapping& frameDataPtr = buffers.frameData.getMapping().value();
    components::Camera::Uniforms* cameraMapping =
        frameDataPtr.as<components::Camera::Uniforms>();
    InstanceData* instanceMapping =
        frameDataPtr.as<InstanceData>(data.instanceDataOffset);
    PointLightData* pointLightMapping =
        frameDataPtr.as<PointLightData>(data.pointLightDataOffset);
    Matrix4* shadowMatrixMapping =
        frameDataPtr.as<Matrix4>(data.shadowMatrixDataOffset);

    memcpy(cameraMapping, cameraUniforms.data(), data.cameraDataSize);
    memcpy(instanceMapping, instanceData.data(), data.instanceDataSize);
    memcpy(pointLightMapping, pointLights.data(), data.pointLightDataSize);
    memcpy(shadowMatrixMapping, shadowMatrices.data(),
           data.shadowMatrixDataSize);

    buffers.frameData.flush(buffers.frameData.size());

    glMemoryBarrier(GL_CLIENT_MAPPED_BUFFER_BARRIER_BIT);

    if (!cameraUniforms.empty()) {
      buffers.frameData.bindRange(gl::Buffer::StorageTarget::STORAGE,
                                  CAMERA_BIND_POINT, 0, data.cameraDataSize);
    }
    if (data.instances > 0) {
      buffers.frameData.bindRange(gl::Buffer::StorageTarget::STORAGE,
                                  INSTANCE_BIND_POINT, data.instanceDataOffset,
                                  data.instanceDataOffset);
    }
    if (!data.pointLights.empty()) {
      buffers.frameData.bindRange(
          gl::Buffer::StorageTarget::STORAGE, POINT_LIGHT_BIND_POINT,
          data.pointLightDataOffset, data.pointLightDataSize);
    }
    if (!shadowMatrices.empty()) {
      buffers.frameData.bindRange(
          gl::Buffer::StorageTarget::STORAGE, SHADOW_MATRIX_BIND_POINT,
          data.shadowMatrixDataOffset, data.shadowMatrixDataSize);
    }

    meshVao.bindVertexBuffer(1, buffers.frameData.id(), data.instanceDataOffset,
                             sizeof(InstanceData));

    uint32_t drawCommandCount = cameraUniforms.size() * data.instances;
    drawCommandCount += data.pointLights.size() * data.instances;
    uint32_t drawCommandBufferSize =
        drawCommandCount * sizeof(gl::DrawElementsIndirectCommand);

    if (buffers.indirectDraw.size() < drawCommandBufferSize) {
      buffers.indirectDraw.reallocate(drawCommandBufferSize);
    }

    buffers.indirectDraw.bindBase(gl::Buffer::StorageTarget::STORAGE,
                                  INDIRECT_DRAW_BIND_POINT);

    cullComputeShader.bind();
    OGLShader::setActiveProgram(cullComputeShader.id());

    glUniform1ui(1, data.instances);
    glUniform1ui(2, data.cameras.size());

    cullComputeShader.dispatchCompute(data.cameras.size() / 10 + 1,
                                      data.instances / 64 + 1, 1);

    pointLightCullShader.bind();
    OGLShader::setActiveProgram(pointLightCullShader.id());

    glUniform1ui(0, data.pointLights.size());
    glUniform1ui(1, data.instances);
    glUniform1ui(2, data.cameras.size() * data.instances);

    pointLightCullShader.dispatchCompute(data.pointLights.size() / 10 + 1,
                                         data.instances / 64 + 1, 1);

    cullComputeShader.dispatchCompute(cameraUniforms.size() / 10 + 1,
                                      data.instances / 64 + 1, 1);
    glMemoryBarrier(GL_COMMAND_BARRIER_BIT);
    buffers.indirectDraw.bind(gl::Buffer::BasicTarget::DRAW_INDIRECT);

    return data;
  }

  data.instances = instanceData.size();
  data.instanceDataSize = instanceData.size() * sizeof(InstanceData);
  data.pointLightDataOffset = gl::Buffer::roundToAlignment(
      data.instanceDataOffset + data.instanceDataSize,
      gl::UNIFORM_BUFFER_OFFSET_ALIGNMENT);

  data.shadowMatrices = shadowMatrices.size();
  data.shadowMatrixDataSize = shadowMatrices.size() * sizeof(Matrix4);
  data.shadowMatrixDataOffset = gl::Buffer::roundToAlignment(
      data.pointLightDataOffset + data.pointLightDataSize,
      gl::UNIFORM_BUFFER_OFFSET_ALIGNMENT);

  uint32_t totalDataSize =
      data.shadowMatrixDataSize + data.shadowMatrixDataOffset;

  if (buffers.frameData.size() < totalDataSize) {
    buffers.frameData.reallocate(totalDataSize);
  }

  const gl::Mapping &frameDataPtr = buffers.frameData.getMapping().value();
  components::Camera::Uniforms *cameraMapping =
      frameDataPtr.as<components::Camera::Uniforms>();
  InstanceData *instanceMapping =
      frameDataPtr.as<InstanceData>(data.instanceDataOffset);
  PointLightData *pointLightMapping =
      frameDataPtr.as<PointLightData>(data.pointLightDataOffset);
  Matrix4 *shadowMatrixMapping =
      frameDataPtr.as<Matrix4>(data.shadowMatrixDataOffset);

  memcpy(cameraMapping, cameraUniforms.data(), data.cameraDataSize);
  memcpy(instanceMapping, instanceData.data(), data.instanceDataSize);
  memcpy(pointLightMapping, pointLights.data(), data.pointLightDataSize);
  memcpy(shadowMatrixMapping, shadowMatrices.data(), data.shadowMatrixDataSize);

  buffers.frameData.flush(buffers.frameData.size());

  glMemoryBarrier(GL_CLIENT_MAPPED_BUFFER_BARRIER_BIT);

  if (!cameraUniforms.empty()) {
    buffers.frameData.bindRange(gl::Buffer::StorageTarget::STORAGE,
                                CAMERA_BIND_POINT, 0, data.cameraDataSize);
  }
  if (data.instances > 0) {
    buffers.frameData.bindRange(gl::Buffer::StorageTarget::STORAGE,
                                INSTANCE_BIND_POINT, data.instanceDataOffset,
                                data.instanceDataSize);
  }
  if (!data.pointLights.empty()) {
    buffers.frameData.bindRange(
        gl::Buffer::StorageTarget::STORAGE, POINT_LIGHT_BIND_POINT,
        data.pointLightDataOffset, data.pointLightDataSize);
  }
  if (!shadowMatrices.empty()) {
    buffers.frameData.bindRange(
        gl::Buffer::StorageTarget::STORAGE, SHADOW_MATRIX_BIND_POINT,
        data.shadowMatrixDataOffset, data.shadowMatrixDataSize);
  }

  meshVao.bindVertexBuffer(1, buffers.frameData.id(), data.instanceDataOffset,
                           sizeof(InstanceData));

  uint32_t drawCommandCount = cameraUniforms.size() * data.instances;
  drawCommandCount += data.pointLights.size() * data.instances;
  uint32_t drawCommandBufferSize =
      drawCommandCount * sizeof(gl::DrawElementsIndirectCommand);

  if (buffers.indirectDraw.size() < drawCommandBufferSize) {
    buffers.indirectDraw.reallocate(drawCommandBufferSize);
  }

  buffers.indirectDraw.bindBase(gl::Buffer::StorageTarget::STORAGE,
                                INDIRECT_DRAW_BIND_POINT);

  cullComputeShader.bind();
  OGLShader::setActiveProgram(cullComputeShader.id());

  glUniform1ui(1, data.instances);
  glUniform1ui(2, data.cameras.size());

  cullComputeShader.dispatchCompute(data.cameras.size() / 10 + 1,
                                    data.instances / 64 + 1, 1);

  pointLightCullShader.bind();
  OGLShader::setActiveProgram(pointLightCullShader.id());

  glUniform1ui(0, data.pointLights.size());
  glUniform1ui(1, data.instances);
  glUniform1ui(2, data.cameras.size() * data.instances);

  pointLightCullShader.dispatchCompute(data.pointLights.size() / 10 + 1,
                                       data.instances / 64 + 1, 1);

  glMemoryBarrier(GL_COMMAND_BARRIER_BIT);
  buffers.indirectDraw.bind(gl::Buffer::BasicTarget::DRAW_INDIRECT);

  return data;
}

void Renderer::drawDeferred(const WrittenData &data) {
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

  if (data.instances == 0) {
    return;
  }

  if (data.cameras.empty()) {
    return;
  }

  gBuffer.fbo.bind();

  meshVao.bind();

  defaultShader->bind();

  size_t indirectDrawStride =
      data.instances * sizeof(gl::DrawElementsIndirectCommand);

  size_t indirectDrawOffset = 0;
  for (size_t i = 0; i < data.cameras.size(); ++i) {
    // Set camera index
    glUniform1ui(0, i);

    auto &viewport = data.cameras[i];
    glViewport(viewport.offset.x, viewport.offset.y, viewport.size.x,
               viewport.size.y);
    glScissor(viewport.offset.x, viewport.offset.y, viewport.size.x,
              viewport.size.y);

    glMultiDrawElementsIndirect(GL_TRIANGLES, GL_UNSIGNED_INT,
                                (void *)indirectDrawOffset,
                                static_cast<GLsizei>(data.instances), 0);
    indirectDrawOffset += indirectDrawStride;
  }

  gBuffer.albedo.bind(ALBEDO_BIND_POINT);
  gBuffer.normal.bind(NORMAL_BIND_POINT);
  gBuffer.emissionAo.bind(EMISSION_AO_BIND_POINT);
  gBuffer.metallicRoughness.bind(METALLIC_ROUGHNESS_BIND_POINT);
  gBuffer.depth.bind(DEPTH_BIND_POINT);
}

void Renderer::drawShadows(const WrittenData &data) {
  drawPointLightShadows(data);
}

void Renderer::drawPointLightShadows(const WrittenData &data) {
  if (data.pointLights.empty()) {
    return;
  }
  glCullFace(GL_FRONT);

  pointLightShadowShader->bind();
  size_t offsetPerLight =
      data.instances * sizeof(gl::DrawElementsIndirectCommand);
  size_t cameraOffset = data.cameras.size() * offsetPerLight;
  glViewport(0, 0, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE);
  glScissor(0, 0, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE);
  for (size_t i = 0; i < data.pointLights.size(); ++i) {
    size_t offset = cameraOffset + i * offsetPerLight;
    auto &sm = shadowMaps[data.pointLights[i]];
    sm.fbo.bind();
    constexpr float clearDepth = 1.0f;
    sm.fbo.clear(GL_DEPTH, 0, &clearDepth);
    glUniform1ui(1, i);

    glMultiDrawElementsIndirect(GL_TRIANGLES, GL_UNSIGNED_INT, (void *)offset,
                                static_cast<GLsizei>(data.instances), 0);
  }

  glMemoryBarrier(GL_ALL_BARRIER_BITS);
}

void Renderer::drawLights(const WrittenData &data) {
  lightBuffer.fbo.bind();
  constexpr std::array<float, 4> clearColor = {0.0f, 0.0f, 0.0f, 1.0f};
  lightBuffer.fbo.clear(GL_COLOR, 0, clearColor.data());
  lightBuffer.fbo.clear(GL_COLOR, 1, clearColor.data());
  drawPointLights(data);
}

void Renderer::drawPointLights(const WrittenData &data) {
  if (data.pointLights.empty()) {
    return;
  }
  auto view = activeScene.view<components::Transform, components::PointLight>();

  pointLightShader->bind();

  auto &submesh = meshes.sphere.subMeshes[0];
  uintptr_t indexOffset = submesh.start + meshes.sphere.firstIndex;
  indexOffset *= sizeof(unsigned int);

  glDisable(GL_DEPTH_TEST);
  glCullFace(GL_FRONT);
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE);

  for (size_t i = 0; i < data.cameras.size(); ++i) {
    glUniform1ui(0, i);
    auto &viewport = data.cameras[i];
    glViewport(viewport.offset.x, viewport.offset.y, viewport.size.x,
               viewport.size.y);
    glScissor(viewport.offset.x, viewport.offset.y, viewport.size.x,
              viewport.size.y);

    glDrawElementsInstancedBaseVertex(
        GL_TRIANGLES, meshes.sphere.subMeshes[0].count, GL_UNSIGNED_INT,
        std::bit_cast<void *>(indexOffset),
        static_cast<GLsizei>(data.pointLights.size()),
        meshes.sphere.firstVertex);
  }

  lightBuffer.diffuse.bind(DIFFUSE_LIGHT_BIND_POINT);
  lightBuffer.specular.bind(SPECULAR_LIGHT_BIND_POINT);
}

void Renderer::combineLights() {
  lightCombineBuffer.fbo.bind();
  constexpr std::array<float, 4> clearColor = {0.0f, 0.0f, 0.0f, 1.0f};
  lightCombineBuffer.fbo.clear(GL_COLOR, 0, clearColor.data());
  lightCombineShader->bind();
  blankVao.bind();

  glDisable(GL_BLEND);
  glDisable(GL_CULL_FACE);

  glDrawArrays(GL_TRIANGLES, 0, 3);

  lightCombineBuffer.texture.bind(LIGHT_COMBINE_BIND_POINT);
}

void Renderer::drawSkybox(const WrittenData &data) {
  skyboxShader->bind();
  blankVao.bind();

  for (size_t i = 0; i < data.cameras.size(); ++i) {
    if (!data.cameras[i].skybox)
      continue;

    glUniform1ui(0, i);
    data.cameras[i].skybox->bind(SKYBOX_BIND_POINT);

    auto &viewport = data.cameras[i];
    glViewport(viewport.offset.x, viewport.offset.y, viewport.size.x,
               viewport.size.y);
    glScissor(viewport.offset.x, viewport.offset.y, viewport.size.x,
              viewport.size.y);

    glDrawArrays(GL_TRIANGLES, 0, 3);
  }
}

void Renderer::postProcess() {
  renderBloom();

  uint32_t lastWritten = 0;

  fxaaShader->bind();
  glUniform2f(1, (float)windowSize.x, (float)windowSize.y);
  postProcessBuffers[1].fbo.bind();
  postProcessBuffers[0].texture.bind(POST_PROCESS_BIND_POINT);

  glDisable(GL_BLEND);
  glDrawArrays(GL_TRIANGLES, 0, 3);

  lastWritten = 1 - lastWritten;

  void Renderer::postProcess() {
    renderBloom();

    uint32_t lastWritten = 0;

    fxaaShader->bind();
    glUniform2f(1, (float)windowSize.x, (float)windowSize.y);
    postProcessBuffers[1].fbo.bind();
    postProcessBuffers[0].texture.bind(POST_PROCESS_BIND_POINT);

    glDisable(GL_BLEND);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    lastWritten = 1 - lastWritten;

    gl::Framebuffer::unbind();
    postProcessBuffers[lastWritten].fbo.blit(
        0, 0, 0, windowSize.x, windowSize.y, 0, 0, windowSize.x, windowSize.y,
        GL_COLOR_BUFFER_BIT, GL_LINEAR);

#ifndef NDEBUG
    postProcessBuffers[lastWritten].fbo.blit(
        finalOut.fbo.id(), 0, 0, windowSize.x, windowSize.y, 0, 0, windowSize.x,
        windowSize.y, GL_COLOR_BUFFER_BIT, GL_LINEAR);
#endif
  }

  void Renderer::renderBloom() {
    glDisable(GL_BLEND);
    blankVao.bind();
    downsampleShader->bind();
    lightCombineBuffer.texture.bind(BLOOM_SOURCE_BIND_POINT);
    for (auto& b : bloomMips) {
      b.tf.fbo.bind();
      glViewport(0, 0, b.sizei.x, b.sizei.y);
      glScissor(0, 0, b.sizei.x, b.sizei.y);
      glUniform2fv(1, 1, &b.size.x);
      glDrawArrays(GL_TRIANGLES, 0, 3);
      b.tf.texture.bind(BLOOM_SOURCE_BIND_POINT);
    }
    upsampleShader->bind();
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glBlendEquation(GL_FUNC_ADD);
    glUniform1f(1, bloomFilterRadius);
    for (size_t i = bloomMips.size() - 1; i > 0; i--) {
      auto& b = bloomMips[i];
      auto& bn = bloomMips[i - 1];
      b.tf.texture.bind(BLOOM_SOURCE_BIND_POINT);
      bn.tf.fbo.bind();
      glViewport(0, 0, bn.sizei.x, bn.sizei.y);
      glScissor(0, 0, bn.sizei.x, bn.sizei.y);
      glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    bloomMips[0].tf.texture.bind(BLOOM_SOURCE_BIND_POINT);

    postProcessBuffers[0].fbo.bind();
    constexpr std::array<float, 4> clearColor{0.0f, 0.0f, 0.0f, 1.0f};
    postProcessBuffers[0].fbo.clear(GL_COLOR, 0, clearColor.data());

    glViewport(0, 0, windowSize.x, windowSize.y);
    glScissor(0, 0, windowSize.x, windowSize.y);
    bloomShader->bind();
    glDisable(GL_BLEND);
    glDrawArrays(GL_TRIANGLES, 0, 3);
  }

#ifndef NDEBUG
  postProcessBuffers[lastWritten].fbo.blit(
      finalOut.fbo.id(), 0, 0, windowSize.x, windowSize.y, 0, 0, windowSize.x,
      windowSize.y, GL_COLOR_BUFFER_BIT, GL_LINEAR);
#endif
}

void Renderer::renderBloom() {
  glDisable(GL_BLEND);
  blankVao.bind();
  downsampleShader->bind();
  lightCombineBuffer.texture.bind(BLOOM_SOURCE_BIND_POINT);
  for (auto &b : bloomMips) {
    b.tf.fbo.bind();
    glViewport(0, 0, b.sizei.x, b.sizei.y);
    glScissor(0, 0, b.sizei.x, b.sizei.y);
    glUniform2fv(1, 1, &b.size.x);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    b.tf.texture.bind(BLOOM_SOURCE_BIND_POINT);
  }
  upsampleShader->bind();
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE);
  glBlendEquation(GL_FUNC_ADD);
  glUniform1f(1, bloomFilterRadius);
  for (size_t i = bloomMips.size() - 1; i > 0; i--) {
    auto &b = bloomMips[i];
    auto &bn = bloomMips[i - 1];
    b.tf.texture.bind(BLOOM_SOURCE_BIND_POINT);
    bn.tf.fbo.bind();
    glViewport(0, 0, bn.sizei.x, bn.sizei.y);
    glScissor(0, 0, bn.sizei.x, bn.sizei.y);
    glDrawArrays(GL_TRIANGLES, 0, 3);
  }
  bloomMips[0].tf.texture.bind(BLOOM_SOURCE_BIND_POINT);

  postProcessBuffers[0].fbo.bind();
  constexpr std::array<float, 4> clearColor{0.0f, 0.0f, 0.0f, 1.0f};
  postProcessBuffers[0].fbo.clear(GL_COLOR, 0, clearColor.data());

  glViewport(0, 0, windowSize.x, windowSize.y);
  glScissor(0, 0, windowSize.x, windowSize.y);
  bloomShader->bind();
  glDisable(GL_BLEND);
  glDrawArrays(GL_TRIANGLES, 0, 3);
}

#ifndef NDEBUG
void Renderer::drawDebug() {
  auto &lines = Debug::GetDebugLines();
  if (lines.empty())
    return;

  if (debugLines.size() < sizeof(DebugLine) * lines.size() * 2) {
    debugLines.reallocate(sizeof(DebugLine) * lines.size() * 2);
    debugLineVao.bindVertexBuffer(0, debugLines.id(), 0, sizeof(DebugLine));
  }
  DebugLine *mapping = debugLines.getMapping()->as<DebugLine>();
  for (const auto &line : lines) {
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
