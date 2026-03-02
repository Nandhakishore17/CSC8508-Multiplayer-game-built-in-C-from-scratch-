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
#include <atomic>
#include <thread>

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
	char	buttonstates[16];
	//0 = Which Character? 0 = Theta, 1 = Zeta
	//1 = W, Move Z += 1
	//2 = S, Move Z -= 1
	//3 = A, Move X += 1
	//4 = D, Move X -= 1
	//5 = Jump, Jump = True - if zeta is selected, check for grounded state
	//6 = F, Theta:GroundSlam, Zeta:FireProjectile
	//7 = E or Q, Zeta:CableTeleport,Theta:Lockdown

	ClientPacket() {
		size = sizeof(ClientPacket);
	}
};

struct InputTracker {
	bool player1 = false;
	float moveX = 0;
	float moveY = 0;
	bool jump = false;
	bool f = false;
	bool q = false;
};

class ShutdownPacketReceiver : public PacketReceiver {
public:
	ShutdownPacketReceiver(std::string name) : name(name), shutdownReceived(false) {}

	void ReceivePacket(int type, GamePacket* payload, int source) override {
		if (type == Shutdown) {
			shutdownReceived = true;
		}
	}

	bool HasReceivedShutdown() const { return shutdownReceived; };

protected:
	std::string name;
	bool shutdownReceived;
};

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


class FullPacketReceiver : public PacketReceiver {
public:
	FullPacketReceiver(std::string name) { this->name = name; }

	void ReceivePacket(int type, GamePacket* payload, int source) {
		if (type == Full_State) {
			FullPacket* fullPacket = (FullPacket*)payload;
			latestID = fullPacket->fullState.stateID;
		}
	}

	int GetState() { return latestID; };

protected:
	std::string name;
	int latestID = 0;
};

class GameClientWrapper {
public:
	GameClientWrapper(std::string name, int clientID);
	bool AttemptConnection();
	void Update();
	void ClientDisconnect();
	void SendStringMessage(std::string msg);
	void SendGamePacket(ClientPacket c);
	void SetPacketID(int id) { latestPacketID = id; };
	bool GetPacketID() { return latestPacketID; };
	void ChangeClientID(int newID) { clientID = newID; };

	bool HasServerShutdown() const { return shutdownReceiver->HasReceivedShutdown(); };

	const NCL::CSC8503::GameClient& GetClient() const { return client; }
protected:
	int port;
	NCL::CSC8503::GameClient client;
	int clientID;

	StringPacketReceiver* strPacketReceiver;
	FullPacketReceiver* fullPcktReceiver;
	ShutdownPacketReceiver* shutdownReceiver;

	int latestPacketID;
};

class GameServerWrapper {
public:
	GameServerWrapper(std::string name);
	
	void Update();
	void SendStringMessage(std::string msg);
	void SendPacket(GamePacket* p, int player);

	int GetCount() { return server->GetClientCount(); }
	bool GetShutdown() { return false; /*(->GetState() == Shutdown);*/ } //TODO once we get the right packet handler set up, get this handled
	void ServerDisconnect();

	int ReturnAck(int player) { return highestAck[player]; };
	int GetPacketID() { return highestPacketID; };
	void IteratePacketID() { highestPacketID++; };
protected:
	int port;
	std::unique_ptr<NCL::CSC8503::GameServer> server;
	std::unique_ptr<StringPacketReceiver> strPacketReceiver;
	int highestPacketID;
	vector<int> highestAck; // 0 - client 1, 1 - client 2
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

	void UpdateAsClient(float dt, InputTracker inputList); //TODO: Abstract inputsinto one formal struct structure, need to do this one Ziyang sends me the list over

	void BroadcastSnapshot();

	void SetServerStatus(bool state) { runningServer = state; };
	bool GetServerStatus() { return runningServer; };
	bool HasServerShutdown() const { return Gclient.HasServerShutdown(); }

	bool SetupNetworking();
	void CloseNetworking();

	bool IsConnected() const;

	void Update(float dt, InputTracker inputList);
protected:
	std::unique_ptr<GameServerWrapper> Gserver;
	GameClientWrapper Gclient; //local client
	bool runningServer;
	bool singleplayer = false;
	NCL::Scene& scene;
};