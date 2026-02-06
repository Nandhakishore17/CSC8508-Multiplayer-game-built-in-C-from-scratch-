#include "OGLRenderer.h"
#include "components/transform.hpp"
#include "scene.hpp"

namespace NCL::Rendering {
  void OGLRenderer::BeginFrame() {
    // TODO: Start IMGUI frame here
  }

  void OGLRenderer::Render() {
    if (!activeScene)
      return;

    activeScene->view<components::Transform>().each(
        [](components::Transform& transform) {
          transform.recalculateGlobalTransform();
        });

    ::SwapBuffers(deviceContext);
  }
} // namespace NCL::Rendering
