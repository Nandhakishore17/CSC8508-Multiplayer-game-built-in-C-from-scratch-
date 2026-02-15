#include "OGLRenderer.h"

#include "OGLShader.h"
#include "components/camera.hpp"
#include "components/color.hpp"
#include "components/lights.hpp"
#include "components/transform.hpp"
#include "scene.hpp"

#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_win32.h"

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
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    activeScene.view<components::Transform>().each(
        [](components::Transform& transform) {
          transform.recalculateGlobalTransform();
        });

    std::vector<components::Camera::Uniforms> cameraUniforms;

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
      Matrix4 invViewProjection = Matrix::Inverse(viewProjection);

      cameraUniforms.push_back(components::Camera::Uniforms{
          .projectionMatrix = projection,
          .viewMatrix = view,
          .viewProjectionMatrix = viewProjection,
          .invProjectionMatrix = invProjection,
          .invViewMatrix = invView,
          .invViewProjectionMatrix = invViewProjection,
      });
    }

    auto view = activeScene.view<components::Transform, Mesh>();

    vao.bind();
    defaultShader->bind();

    // Upload first directional light found in the scene
    {
      Vector3 lightDir(0.f, -1.f, 0.f);
      Vector3 lightCol(1.f, 1.f, 1.f);
      for (auto [e, dl] :
           activeScene.view<components::DirectionalLight>().each()) {
        lightDir = dl.direction;
        lightCol = dl.color * dl.intensity;
        break;
      }
      glUniform3fv(9, 1, &lightDir.x);
      glUniform3fv(10, 1, &lightCol.x);
    }

    for (size_t i = 0; i < cameraUniforms.size(); ++i) {

      glUniformMatrix4fv(4, 1, GL_FALSE,
                         cameraUniforms[i].viewProjectionMatrix.array[0]);

      for (auto [eId, transform, mesh] : view.each()) {
        ecs::Entity entity{eId, activeScene.getEcs()};
        auto modelMatrix = transform.getGlobal();

        glUniformMatrix4fv(0, 1, GL_FALSE, modelMatrix.array[0]);

        if (entity.hasAllComponents<components::Color>()) {
          const auto& color = entity.getComponents<components::Color>().color;
          glUniform4fv(8, 1, &color.x);
        } else {
          glUniform4f(8, 1.0f, 1.0f, 1.0f, 1.0f);
        }

        OGL_TRACE("Drawing entity {} with mesh (firstVertex={}, firstIndex={})",
                  static_cast<size_t>(entity), mesh.firstVertex,
                  mesh.firstIndex);

        for (const auto& submesh : mesh.subMeshes) {
          OGL_TRACE("Drawing submesh (start={}, count={})", submesh.start,
                    submesh.count);
          uintptr_t indexOffset =
              (submesh.start + mesh.firstIndex) * sizeof(unsigned int);

          glDrawElementsBaseVertex(GL_TRIANGLES, submesh.count, GL_UNSIGNED_INT,
                                   std::bit_cast<void*>(indexOffset),
                                   static_cast<GLint>(mesh.firstVertex));
        }
      }

      // Skybox pass
      if (skyboxShader && skyboxCubemap) {
        glDepthFunc(GL_LEQUAL);

        skyboxShader->bind();

        // Strip translation from the view matrix so the skybox stays at infinity
        Matrix4 skyView = cameraUniforms[i].viewMatrix;
        skyView.array[3][0] = 0.0f;
        skyView.array[3][1] = 0.0f;
        skyView.array[3][2] = 0.0f;
        Matrix4 skyVP = cameraUniforms[i].projectionMatrix * skyView;

        glUniformMatrix4fv(4, 1, GL_FALSE, skyVP.array[0]);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_CUBE_MAP, skyboxCubemap->GetObjectID());

        glBindVertexArray(skyboxVAO);
        glDrawArrays(GL_TRIANGLES, 0, 36);
        glBindVertexArray(0);

        glDepthFunc(GL_LESS);
      }
    }

    // Restore default VAO for subsequent draws
    vao.bind();

    RenderImGui();
    ::SwapBuffers(deviceContext);
  }
} // namespace NCL::Rendering
