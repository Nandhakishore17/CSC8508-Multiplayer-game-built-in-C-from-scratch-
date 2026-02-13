#include "OGLRenderer.h"
#include "OGLShader.h"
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
    glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    activeScene.view<components::Transform>().each(
        [](components::Transform& transform) {
          transform.recalculateGlobalTransform();
        });

    auto view = activeScene.view<components::Transform, Mesh>();

    vao.bind();
    defaultShader->bind();

    for (auto [entity, transform, mesh] : view.each()) {
      auto modelMatrix = transform.getGlobal();

      glUniformMatrix4fv(0, 1, GL_FALSE, modelMatrix.array[0]);

      for (const auto& submesh : mesh.subMeshes) {
        uintptr_t indexOffset =
            (submesh.start + mesh.firstIndex) * sizeof(unsigned int);

        glDrawElementsBaseVertex(GL_TRIANGLES, submesh.count, GL_UNSIGNED_INT,
                                 std::bit_cast<void*>(indexOffset),
                                 static_cast<GLint>(mesh.firstVertex));
      }
    }

    RenderImGui();
    ::SwapBuffers(deviceContext);
  }
} // namespace NCL::Rendering
