#pragma once

#include "gl/ogl-logger.hpp"
#include <Vector.h>
#include <cmath>
#include <gl/attribs.hpp>
#include <gl/id.hpp>
#include <glad/glad.h>

namespace gl {
  using RawTextureHandle = GLuint64;

  class TextureHandle {
  public:
    inline constexpr TextureHandle() = default;
    inline constexpr TextureHandle(RawTextureHandle handle) : _handle(handle) {}

    void use() const;
    void unuse() const;

    inline const RawTextureHandle& handle() const { return _handle; }
    inline operator RawTextureHandle() const { return _handle; }

    inline bool isValid() const { return _handle != 0; }

  protected:
    RawTextureHandle _handle = 0;
  };

  class Sampler {
  public:
    inline Sampler() { glCreateSamplers(1, m_id); }
    ~Sampler() {
      if (m_id != 0)
        glDeleteSamplers(1, m_id);
    }
    Sampler(const Sampler&) = delete;
    Sampler& operator=(const Sampler&) = delete;
    Sampler(Sampler&& other) noexcept = default;
    Sampler& operator=(Sampler&& other) noexcept = default;

    inline const gl::Id& id() const { return m_id; }
    inline void setParameter(GLenum pname, GLint param) const {
      glSamplerParameteri(m_id, pname, param);
    }

    inline void bind(GLuint unit) const { glBindSampler(unit, m_id); }
    inline static void unbind(GLuint unit) { glBindSampler(unit, 0); }

  protected:
    gl::Id m_id = gl::Id(0);
  };

  /// <summary>
  /// RAII 2D Texture wrapper
  /// </summary>
  class Texture {
  public:
    using Size = NCL::Maths::Vector2i;

  private:
    gl::Id m_id = gl::Id(0);
    gl::Texture::Size m_size{};
    gl::TextureHandle _handle = 0;

    explicit Texture(size_t) : m_id(0) {}

  public:
    /// <summary>
    /// Creates a new texture without storage.
    /// </summary>
    inline Texture() { glCreateTextures(GL_TEXTURE_2D, 1, m_id); }

    static Texture uninitialized() { return Texture(0); }

    void init() {
      OGL_ASSERT(m_id == 0, "Attempted to initialize a texture more than once");
      glCreateTextures(GL_TEXTURE_2D, 1, m_id);
    }

    ~Texture() {
      if (m_id != 0)
        glDeleteTextures(1, m_id);
    }

    inline static GLint calcMipLevels(GLsizei width, GLsizei height) {
      return static_cast<GLint>(std::floor(std::log2(std::max(width, height))));
    }

    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;
    Texture(Texture&& other) noexcept {
      if (m_id == 0)
        glDeleteTextures(1, m_id);
      m_id = std::move(other.m_id);
      other.m_id = gl::Id(0);
    }

    Texture& operator=(Texture&& other) noexcept {
      if (this != &other) {
        if (m_id != 0)
          glDeleteTextures(1, m_id);
        m_id = std::move(other.m_id);
        other.m_id = gl::Id(0);
      }
      return *this;
    }

    inline bool isValid() const { return m_id != 0; }

    /// <summary>
    /// Returns the texture ID.
    /// </summary>
    /// <returns>Texture handle</returns>
    inline const gl::Id& id() const { return m_id; }

    /// <summary>
    /// Labels the texture for debugging purposes.
    /// </summary>
    /// <param name="name">Texture name</param>
    inline void label(const std::string& name) const {
      glObjectLabel(GL_TEXTURE, m_id, -1, name.c_str());
    }

    /// <summary>
    /// Creates mipmaps for the texture.
    /// </summary>
    inline void generateMipmap() const { glGenerateTextureMipmap(m_id); }

    inline const gl::TextureHandle& createHandle() {
      RawTextureHandle rawHandle = glGetTextureHandleARB(m_id);
      _handle = TextureHandle(rawHandle);
      return _handle;
    }

    /// <summary>
    /// Returns the texture handle for use with bindless textures.
    /// Should not be written to a buffer, use rawHandle() for that.
    /// createHandle() must be called first.
    /// </summary>
    /// <returns>TextureHandle of this texture</returns>
    inline TextureHandle handle() const { return _handle; }
    /// <summary>
    /// Returns the raw texture handle for use with bindless textures.
    /// createHandle() must be called first.
    /// </summary>
    /// <returns>Raw Texture handle to be written</returns>
    inline RawTextureHandle rawHandle() const { return _handle.handle(); }

    /// <summary>
    /// Converts a number of channels to an OpenGL format.
    /// </summary>
    /// <param name="channels">Number of channels</param>
    /// <returns>Texture format</returns>
    static GLenum formatFromChannels(int channels);
    /// <summary>
    /// Converts a number of channels to an OpenGL internal format.
    /// </summary>
    /// <param name="channels">Number of channels</param>
    /// <returns>Internal texture format</returns>
    static GLenum internalFormatFromChannels(int channels);
    /// <summary>
    /// Binds the texture to the given texture unit.
    /// </summary>
    /// <param name="unit">Unit to bind to</param>
    inline void bind(uint8_t unit) const { glBindTextureUnit(unit, m_id); }
    /// <summary>
    /// Unbinds all textures from the given texture unit.
    /// </summary>
    /// <param name="unit"></param>
    inline static void unbind(GLenum unit) { glBindTextureUnit(unit, 0); }
    /// <summary>
    /// Sets an integer texture parameter.
    /// </summary>
    /// <param name="pname">Parameter name</param>
    /// <param name="param">Parameter value</param>
    inline void setParameter(GLenum pname, GLint param) const {
      glTextureParameteri(m_id, pname, param);
    }

    /// <summary>
    /// Sets a float texture parameter.
    /// </summary>
    /// <param name="pname">Parameter name</param>
    /// <param name="param">Parameter value</param>
    inline void setParameter(GLenum pname, GLfloat param) const {
      glTextureParameterf(m_id, pname, param);
    }

    /// <summary>
    /// Creates storage for the texture.
    /// MUST only be called ONCE per texture level.
    /// </summary>
    /// <param name="level">Texture level</param>
    /// <param name="internalformat">Internal texture format</param>
    /// <param name="size">Texture dimensions</param>
    void storage(GLint level, GLenum internalformat, gl::Texture::Size size);
    /// <summary>
    /// Writes pixels to a sub-region of the texture.
    /// </summary>
    /// <param name="level">Texture level</param>
    /// <param name="xoffset">X Offset</param>
    /// <param name="yoffset">Y Offset</param>
    /// <param name="width">Width</param>
    /// <param name="height">Height</param>
    /// <param name="format">Texture format</param>
    /// <param name="type">Data type</param>
    /// <param name="pixels">Pointer to pixel data</param>
    void subImage(GLint level, GLint xoffset, GLint yoffset, GLsizei width,
                  GLsizei height, GLenum format, GLenum type,
                  const void* pixels) const;
    /// <summary>
    /// Get the texture dimensions.
    /// </summary>
    /// <returns>Texture dimensions</returns>
    inline const gl::Texture::Size& size() const { return m_size; }
  };

  class TextureArray {
  public:
    struct Size {
      GLsizei width;
      GLsizei height;
      GLsizei depth;
    };

  protected:
    gl::Id m_id = gl::Id(0);
    Size m_size{};

  public:
    TextureArray() { glCreateTextures(GL_TEXTURE_2D_ARRAY, 1, m_id); }
    TextureArray(Size size, GLenum format, GLenum internalFormat, void* data) {
      glCreateTextures(GL_TEXTURE_2D_ARRAY, 1, m_id);

      storage(1, internalFormat, size);
      subImage(0, 0, 0, 0, size.width, size.height, size.depth, format,
               GL_UNSIGNED_BYTE, data);
    }
    const gl::Id& id() const { return m_id; }

    inline void label(const char* name) const {
      glObjectLabel(GL_TEXTURE, m_id, -1, name);
    }

    inline void generateMipmap() const { glGenerateTextureMipmap(m_id); }

    void bind(uint8_t unit) const { glBindTextureUnit(unit, m_id); }
    static void unbind(GLenum unit) { glBindTextureUnit(unit, 0); }
    void setParameter(GLenum pname, GLint param) const {
      glTextureParameteri(m_id, pname, param);
    }
    void storage(GLint level, GLenum internalformat, Size size) {
      m_size = size;
      glTextureStorage3D(m_id, level, internalformat, size.width, size.height,
                         size.depth);
    }
    void subImage(GLint level, GLint xoffset, GLint yoffset, GLint zoffset,
                  GLsizei width, GLsizei height, GLsizei depth, GLenum format,
                  GLenum type, const void* pixels) const {
      glTextureSubImage3D(m_id, level, xoffset, yoffset, zoffset, width, height,
                          depth, format, type, pixels);
    }

    const Size& size() const { return m_size; }
  };

  class CubeMap {
    CubeMap(size_t) : _id(0) {}

  public:
    enum class Face : GLint {
      POSITIVE_X = 0,
      NEGATIVE_X = 1,
      POSITIVE_Y = 2,
      NEGATIVE_Y = 3,
      POSITIVE_Z = 4,
      NEGATIVE_Z = 5
    };

    inline CubeMap() { glCreateTextures(GL_TEXTURE_CUBE_MAP, 1, _id); }
    inline ~CubeMap() {
      if (_id != 0)
        glDeleteTextures(1, _id);
    }
    CubeMap(const CubeMap&) = delete;
    CubeMap& operator=(const CubeMap&) = delete;
    CubeMap(CubeMap&& other) noexcept {
      if (_id != 0)
        glDeleteTextures(1, _id);
      _id = std::move(other._id);
      other._id = gl::Id(0);
    }
    CubeMap& operator=(CubeMap&& other) noexcept {
      if (this != &other) {
        if (_id != 0)
          glDeleteTextures(1, _id);

        _id = std::move(other._id);
        other._id = 0;
      }
      return *this;
    }
    static inline CubeMap uninitialized() { return CubeMap(0); }
    void init() { glCreateTextures(GL_TEXTURE_CUBE_MAP, 1, _id); }

    const gl::Id& id() const { return _id; }

    inline void storage(GLsizei levels, GLenum internalFormat,
                        const gl::Texture::Size& size) {
      glTextureStorage2D(_id, levels, internalFormat, size.x, size.y);
    }
    inline void subImage(GLuint level, GLint xOffset, GLint yOffset, Face face,
                         GLsizei width, GLsizei height, GLsizei faces,
                         GLenum format, GLenum type, const void* data) {
      glTextureSubImage3D(_id, level, xOffset, yOffset,
                          static_cast<GLint>(face), width, height, faces,
                          format, type, data);
    }

    inline void setParameter(GLenum pname, GLint param) {
      glTextureParameteri(_id, pname, param);
    }

    inline void generateMipmaps() const { glGenerateTextureMipmap(_id); }

    inline void bind(GLuint unit) const { glBindTextureUnit(unit, _id); }

    inline const gl::TextureHandle& createHandle() {
      RawTextureHandle rawHandle = glGetTextureHandleARB(_id);
      _handle = TextureHandle(rawHandle);
      return _handle;
    }

    inline const gl::TextureHandle& handle() const { return _handle; }
    inline RawTextureHandle rawHandle() const { return _handle.handle(); }

  protected:
    gl::Id _id;
    gl::TextureHandle _handle = 0;
  };
} // namespace gl
