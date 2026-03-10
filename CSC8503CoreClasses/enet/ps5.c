/**
 @file ps5.c
 @brief ENet PS5 minimal platform layer

 Minimal compile/runtime-safe implementation for PS5.

 This file does NOT implement real networking transport yet.
 All socket-related operations fail explicitly so the engine
 does not incorrectly assume networking support exists.

 This is intended as a safe intermediate step before a full
 PS5 socket-backed implementation is added.
*/

#ifdef _PS5

#define ENET_BUILDING_LIB 1
#include "enet/enet.h"

#include <time.h>
#include <string.h>

static enet_uint32 timeBase = 0;

int enet_initialize(void) {
    /* Minimal safe support: ENet can initialise at build/runtime level,
       but socket transport is intentionally not implemented yet. */
    timeBase = 0;
    return 0;
}

void enet_deinitialize(void) {
    /* No platform-specific cleanup yet. */
}

enet_uint32 enet_host_random_seed(void) {
    return (enet_uint32)time(NULL);
}

enet_uint32 enet_time_get(void) {
    return (enet_uint32)clock() - timeBase;
}

void enet_time_set(enet_uint32 newTimeBase) {
    timeBase = (enet_uint32)clock() - newTimeBase;
}

int enet_address_set_host_ip(ENetAddress* address, const char* name) {
    (void)name;

    if (address) {
        address->host = 0;
        address->port = 0;
    }

    /* Host/address resolution not implemented yet on PS5. */
    return -1;
}

int enet_address_set_host(ENetAddress* address, const char* name) {
    (void)name;

    if (address) {
        address->host = 0;
        address->port = 0;
    }

    /* Host/address resolution not implemented yet on PS5. */
    return -1;
}

int enet_address_get_host_ip(const ENetAddress* address, char* name,
    size_t nameLength) {
    (void)address;

    if (name && nameLength > 0) {
        name[0] = '\0';
    }

    /* Reverse host lookup not implemented yet on PS5. */
    return -1;
}

int enet_address_get_host(const ENetAddress* address, char* name,
    size_t nameLength) {
    (void)address;

    if (name && nameLength > 0) {
        name[0] = '\0';
    }

    /* Reverse host lookup not implemented yet on PS5. */
    return -1;
}

int enet_socket_bind(ENetSocket socket, const ENetAddress* address) {
    (void)socket;
    (void)address;
    return -1;
}

int enet_socket_get_address(ENetSocket socket, ENetAddress* address) {
    (void)socket;

    if (address) {
        address->host = 0;
        address->port = 0;
    }

    return -1;
}

int enet_socket_listen(ENetSocket socket, int backlog) {
    (void)socket;
    (void)backlog;
    return -1;
}

ENetSocket enet_socket_create(ENetSocketType type) {
    (void)type;
    return (ENetSocket)-1;
}

int enet_socket_set_option(ENetSocket socket, ENetSocketOption option,
    int value) {
    (void)socket;
    (void)option;
    (void)value;
    return -1;
}

int enet_socket_get_option(ENetSocket socket, ENetSocketOption option,
    int* value) {
    (void)socket;
    (void)option;

    if (value) {
        *value = 0;
    }

    return -1;
}

int enet_socket_connect(ENetSocket socket, const ENetAddress* address) {
    (void)socket;
    (void)address;
    return -1;
}

ENetSocket enet_socket_accept(ENetSocket socket, ENetAddress* address) {
    (void)socket;

    if (address) {
        address->host = 0;
        address->port = 0;
    }

    return (ENetSocket)-1;
}

int enet_socket_shutdown(ENetSocket socket, ENetSocketShutdown how) {
    (void)socket;
    (void)how;
    return -1;
}

void enet_socket_destroy(ENetSocket socket) {
    (void)socket;
    /* No-op in minimal safe implementation. */
}

int enet_socket_send(ENetSocket socket, const ENetAddress* address,
    const ENetBuffer* buffers, size_t bufferCount) {
    (void)socket;
    (void)address;
    (void)buffers;
    (void)bufferCount;
    return -1;
}

int enet_socket_receive(ENetSocket socket, ENetAddress* address,
    ENetBuffer* buffers, size_t bufferCount) {
    (void)socket;

    if (address) {
        address->host = 0;
        address->port = 0;
    }

    (void)buffers;
    (void)bufferCount;
    return -1;
}

int enet_socketset_select(ENetSocket maxSocket, ENetSocketSet* readSet,
    ENetSocketSet* writeSet, enet_uint32 timeout) {
    (void)maxSocket;
    (void)readSet;
    (void)writeSet;
    (void)timeout;
    return -1;
}

int enet_socket_wait(ENetSocket socket, enet_uint32* condition,
    enet_uint32 timeout) {
    (void)socket;
    (void)timeout;

    if (condition) {
        *condition = 0;
    }

    return -1;
}

#endif