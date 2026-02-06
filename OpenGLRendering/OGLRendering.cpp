#include "OGLRenderer.h"
#include "components/transform.hpp"
#include "scene.hpp"

namespace NCL::Rendering {
  void Renderer::BeginFrame() {
    // TODO: Start IMGUI frame here
  }

  void Renderer::Render() {

    activeScene.view<components::Transform>().each(
        [](components::Transform& transform) {
          transform.recalculateGlobalTransform();
        });

    ::SwapBuffers(deviceContext);
  }
} // namespace NCL::Rendering
