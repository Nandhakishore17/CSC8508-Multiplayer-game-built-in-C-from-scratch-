/******************************************************************************
This file is part of the Newcastle PS5 Tutorial Series

Author:Rich Davison
Contact:richgdavison@gmail.com
License: MIT (see LICENSE file at the top of the source tree)
*//////////////////////////////////////////////////////////////////////////////
#pragma once

#include "Buffer.h"

#include <agc.h>

namespace NCL {
  namespace PS5 {
    class AGCBuffer {
    public:
      AGCBuffer() : gpuAllocation(nullptr) {}
      AGCBuffer(const sce::Agc::Core::Buffer& buffer, void* mem, size_t size)
          : agcBuffer(buffer), gpuAllocation(mem), _size(size) {}
      ~AGCBuffer() {}

      const sce::Agc::Core::Buffer* GetAGCPointer() const { return &agcBuffer; }
      sce::Agc::Core::Buffer* GetAGCPointer() { return &agcBuffer; }

      void* GetAllocatedMemory() { return gpuAllocation; }

      void SetAGCBuffer(const sce::Agc::Core::Buffer& buffer, void* mem) {
        agcBuffer = buffer;
        gpuAllocation = mem;
      }

      size_t size() const { return _size; }

      void SetPointer(void* p) { gpuAllocation = p; }

    protected:
    private:
      sce::Agc::Core::Buffer agcBuffer;
      void* gpuAllocation;
      size_t _size = 0;
    };
  } // namespace PS5
} // namespace NCL