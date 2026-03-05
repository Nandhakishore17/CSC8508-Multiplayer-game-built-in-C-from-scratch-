#include "LobbySession.h"
#include <iostream>

using namespace NCL;
using namespace NCL::CSC8503;

LobbySession::LobbySession(bool isHost, int port, const std::string& remoteIP) : host(isHost){

	if (isHost) {
		server = std::make_unique<GameServer>(port, 2);
		server->RegisterPacketHandler(BasicNetworkMessages::Lobby_PlayerReady, this);
	}

	client = std::make_unique<GameClient>();
	client->RegisterPacketHandler(BasicNetworkMessages::Lobby_StartGame, this);
	client->RegisterPacketHandler(BasicNetworkMessages::Lobby_PlayerReady, this);

	const std::string& ip = isHost ? "127.0.0.1" : remoteIP;
	unsigned int a = 127, b = 0, c = 0, d = 1;
	sscanf_s(ip.c_str(), "%u.%u.%u.%u", &a, &b, &c, &d);
	client->Connect(static_cast<uint8_t>(a), static_cast<uint8_t>(b), static_cast<uint8_t>(c), static_cast<uint8_t>(d), port);
}

LobbySession::~LobbySession() {
	if (client) client->Disconnect();
	if (server) server->Shutdown();
}

void LobbySession::Update() {
	if (client) client->UpdateClient();
	if (server) server->UpdateServer();
}

void LobbySession::SendReady(bool ready) {
	LobbyReadyPacket pkt(ready);
	if (client) client->SendPacket(pkt);
}

void LobbySession::SendStart() {
	if (!host || !server) return;
	LobbyStartPacket pkt;
	server->SendGlobalPacket(pkt);
}

bool LobbySession::IsConnected() const {
	return client && client->IsConnected();
}

void LobbySession::ReceivePacket(int type, GamePacket* payload, int source) {
	if (type == BasicNetworkMessages::Lobby_PlayerReady) {
		auto* pkt = static_cast<LobbyReadyPacket*>(payload);
		remoteReady = pkt->ready;
		std::cout << "LobbySession: remote ready = " << remoteReady << "\n";
	}
	else if (type == BasicNetworkMessages::Lobby_StartGame) {
		std::cout << "LobbySession: received start-game signal\n";
		startRequested = true;
	}
}