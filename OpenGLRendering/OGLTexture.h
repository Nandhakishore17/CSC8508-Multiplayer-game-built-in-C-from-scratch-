/******************************************************************************
This file is part of the Newcastle OpenGL Tutorial Series

Author:Rich Davison
Contact:richgdavison@gmail.com
License: MIT (see LICENSE file at the top of the source tree)
*/////////////////////////////////////////////////////////////////////////////
#pragma once
#include "Texture.h"
#include "gl/texture.hpp"
#include "glad\glad.h"
#include <memory>
#include <string>

namespace NCL::Rendering {
  using UniqueOGLTexture = std::unique_ptr<class OGLTexture>;
  using SharedOGLTexture = std::shared_ptr<class OGLTexture>;

  class OGLTexture final : public NCL::Rendering::Texture {
  public:
    OGLTexture(GLenum target = GL_TEXTURE_2D);
    OGLTexture(GLenum target, GLuint texToOwn);
    ~OGLTexture() final;

    static UniqueOGLTexture TextureFromData(char* data, uint32_t width,
                                            uint32_t height, uint32_t channels);

    static UniqueOGLTexture TextureFromFile(const std::string& name);

    static UniqueOGLTexture
    LoadCubemap(const std::string& xPosFile, const std::string& xNegFile,
                const std::string& yPosFile, const std::string& yNegFile,
                const std::string& zPosFile, const std::string& zNegFile);

    GLuint GetObjectID() const { return texID; }
    const gl::TextureHandle& getHandle() const { return handle; }

    void bind(uint32_t slot) const { glBindTextureUnit(slot, texID); }

    void label(const std::string& label) final {
      glObjectLabel(GL_TEXTURE, texID, -1, label.c_str());
    }

    void loadHandle() {
      OGL_DEBUG("Getting handle for texture {}", texID);
      gl::RawTextureHandle rawHandle = glGetTextureHandleARB(texID);
      handle = gl::TextureHandle(rawHandle);
    }

  protected:
    GLuint texID;
    gl::TextureHandle handle{};
  };
} // namespace NCL::Rendering
