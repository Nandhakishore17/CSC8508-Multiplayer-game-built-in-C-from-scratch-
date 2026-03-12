#include "GameServer.h"
#include "GameWorld.h"
#include "enet/enet.h"
#include "net-logger.hpp"
#include <iostream>
#include <map>

using namespace NCL;
using namespace CSC8503;

GameServer::GameServer(int onPort, int maxClients) {
    port = onPort;
    clientMax = maxClients;
    netHandle = nullptr;
    clientCount = 0;
    Initialise();
}

GameServer::~GameServer() { Shutdown(); }

void GameServer::Shutdown() {
    if (netHandle != nullptr) {
        SendGlobalPacket(BasicNetworkMessages::Shutdown);
        UpdateServer();
        enet_host_destroy(netHandle);
        netHandle = nullptr;
    }
}

bool GameServer::Initialise() {
    ENetAddress address;
    address.host = ENET_HOST_ANY;
    address.port = port;

    netHandle = enet_host_create(&address, clientMax, 1, 0, 0);

    if (!netHandle) {
        NET_DEBUG("Failed to create network handle!");
        return false;
    }

    return true;
}

bool GameServer::SendGlobalPacket(int msgID) {
    GamePacket packet;
    packet.type = msgID;
    return SendGlobalPacket(packet);
}

bool GameServer::SendGlobalPacket(GamePacket& packet) {
    ENetPacket* dataPacket = enet_packet_create(&packet, packet.GetTotalSize(), 0);
    enet_host_broadcast(netHandle, 0, dataPacket);
    return true;
}

bool GameServer::SendPeerPacket(GamePacket& packet, int peerMapping) {
    if (peerMapping < 0 || peerMapping >= clientMax || connectedPeers.find(peerMapping) == connectedPeers.end()) {
        NET_DEBUG("Server: OUT OF BOUNDS CLIENT\n");
        return false;
    }
    ENetPacket* dataPacket = enet_packet_create(&packet, packet.GetTotalSize(), 0);
    enet_peer_send(connectedPeers[peerMapping], 0, dataPacket);
    return true;
}

void GameServer::UpdateServer() {
    if (!netHandle) {
        NET_DEBUG("SERVER: No Nethandle\n");
        return;
    }
    ENetEvent event;
    while (enet_host_service(netHandle, &event, 0) > 0) {
        int type = event.type;
        ENetPeer* p = event.peer;
        int peer = p->incomingPeerID;

        if (type == ENetEventType::ENET_EVENT_TYPE_CONNECT) {
            NET_DEBUG("Server: New client connected\n");
            connectedPeers[p->incomingPeerID] = p;
            clientCount++;
        }
        else if (type == ENetEventType::ENET_EVENT_TYPE_DISCONNECT) {
            NET_DEBUG("Server: A client has disconnected");
            connectedPeers.erase(p->incomingPeerID);
            clientCount--;
            if (onPeerDisconnect) {
                onPeerDisconnect(peer);
            }
        }
        else if (type == ENetEventType::ENET_EVENT_TYPE_RECEIVE) {
            GamePacket* packet = (GamePacket*)event.packet->data;
            ProcessPacket(packet, peer);
            enet_packet_destroy(event.packet);
        }
    }
}

void GameServer::Flush() {
    enet_host_flush(netHandle);
}

void GameServer::SetGameWorld(GameWorld& g) { gameWorld = &g; }