/*
Part of Newcastle University's Game Engineering source code.

Use as you see fit!

Comments and queries to: richard-gordon.davison AT ncl.ac.uk
https://research.ncl.ac.uk/game/
*/
#pragma once
#include "Window.h"
#include <string_view>
#include <vector>

namespace NCL {
  class Scene;
}

namespace NCL {
  namespace Rendering {
    struct RendererResourceInfo {
      /// Vector of file names for meshes
      std::vector<std::string_view> meshes;
    };

    enum class VerticalSyncState { VSync_ON, VSync_OFF, VSync_ADAPTIVE };
    class RendererBase {
    public:
      friend class NCL::Window;

      RendererBase(Window& w, NCL::Scene& scene);
      virtual ~RendererBase() = default;

      [[nodiscard]] NCL::Scene& getScene() const { return activeScene; }

      virtual bool HasInitialised() const { return true; }

      virtual bool SetVerticalSync(VerticalSyncState s) { return false; }

      virtual void BeginFrame() = 0;
      virtual void Render() = 0;

      virtual void OnWindowResize(int w, int h) = 0;
      virtual void OnWindowDetach() {}; // Most renderers won't care about this

    protected:
      Window& hostWindow;
      Vector2i windowSize;

      NCL::Scene& activeScene;
    };
  } // namespace Rendering
} // namespace NCL
