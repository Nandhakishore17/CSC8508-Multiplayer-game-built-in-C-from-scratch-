/******************************************************************************
This file is part of the Newcastle PS5 Tutorial Series

Author:Rich Davison
Contact:richgdavison@gmail.com
License: MIT (see LICENSE file at the top of the source tree)
*//////////////////////////////////////////////////////////////////////////////
#include "AGCShader.h"
#include "Assets.h"
#include "PS5MemoryAllocator.h"
#include "agc/error.h"
#include <filesystem>
#include <fstream>
#include <ps5-logger.hpp>
#include <shader/shader_reflection.h>

using namespace NCL;
using namespace PS5;

AGCShader::AGCShader(const std::string& filename) {

  char* fileData = nullptr;
  size_t readSize = 0;

  std::filesystem::path path(Assets::SHADERDIR + "PSSL/" + filename);

  if (std::filesystem::exists(path)) {
    PS5_DEBUG("Loading shader file: ", path.string().c_str());
  } else {
    PS5_ERROR("Shader file does not exist: ", path.string().c_str());
    return;
  }

  if (Assets::ReadBinaryFile(path, &fileData, readSize)) {
    // Now to allocate some GPU-visible memory for the file data to sit in...

    allocation =
        (uint8_t*)MemoryAllocator::Allocate(readSize, sizeof(uint64_t));
    memcpy(allocation, fileData, readSize);

    SceShaderBinaryHandle binaryHandle = sceShaderGetBinaryHandle(allocation);
    const void* header = sceShaderGetProgramHeader(binaryHandle);
    const void* program = sceShaderGetProgram(binaryHandle);

    SceError error =
        sce::Agc::createShader(&binary, const_cast<void*>(header), program);
    PS5_ASSERT(error == SCE_OK, "Failed to create AGC shader from file: %s",
               filename.c_str());
  } else {
    PS5_ERROR("Failed to read shader file: %s", filename.c_str());
  }
  delete fileData;
}

void AGCShader::ReloadShader() {}