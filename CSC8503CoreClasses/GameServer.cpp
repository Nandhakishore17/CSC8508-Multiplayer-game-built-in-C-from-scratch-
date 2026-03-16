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

    bool ok = Initialise();
    std::cout << "[GameServer] Constructor initialise result = "
        << (ok ? "SUCCESS" : "FAILED")
        << " on port " << port << "\n";
}

GameServer::~GameServer() {
    Shutdown();
}

void GameServer::Shutdown() {
    if (netHandle != nullptr) {
        std::cout << "[GameServer] Shutdown on port " << port << "\n";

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
        std::cout << "[GameServer] Initialise failed on port "
            << port << " (netHandle is null)\n";
        return false;
    }

    std::cout << "[GameServer] Initialise success on port "
        << port << "\n";
    return true;
}

bool GameServer::SendGlobalPacket(int msgID) {
    if (!netHandle) {
        std::cout << "[GameServer] SendGlobalPacket(int) failed: netHandle is null on port "
            << port << "\n";
        return false;
    }

    GamePacket packet;
    packet.type = msgID;
    return SendGlobalPacket(packet);
}

bool GameServer::SendGlobalPacket(GamePacket& packet) {
    if (!netHandle) {
        std::cout << "[GameServer] SendGlobalPacket(packet) failed: netHandle is null on port "
            << port << "\n";
        return false;
    }

    ENetPacket* dataPacket = enet_packet_create(&packet, packet.GetTotalSize(), 0);
    if (!dataPacket) {
        std::cout << "[GameServer] SendGlobalPacket(packet) failed: enet_packet_create returned null\n";
        return false;
    }

    enet_host_broadcast(netHandle, 0, dataPacket);
    return true;
}

bool GameServer::SendPeerPacket(GamePacket& packet, int peerMapping) {
    if (!netHandle) {
        std::cout << "[GameServer] SendPeerPacket failed: netHandle is null on port "
            << port << "\n";
        return false;
    }

    if (peerMapping < 0 || peerMapping >= clientMax || connectedPeers.find(peerMapping) == connectedPeers.end()) {
        std::cout << "[GameServer] SendPeerPacket failed: invalid peerMapping "
            << peerMapping << "\n";
        return false;
    }

    ENetPacket* dataPacket = enet_packet_create(&packet, packet.GetTotalSize(), 0);
    if (!dataPacket) {
        std::cout << "[GameServer] SendPeerPacket failed: enet_packet_create returned null\n";
        return false;
    }

    enet_peer_send(connectedPeers[peerMapping], 0, dataPacket);
    return true;
}

void GameServer::UpdateServer() {
    if (!netHandle) {
        std::cout << "[GameServer] UpdateServer skipped: netHandle is null on port "
            << port << "\n";
        return;
    }

    ENetEvent event;
    while (enet_host_service(netHandle, &event, 0) > 0) {
        int type = event.type;
        ENetPeer* p = event.peer;
        int peer = p ? p->incomingPeerID : -1;

        if (type == ENetEventType::ENET_EVENT_TYPE_CONNECT) {
            std::cout << "[GameServer] New client connected on port "
                << port << ", peer " << peer << "\n";
            connectedPeers[peer] = p;
        }
        else if (type == ENetEventType::ENET_EVENT_TYPE_DISCONNECT) {
            std::cout << "[GameServer] Client disconnected on port "
                << port << ", peer " << peer << "\n";
            connectedPeers.erase(peer);
        }
        else if (type == ENetEventType::ENET_EVENT_TYPE_RECEIVE) {
            GamePacket* packet = (GamePacket*)event.packet->data;
            ProcessPacket(packet, peer);
        }

        if (type == ENetEventType::ENET_EVENT_TYPE_RECEIVE && event.packet) {
            enet_packet_destroy(event.packet);
        }
    }
}

void GameServer::Flush() {
    if (!netHandle) {
        std::cout << "[GameServer] Flush skipped: netHandle is null on port "
            << port << "\n";
        return;
    }

    enet_host_flush(netHandle);
}

void GameServer::SetGameWorld(GameWorld& g) {
    gameWorld = &g;
}