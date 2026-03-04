/******************************************************************************
This file is part of the Newcastle PS5 Tutorial Series

Author:Rich Davison
Contact:richgdavison@gmail.com
License: MIT (see LICENSE file at the top of the source tree)
*//////////////////////////////////////////////////////////////////////////////
#include "PS5MemoryAllocator.h"
#include <agc.h>
#include <ps5-logger.hpp>
using namespace NCL;
using namespace PS5;

Allocation MemoryAllocator::Allocate(size_t size, size_t alignment) {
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

  PS5_TRACE("Allocated memory at offset ", offsetOut, " of size ", realSize,
            " with alignment ", realAlignment);

  return Allocation{offsetOut, ptr, realSize, realAlignment};
}