#include "GameClient.h"
#include "enet/enet.h"
#include "net-logger.hpp"

using namespace NCL;
using namespace CSC8503;

GameClient::GameClient() { netHandle = enet_host_create(nullptr, 1, 1, 0, 0); }

GameClient::~GameClient() {
}

bool GameClient::Connect(uint8_t a, uint8_t b, uint8_t c, uint8_t d, int portNum, int timeoutMs) {
    ENetAddress address;
    address.port = portNum;
    address.host = (d << 24) | (c << 16) | (b << 8) | (a);

    netPeer = enet_host_connect(netHandle, &address, 2, 0);

    if (netPeer == nullptr) {
        return false;
    }

    ENetEvent event;
    if (enet_host_service(netHandle, &event, timeoutMs) > 0 && event.type == ENET_EVENT_TYPE_CONNECT) {
        NET_DEBUG("CLIENT: CONNECTION TO SERVER SUCCEEDED");
        connected = true;
        return true;
    }
    else {
        enet_peer_reset(netPeer);
        netPeer = nullptr;
        connected = false;
        NET_DEBUG("CLIENT: CONNECTION TO SERVER FAILED OR TIMED OUT");
        return false;
    }

    return netPeer != nullptr;
}

bool GameClient::Disconnect() {
    if (netPeer != nullptr) {
        PlayerDCPacket pkt;
        SendPacket(pkt);
        enet_host_flush(netHandle);
        enet_peer_disconnect_now(netPeer, 0);
        connected = false;
        return true;
    }
    return false;
}

void GameClient::UpdateClient() {
    if (netHandle == nullptr) {
        return;
    }

    ENetEvent event;
    while (enet_host_service(netHandle, &event, 0) > 0) {
        if (event.type == ENET_EVENT_TYPE_CONNECT) {
            NET_DEBUG("Connected to server!");
            connected = true;
        }
        else if (event.type == ENET_EVENT_TYPE_RECEIVE) {
            NET_DEBUG("Client: Packet received...");
            GamePacket* packet = (GamePacket*)event.packet->data;
            ProcessPacket(packet);
            enet_packet_destroy(event.packet);
        }
        else if (event.type == ENET_EVENT_TYPE_DISCONNECT) {
            NET_DEBUG("Client: Disconnected...");
            connected = false;
            netPeer = nullptr;
        }
    }
}

void GameClient::SendPacket(GamePacket& payload) {
    if (netPeer != nullptr && connected) {
        ENetPacket* dataPacket = enet_packet_create(&payload, payload.GetTotalSize(), 0);
        enet_peer_send(netPeer, 0, dataPacket);
    }
}