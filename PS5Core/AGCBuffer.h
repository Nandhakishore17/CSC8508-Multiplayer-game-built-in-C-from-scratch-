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
      AGCBuffer() {}
      AGCBuffer(const sce::Agc::Core::Buffer& buffer, Allocation<void> alloc)
          : agcBuffer(buffer), alloc(alloc) {}
      ~AGCBuffer() {}

      void dealloc() { alloc.dealloc(); }

      const sce::Agc::Core::Buffer* GetAGCPointer() const { return &agcBuffer; }
      sce::Agc::Core::Buffer* GetAGCPointer() { return &agcBuffer; }

      Allocation<void> GetAllocation() const { return alloc; }

    protected:
    private:
      sce::Agc::Core::Buffer agcBuffer{};
      Allocation<void> alloc{};
    };
  } // namespace PS5
} // namespace NCL