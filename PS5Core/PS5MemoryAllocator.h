/******************************************************************************
This file is part of the Newcastle PS5 Tutorial Series

Author:Rich Davison
Contact:richgdavison@gmail.com
License: MIT (see LICENSE file at the top of the source tree)
*//////////////////////////////////////////////////////////////////////////////
#pragma once
#include "ps5-logger.hpp"
#include <agc.h>

namespace NCL {
  namespace PS5 {

    template <typename T = void> struct Allocation {
      off_t offset = ~0;
      T* ptr = nullptr;
      size_t size = 0;
      size_t alignment = 0;

      bool valid() const { return ptr != nullptr && offset != ~0; }
      void dealloc() {
        if (size == 0) {
          return;
        }

        auto ret = sceKernelMunmap(ptr, size);
        PS5_ASSERT(ret == SCE_OK, "Unable to unmap memory. Error: ", ret);
        ptr = nullptr;
        ret = sceKernelReleaseDirectMemory(offset, size);
        PS5_ASSERT(ret == SCE_OK, "Unable to release memory. Error: ", ret);

        PS5_TRACE("Deallocated memory at offset ", offset, " of size ", size);

        size = 0;
      }

      void copyTo(void* dst, size_t byteCount) {
        PS5_ASSERT(valid(), "Invalid allocation, cannot copy data");
        memcpy(dst, ptr, std::min(size, byteCount));
      }

      operator T*() const { return ptr; }
    };

    class MemoryAllocator {
    public:
      template <typename T = void>
      inline static Allocation<T> Allocate(size_t size, size_t alignment) {
        PS5_ASSERT(size > 0, "Cannot allocate 0 bytes of memory");

        static uint32_t allocCount = 0;
        off_t offsetOut;

        const size_t realAlignment = (alignment + 0xffffu) & ~0xffffu;
        const uint64_t realSize = (size + 0xffffu) & ~0xffffu;

        int32_t ret = sceKernelAllocateMainDirectMemory(
            realSize, realAlignment, SCE_KERNEL_MTYPE_C_SHARED, &offsetOut);
        PS5_ASSERT(ret == SCE_OK, "Unable to allocate memory. Error: ", ret,
                   " | Size: ", realSize);

        void* ptr = NULL;
        char namedStr[32];
        snprintf_s(namedStr, sizeof(namedStr), "agc_single_triangle %d_%zuKB",
                   allocCount++, size >> 10);
        ret = sceKernelMapNamedDirectMemory(
            &ptr, realSize, SCE_KERNEL_PROT_GPU_RW | SCE_KERNEL_PROT_CPU_RW, 0,
            offsetOut, realAlignment, namedStr);
        PS5_ASSERT(ret == SCE_OK, "Unable to map memory. Error: ", ret);

        PS5_TRACE("Allocated memory at offset ", offsetOut, " of size ",
                  realSize, " with alignment ", realAlignment);

        PS5_ASSERT(ptr != nullptr, "Failed to map memory");

        return Allocation<T>{offsetOut, (T*)ptr, realSize, realAlignment};
      }
    };
  } // namespace PS5
} // namespace NCL