/******************************************************************************
This file is part of the Newcastle PS5 Tutorial Series

Author:Rich Davison
Contact:richgdavison@gmail.com
License: MIT (see LICENSE file at the top of the source tree)
*//////////////////////////////////////////////////////////////////////////////
#include "AGCTexture.h"
#include "Assets.h"
#include "PS5MemoryAllocator.h"

#include <filesystem>
#include <fstream>

using namespace NCL;
using namespace PS5;

AGCTexture::AGCTexture(const std::string &filename) {
  std::filesystem::path path(Assets::TEXTUREDIR + filename);
  path.replace_extension(".gnf");
  FILE *fp = fopen(path.c_str(), "rb");

  if (!fp) {
    PS5_ERROR("Failed to load file", path);
    return;
  }

  fseek(fp, 0, SEEK_END);
  long sz = ftell(fp);
  if (sz <= 0) {
    PS5_ERROR("Could not get the size of the file", path.c_str());
    fclose(fp);
  }
  fseek(fp, 0, SEEK_SET);

  allocation = MemoryAllocator::Allocate(sz, 64 * 1024);
  size_t bytesRead = fread(allocation.ptr, 1, sz, fp);
  if (bytesRead != sz) {
    PS5_ERROR("Failed to read the entire file", path.c_str(), " expected ", sz,
              " bytes but got ", bytesRead);
    fclose(fp);
  }
  fclose(fp);

  SceError err =
      sce::Agc::Core::translate(&agcTex, (sce::Gnf::GnfFileV5 *)allocation.ptr);
  PS5_ASSERT(err == SCE_OK, "Failed to translate GNF file", path.c_str(),
             " error: 0x", std::hex, err);
}

AGCTexture::AGCTexture() { allocation = {}; }

AGCTexture::~AGCTexture() {}