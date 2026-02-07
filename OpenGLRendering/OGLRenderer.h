/******************************************************************************
This file is part of the Newcastle OpenGL Tutorial Series

Author:Rich Davison
Contact:richgdavison@gmail.com
License: MIT (see LICENSE file at the top of the source tree)
*/////////////////////////////////////////////////////////////////////////////
#pragma once
#include "GLTFLoader.h"
#include "GameTechRendererInterface.h"
#include "RendererBase.h"
#include "gl/vao.hpp"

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

  class Renderer final : public RendererBase,
                         public CSC8503::GameTechRendererInterface {
  public:
    Renderer(Window& w, NCL::Scene& scene, const RendererResourceInfo& info);
    ~Renderer() final;

    void OnWindowResize(int w, int h) final;
    [[nodiscard]] bool HasInitialised() const final { return initState; }

    bool SetVerticalSync(VerticalSyncState s) final;

    void BeginFrame() final;
    void Render() final;

    std::vector<Rendering::Mesh>
    LoadMeshes(const std::vector<std::string>& names) final;

    std::vector<Rendering::Mesh>
    LoadMeshes(const std::vector<Rendering::MeshData>& data);

    LoadedGLTFScene LoadGltf(const std::string& name) final;

    Rendering::Texture* LoadTexture(const std::string& name) final {
      return nullptr;
    }
    Rendering::Shader* LoadShader(const std::string& vertex,
                                  const std::string& fragment) final {
      return nullptr;
    }

  protected:
#ifdef _WIN32
    void InitWithWin32(Window& w);
    void DestroyWithWin32();
    HDC deviceContext;   //...Device context?
    HGLRC renderContext; // Permanent Rendering Context
#endif

    struct Buffers {
      gl::Buffer vertices = gl::Buffer::uninitialized();
      gl::Buffer indices = gl::Buffer::uninitialized();
      GLuint vertexEnd = 0;
      GLuint indexEnd = 0;
    };

    Buffers buffers{};

    gl::Vao vao = gl::Vao::uninitialized();

  private:
    bool initState;
  };
} // namespace NCL::Rendering
