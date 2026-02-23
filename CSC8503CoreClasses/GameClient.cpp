#include "GameClient.h"
#include "enet/enet.h"
#include "net-logger.hpp"

using namespace NCL;
using namespace CSC8503;

GameClient::GameClient() { netHandle = enet_host_create(nullptr, 1, 1, 0, 0); }

GameClient::~GameClient()	{
	if (netPeer != nullptr) {
		enet_host_destroy(netHandle);	
	}
}

bool GameClient::Connect(uint8_t a, uint8_t b, uint8_t c, uint8_t d,
                         int portNum) {
  ENetAddress address;
  address.port = portNum;
  address.host = (d << 24) | (c << 16) | (b << 8) | (a);

  netPeer = enet_host_connect(netHandle, &address, 2, 0);

  return netPeer != nullptr;
}

bool GameClient::Disconnect() {
	if (netPeer != nullptr) {
		enet_peer_disconnect(netPeer,0);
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
    } else if (event.type == ENET_EVENT_TYPE_RECEIVE) {
      NET_DEBUG("Client: Packet received...");
      GamePacket* packet = (GamePacket*)event.packet->data;
      ProcessPacket(packet);
    }
    enet_packet_destroy(event.packet);
  }
}

void GameClient::SendPacket(GamePacket& payload) {
  ENetPacket* dataPacket =
      enet_packet_create(&payload, payload.GetTotalSize(), 0);
  enet_peer_send(netPeer, 0, dataPacket);
}
