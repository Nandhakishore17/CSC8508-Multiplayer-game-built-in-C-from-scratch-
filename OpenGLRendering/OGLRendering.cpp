#include "OGLRenderer.h"

#include "OGLShader.h"
#include "components/camera.hpp"
#include "components/color.hpp"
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

    for (size_t i = 0; i < cameraUniforms.size(); ++i) {

      glUniformMatrix4fv(3, 1, GL_FALSE,
                         cameraUniforms[i].viewProjectionMatrix.array[0]);

      for (auto [eId, transform, mesh] : view.each()) {
        ecs::Entity entity{eId, activeScene.getEcs()};
        auto modelMatrix = transform.getGlobal();

        glUniformMatrix4fv(0, 1, GL_FALSE, modelMatrix.array[0]);

        if (entity.hasAllComponents<components::Color>()) {
          const auto& color = entity.getComponents<components::Color>().color;
          glUniform4fv(4, 1, &color.x);
        } else {
          glUniform4f(4, 1.0f, 1.0f, 1.0f, 1.0f);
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
    }

    RenderImGui();
    ::SwapBuffers(deviceContext);
  }
} // namespace NCL::Rendering
