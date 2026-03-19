/******************************************************************************
This file is part of the Newcastle OpenGL Tutorial Series

Author:Rich Davison
Contact:richgdavison@gmail.com
License: MIT (see LICENSE file at the top of the source tree)
*/////////////////////////////////////////////////////////////////////////////
#include "OGLTexture.h"
#include "OGLRenderer.h"

#include "TextureLoader.h"

using namespace NCL;
using namespace NCL::Rendering;

OGLTexture::OGLTexture(GLenum target) : handle(0) {
  glCreateTextures(target, 1, &texID);
}

OGLTexture::OGLTexture(GLenum, GLuint texToOwn) : texID(texToOwn), handle(0) {}

OGLTexture::~OGLTexture() {
  OGL_DEBUG("Deleting texture {}", texID);
  glDeleteTextures(1, &texID);
}

UniqueOGLTexture OGLTexture::TextureFromData(char* data, uint32_t width,
                                             uint32_t height,
                                             uint32_t channels) {
  OGL_ASSERT(data, "Texture data was null? Failed to create texture from data");
  OGL_ASSERT(width > 0 && height > 0,
             "Texture dimensions were invalid? Failed to "
             "create texture from data");
  UniqueOGLTexture tex = std::make_unique<OGLTexture>();
  tex->dimensions = {width, height};

  int dataSize = width * height *
                 channels; // This always assumes data is 1 byte per channel

  int internalFormat = GL_RGB8;
  int sourceType = GL_RGB;

  switch (channels) {
  case 1:
    sourceType = GL_RED;
    internalFormat = GL_R8;
    break;
  case 2:
    sourceType = GL_RG;
    internalFormat = GL_RG8;
    break;
  case 3:
    sourceType = GL_RGB;
    internalFormat = GL_RGB8;
    break;
  case 4:
    sourceType = GL_RGBA;
    internalFormat = GL_RGBA8;
    break;
  }

  glTextureStorage2D(tex->GetObjectID(), 1, internalFormat, width, height);

  glTextureSubImage2D(tex->GetObjectID(), 0, 0, 0, width, height, sourceType,
                      GL_UNSIGNED_BYTE, data);

  glTextureParameteri(tex->GetObjectID(), GL_TEXTURE_MIN_FILTER,
                      GL_LINEAR_MIPMAP_LINEAR);
  glTextureParameteri(tex->GetObjectID(), GL_TEXTURE_MAG_FILTER, GL_LINEAR);

  glGenerateTextureMipmap(tex->GetObjectID());

  tex->loadHandle();
  OGL_ASSERT(tex->getHandle().isValid(), "Failed to get texture handle");
  tex->getHandle().use();

  return tex;
}

UniqueOGLTexture OGLTexture::TextureFromFile(const std::string& name) {
  char* texData = nullptr;
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t channels = 0;
  uint32_t flags = 0;

  if (!TextureLoader::LoadTexture(name, texData, width, height, channels, flags,
                                  true))
    return nullptr;

  UniqueOGLTexture glTex = TextureFromData(texData, width, height, channels);

  free(texData);

  return glTex;
}

UniqueOGLTexture OGLTexture::LoadCubemap(const std::string& xPosFile,
                                         const std::string& xNegFile,
                                         const std::string& yPosFile,
                                         const std::string& yNegFile,
                                         const std::string& zPosFile,
                                         const std::string& zNegFile) {

  const std::string* filenames[6] = {&xPosFile, &xNegFile, &yPosFile,
                                     &yNegFile, &zPosFile, &zNegFile};
  uint32_t width[6] = {0};
  uint32_t height[6] = {0};
  uint32_t channels[6] = {0};
  uint32_t flags[6] = {0};

  std::vector<char*> texData(6, nullptr);

  for (int i = 0; i < 6; ++i) {
    TextureLoader::LoadTexture(*filenames[i], texData[i], width[i], height[i],
                               channels[i], flags[i], false);
    if (i > 0 && (width[i] != width[0] || height[0] != height[0])) {
      std::cout << __FUNCTION__
                << " cubemap input textures don't match in size?\n";
      return nullptr;
    }
  }

  UniqueOGLTexture tex = std::make_unique<OGLTexture>(GL_TEXTURE_CUBE_MAP);
  tex->dimensions = {width[0], height[0]};
  GLenum type = channels[0] == 4 ? GL_RGBA : GL_RGB;
  GLenum internalFormat = channels[0] == 4 ? GL_RGBA8 : GL_RGB8;

  auto mips = gl::Texture::calcMipLevels(width[0], height[0]);

  glTextureStorage2D(tex->GetObjectID(), mips + 1, internalFormat, width[0],
                     height[0]);
  glTextureSubImage3D(tex->GetObjectID(), 0, 0, 0, 0, width[0], height[0], 1,
                      type, GL_UNSIGNED_BYTE, texData[0]);
  glTextureSubImage3D(tex->GetObjectID(), 0, 0, 0, 1, width[0], height[0], 1,
                      type, GL_UNSIGNED_BYTE, texData[1]);
  glTextureSubImage3D(tex->GetObjectID(), 0, 0, 0, 2, width[0], height[0], 1,
                      type, GL_UNSIGNED_BYTE, texData[2]);
  glTextureSubImage3D(tex->GetObjectID(), 0, 0, 0, 3, width[0], height[0], 1,
                      type, GL_UNSIGNED_BYTE, texData[3]);
  glTextureSubImage3D(tex->GetObjectID(), 0, 0, 0, 4, width[0], height[0], 1,
                      type, GL_UNSIGNED_BYTE, texData[4]);
  glTextureSubImage3D(tex->GetObjectID(), 0, 0, 0, 5, width[0], height[0], 1,
                      type, GL_UNSIGNED_BYTE, texData[5]);

  glTextureParameteri(tex->GetObjectID(), GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTextureParameteri(tex->GetObjectID(), GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTextureParameteri(tex->GetObjectID(), GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
  glTextureParameteri(tex->GetObjectID(), GL_TEXTURE_MIN_FILTER,
                      GL_LINEAR_MIPMAP_LINEAR);
  glTextureParameteri(tex->GetObjectID(), GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glGenerateTextureMipmap(tex->GetObjectID());

  tex->loadHandle();
  OGL_ASSERT(tex->getHandle().isValid(), "Failed to get texture handle");
  tex->getHandle().use();

  return tex;
}
