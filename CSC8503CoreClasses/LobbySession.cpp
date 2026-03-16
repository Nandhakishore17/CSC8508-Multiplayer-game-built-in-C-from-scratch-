#include "LobbySession.h"
#include <iostream>

using namespace NCL;
using namespace NCL::CSC8503;

LobbySession::LobbySession(bool isHost, int port, const std::string& remoteIP) : host(isHost){


	std::cout << "[LobbySession] Creating session\n";
	std::cout << "Role: " << (isHost ? "HOST" : "CLIENT") << "\n";
	std::cout << "Port: " << port << "\n";
	std::cout << "Remote IP: " << remoteIP << "\n";

	if (isHost) {
		
		std::cout << "[LobbySession] Starting server...\n";
		
		server = std::make_unique<GameServer>(port, 2);

		std::cout << "[LobbySession] Server started on port " << port << "\n";

		server->RegisterPacketHandler(BasicNetworkMessages::Lobby_PlayerReady, this);
		server->RegisterPacketHandler(BasicNetworkMessages::Lobby_ShareName, this);
	}

	std::cout << "[LobbySession] Creating client...\n";

	client = std::make_unique<GameClient>();
	client->RegisterPacketHandler(BasicNetworkMessages::Lobby_StartGame, this);
	client->RegisterPacketHandler(BasicNetworkMessages::Lobby_PlayerReady, this);
	client->RegisterPacketHandler(BasicNetworkMessages::Lobby_ShareName, this);

	const std::string& ip = isHost ? "127.0.0.1" : remoteIP;
	unsigned int a = 127, b = 0, c = 0, d = 1;
	sscanf_s(ip.c_str(), "%u.%u.%u.%u", &a, &b, &c, &d);

	std::cout << "[LobbySession] Attempting connection to "
		<< (int)a << "." << (int)b << "." << (int)c << "." << (int)d
		<< ":" << port << "\n";

	client->Connect(static_cast<uint8_t>(a), static_cast<uint8_t>(b), static_cast<uint8_t>(c), static_cast<uint8_t>(d), port);
}

LobbySession::~LobbySession() {
	if (client) client->Disconnect();
	if (server) server->Shutdown();
}

void LobbySession::Update() {
	
	std::cout << "[LobbySession] Update tick\n";
	
	if (host && server) {
		server->UpdateServer();

		if (!clientConnected && server->GetClientCount() > 0) {
			
			std::cout << "[LobbySession] Client connected to host\n";
			
			clientConnected = true;
			if (!localName.empty()) {
				LobbyNamePacket pkt(localName);
				server->SendGlobalPacket(pkt);
			}
		}
	}

	if (client) client->UpdateClient();
}

void LobbySession::SendReady(bool ready) {
	
	std::cout << "[LobbySession] Sending READY packet: " << ready << "\n";

	LobbyReadyPacket pkt(ready);
	if (host && server) {
		server->SendGlobalPacket(pkt);
	}
	else if (client) {
		client->SendPacket(pkt);
	}
}

void LobbySession::SendStart() {

	std::cout << "[LobbySession] Host sending START GAME\n";

	if (!host || !server) return;

	LobbyStartPacket pkt;
	server->SendGlobalPacket(pkt);
	server->Flush();
}

void LobbySession::SendName(const std::string& name) {
	
	std::cout << "[LobbySession] Sending player name: " << name << "\n";
	
	localName = name;

	if (host && server) {
		LobbyNamePacket pkt(name);

		server->SendGlobalPacket(pkt);
	}
	else if (client) {
		LobbyNamePacket pkt(name);
		client->SendPacket(pkt);
	}
}

bool LobbySession::IsConnected() const {
	return client && client->IsConnected();
}

void LobbySession::ReceivePacket(int type, GamePacket* payload, int source) {
	
	std::cout << "[LobbySession] Packet received type: " << type
		<< " from source: " << source << "\n";
	
	switch (type) {
	case BasicNetworkMessages::Lobby_PlayerReady:
	{
		auto* pkt = static_cast<LobbyReadyPacket*>(payload);
		remoteReady = pkt->ready;
		std::cout << "LobbySession: remote ready = " << remoteReady << "\n";
		break;
	}
	case BasicNetworkMessages::Lobby_StartGame:
		std::cout << "[LobbySession] START GAME received\n";
		startRequested = true;
		break;
	case BasicNetworkMessages::Lobby_ShareName:
	{
		auto* pkt = static_cast<LobbyNamePacket*>(payload);
		remoteName = pkt->name;
		std::cout << "[LobbySession] Remote player name: " << remoteName << "\n";
		break;
	}
	}
	
}