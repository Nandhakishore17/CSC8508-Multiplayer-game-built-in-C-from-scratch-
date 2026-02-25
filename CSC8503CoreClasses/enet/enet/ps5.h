#pragma once
#ifdef _MSC_VER
#ifdef ENET_BUILDING_LIB
#pragma warning(disable : 4267) // size_t to int conversion
#pragma warning(disable : 4244) // 64bit to 32bit int
#pragma warning(disable : 4018) // signed/unsigned mismatch
#pragma warning(disable : 4146) // unary minus operator applied to unsigned type
#endif
#endif

#include <stdlib.h>

typedef int ENetSocket;

#define ENET_SOCKET_NULL -1

#define ENET_HOST_TO_NET_16(value) value
#define ENET_HOST_TO_NET_32(value) value

#define ENET_NET_TO_HOST_16(value) value
#define ENET_NET_TO_HOST_32(value) value

typedef struct {
  size_t dataLength;
  void* data;
} ENetBuffer;

#define ENET_CALLBACK __cdecl

#ifdef ENET_DLL
#ifdef ENET_BUILDING_LIB
#define ENET_API __declspec(dllexport)
#else
#define ENET_API __declspec(dllimport)
#endif /* ENET_BUILDING_LIB */
#else  /* !ENET_DLL */
#define ENET_API extern
#endif /* ENET_DLL */

typedef int ENetSocketSet;

#define ENET_SOCKETSET_EMPTY(sockset) (void)0
#define ENET_SOCKETSET_ADD(sockset, socket) (void)0
#define ENET_SOCKETSET_REMOVE(sockset, socket) (void)0
#define ENET_SOCKETSET_CHECK(sockset, socket) (void)0