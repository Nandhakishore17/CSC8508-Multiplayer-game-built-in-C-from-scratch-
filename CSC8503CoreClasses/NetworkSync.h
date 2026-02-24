#pragma once
#include "GameObject.h"
#include "NetworkBase.h"
#include "components/transform.hpp"
#include "components/networkObj.hpp"
#include <memory>
#include <iostream>
#include <fstream>
#include "ecs/entity.hpp"
#include "GameServer.h"
#include "GameClient.h"
#include "scene.hpp"
#include <optional>

class StringPacketReceiver : public PacketReceiver {
public:
	StringPacketReceiver(std::string name) { this->name = name; }

	void ReceivePacket(int type, GamePacket* payload, int source) {

		if (type == String_Message) {
			StringPacket* realPacket = (StringPacket*)payload;

			std::string msg = realPacket->GetStringFromData();

			std::vector<std::string> msgList = tokenise(msg, " ");
			// if it contains SAVE, then store the next word of the line as a username within it

			if (findToken(msgList, "--SAVE") && msgList.size() > 1) {
				std::string token = returnToken(msgList, "--SAVE");
				float time = 0.f;
				std::ofstream scoreboard("scoreboard.txt", std::ios_base::app | std::ios_base::out);
				scoreboard << token << "," << time;
				scoreboard.close();
			}

			std::cout << name << " - received message: " << msg << std::endl;
		}
	}

	std::vector<std::string> tokenise(std::string& rawList, std::string delim);
	bool findToken(std::vector<std::string> tokens, const std::string& option);
	const std::string& returnToken(std::vector<std::string>& tokens, const std::string& option);

protected:
	std::string name;
};

class GameStatePacketReceiver : public PacketReceiver {
public:
	GameStatePacketReceiver(std::string name) { this->name = name; }

	void ReceivePacket(int type, GamePacket* payload, int source) {
		if (type == Delta_State) {
			// TODO fill in the function
		}

		if (type == Full_State) {
			// TODO 
		}
	}

protected:
	std::string name;
};



class GameClientWrapper {
public:
	GameClientWrapper(std::string name);
	bool AttemptConnection();
	void Update();
	void ClientDisconnect();
	void SendStringMessage(std::string msg);
protected:
	int port;
	NCL::CSC8503::GameClient client;
	StringPacketReceiver* strPacketReceiver;
	int latestPacketID;
};

class GameServerWrapper {
public:
	GameServerWrapper(std::string name);
	void Update();
	void SendStringMessage(std::string msg);
	int GetCount() { return server.GetClientCount(); }
	bool GetState() { return false; /*(->GetState() == Shutdown);*/ } //TODO once we get the right packet handler set up, get this handled
	void ServerDisconnect();
protected:
	int port;
	NCL::CSC8503::GameServer server;
	StringPacketReceiver* strPacketReceiver;
	int highestPacketID;
};

struct FullPacket : public GamePacket {
	int	objectID;
	NCL::CSC8503::NetworkState fullState;

	FullPacket() {
		type = Full_State;
		size = sizeof(FullPacket) - sizeof(GamePacket);
	}
};

struct DeltaPacket : public GamePacket {
	int		fullID;
	int		objectID;
	char	pos[3];
	char	orientation[4];

	DeltaPacket() {
		type = Delta_State;
		size = sizeof(DeltaPacket) - sizeof(GamePacket);
	}
};

struct ClientPacket : public GamePacket {
	int		lastID;
	char	buttonstates[8];

	ClientPacket() {
		size = sizeof(ClientPacket);
	}
};

class NetworkSync {
public:
	static bool ReadPacket(ecs::Entity entity, GamePacket& p);
	static bool WritePacket(ecs::Entity entity, GamePacket** p, bool deltaFrame, int stateID);
	static void UpdateRegistryStateHistory(ecs::Ecs& registry, int minID);
	static void UpdateLocalStateHistory(ecs::Entity entity, int minID);
private:
	static bool ReadDeltaPacket(ecs::Entity entity, DeltaPacket& p);
	static bool ReadFullPacket(ecs::Entity entity, FullPacket& p);

	static bool WriteDeltaPacket(ecs::Entity entity, GamePacket** p, int stateID);
	static bool WriteFullPacket(ecs::Entity entity, GamePacket** p);

	static bool GetNetworkState(const components::NetworkObj& netObj, int stateID, NCL::CSC8503::NetworkState& state);
};

class NetCodeSession {
public:
	NetCodeSession(NCL::Scene& scene, bool runningServer);

	void UpdateAsClient(float dt);

	void BroadcastSnapshot();

	void SetupNetworking();
	void CloseNetworking();
protected:
	std::optional<GameServerWrapper> server;
	GameClientWrapper client;
	bool runningServer;

	NCL::Scene& scene;
};