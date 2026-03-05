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
  clientCount = 0;
  netHandle = nullptr;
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
    std::cout << "Failed to create network handle!" << std::endl;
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
        std::cout << "Server: OUT OF BOUNDS CLIENT\n";
        return false;
    }
    ENetPacket* dataPacket = enet_packet_create(&packet, packet.GetTotalSize(), 0);
    enet_peer_send(connectedPeers[peerMapping],0,dataPacket);
    return true;
}

void GameServer::UpdateServer() {
  if (!netHandle) {
    std::cout << "No nethandle..." << std::endl;
    return;
  }
  ENetEvent event;
  while (enet_host_service(netHandle, &event, 0) > 0) {
    int type = event.type;
    ENetPeer* p = event.peer;
    int peer = p->incomingPeerID;

		if (type == ENetEventType::ENET_EVENT_TYPE_CONNECT) {
            std::cout << "Server: New client connected" << std::endl;
			connectedPeers[clientCount] = p;
			clientCount++;
		} 
		else if (type == ENetEventType::ENET_EVENT_TYPE_DISCONNECT) {
		    std::cout << "Server: A client has disconnected" << std::endl;
            for (auto it = connectedPeers.begin(); it != connectedPeers.end(); ++it) {
                if (it->second == p) {
                    connectedPeers.erase(it);
                    break;
                }
            }
		    clientCount--;
			
		}
		else if (type == ENetEventType::ENET_EVENT_TYPE_RECEIVE) {
            GamePacket* packet = (GamePacket*)event.packet->data;
            ProcessPacket(packet, peer);
		}
        enet_packet_destroy(event.packet);
	}
}

void GameServer::Flush() {
    enet_host_flush(netHandle);
}

void GameServer::SetGameWorld(GameWorld& g) { gameWorld = &g; }
