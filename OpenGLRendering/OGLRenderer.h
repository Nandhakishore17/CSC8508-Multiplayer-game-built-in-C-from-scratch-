/******************************************************************************
This file is part of the Newcastle OpenGL Tutorial Series

Author:Rich Davison
Contact:richgdavison@gmail.com
License: MIT (see LICENSE file at the top of the source tree)
*/////////////////////////////////////////////////////////////////////////////
#pragma once
#include "GameTechRendererInterface.h"
#include "RendererBase.h"

#ifdef _WIN32
#include "windows.h"
#endif

#ifdef _DEBUG
#define OPENGL_DEBUGGING
#endif

#include <Window.h>
#include <gl/buffer.hpp>
#include <string>

namespace NCL::Rendering {
  class MeshData;
  class Shader;
  class Texture;

  class OGLMesh;
  class OGLShader;
  class OGLTexture;
  class OGLBuffer;

  class SimpleFont;

  struct OGLDebugScope {
    OGLDebugScope(const std::string& scope);
    ~OGLDebugScope();
  };

  class OGLRenderer : public RendererBase,
                      public CSC8503::GameTechRendererInterface {
  public:
    OGLRenderer(Window& w, const RendererResourceInfo& info);
    ~OGLRenderer();

    void OnWindowResize(int w, int h) override;
    bool HasInitialised() const override { return initState; }

    virtual bool SetVerticalSync(VerticalSyncState s);

    void BeginFrame() final;
    void Render() final;

    std::vector<Rendering::MeshData>
    LoadMeshes(const std::vector<std::string>& names) final;

    Rendering::Texture* LoadTexture(const std::string& name) final {}
    Rendering::Shader* LoadShader(const std::string& vertex,
                                  const std::string& fragment) final {}

  protected:
#ifdef _WIN32
    void InitWithWin32(Window& w);
    void DestroyWithWin32();
    HDC deviceContext;   //...Device context?
    HGLRC renderContext; // Permanent Rendering Context
#endif

    struct Buffers {
      gl::Buffer vertices;
      gl::Buffer indices;
    };

  private:
    bool initState;
  };
} // namespace NCL::Rendering
