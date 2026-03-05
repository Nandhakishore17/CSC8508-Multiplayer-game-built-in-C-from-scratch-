#pragma once
#include "GameObject.h"
#include "NetworkBase.h"
#include "components/transform.hpp"
#include "components/networkObj.hpp"
#include "components/color.hpp"
#include <memory>
#include <iostream>
#include <fstream>
#include "ecs/entity.hpp"
#include "GameServer.h"
#include "GameClient.h"
#include "scene.hpp"


#include <Jolt/Jolt.h>

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyActivationListener.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>

#include <optional>
#include <atomic>
#include <thread>

namespace NCL::CSC8503 {
	class PlayerCharacter;
}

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
		type = Client_State;
		size = sizeof(ClientPacket) - sizeof(GamePacket);
		lastID = 0;
		memset(buttonstates, 0, sizeof(buttonstates));
	}
};

enum class NetMeshType : uint8_t {None = 0, Cube, Capsule, Sphere};

struct EntityData {
	int networkID;
	char nameLength;
	char entityName[64];
	NCL::Maths::Vector3 position;
	NCL::Maths::Quaternion orientation;
	NCL::Maths::Vector3 scale;
	NCL::Maths::Vector4 color;
	NetMeshType meshType;
	bool isStatic;
};

// what needs to be transferred: positions, quaternions, object ids, 
struct WorldDataPacket : public GamePacket {
	int entityCount;
	EntityData entities[64];

	WorldDataPacket() {
		type = Hello;
		entityCount = 0;
		size = sizeof(WorldDataPacket) - sizeof(GamePacket);
	}

	void AddEntity(int netID, const std::string& name, const NCL::Maths::Vector3& pos, const NCL::Maths::Quaternion& orient) {
		if (entityCount < 64) {
			entities[entityCount].networkID = netID;
			entities[entityCount].nameLength = std::min((int)name.length(), 63);
			memcpy(entities[entityCount].entityName, name.c_str(), entities[entityCount].nameLength);
			entities[entityCount].entityName[entities[entityCount].nameLength] = '\0';
			entities[entityCount].position = pos;
			entities[entityCount].orientation = orient;
			entityCount++;
		}
	}
};

struct InputTracker {
	bool player1 = false;
	float moveX = 0;
	float moveZ = 0;
	bool jump = false;
	bool f = false;
	bool q = false;

	void Normalise() {
		float len = sqrtf(moveX * moveX + moveZ * moveZ);
		if (len > 1.0f) {
			moveX /= len;
			moveZ /= len;
		}
	}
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

class WorldDataReceiver : public PacketReceiver { // send over all the network object data
public:
	using EntityCreatedCallback = std::function<void(ecs::Entity&, const EntityData&)>;

	WorldDataReceiver(NCL::Scene& clientScene) : clientScene(clientScene) {}

	void SetEntityCreatedCallback(EntityCreatedCallback cb) { onEntityCreated = std::move(cb); }

	void ReceivePacket(int type, GamePacket* payload, int source) override {
		if (type == Hello) {
			WorldDataPacket* worldPacket = (WorldDataPacket*)payload;

			for (int i = 0; i < worldPacket->entityCount; i++) {
				const EntityData& data = worldPacket->entities[i];

				std::string entityName(data.entityName, data.nameLength);

				ecs::Entity existingEntity = FindEntityByName(entityName);
				if (existingEntity.isValid()) {
					if (!existingEntity.hasAllComponents<components::NetworkObj>()) {
						existingEntity.addComponent<components::NetworkObj>(data.networkID);
					} else {
						existingEntity.getComponents<components::NetworkObj>().networkID = data.networkID;
					}
					auto& netObj = existingEntity.getComponents<components::NetworkObj>();
					netObj.lastFullState.position = data.position;
					netObj.lastFullState.orientation = data.orientation;
					netObj.lastFullState.stateID = 0;
					std::cout << "CLIENT: Skipped duplicate entity '" << entityName << "', assigned networkID " << data.networkID << std::endl;
					continue;
				}

				ecs::Entity newEntity = clientScene.createEntity(entityName);

				newEntity.addComponent<components::NetworkObj>(data.networkID);
				auto& netObj = newEntity.getComponents<components::NetworkObj>();
				netObj.lastFullState.position = data.position;
				netObj.lastFullState.orientation = data.orientation;
				netObj.lastFullState.stateID = 0;

				newEntity.addComponent<components::Transform>();
				auto& transform = newEntity.getComponents<components::Transform>();
				auto& localTransform = transform.getLocalMut();
				localTransform.SetPosition(data.position);
				localTransform.SetOrientation(data.orientation);
				localTransform.SetScale(data.scale);

				newEntity.addComponent<components::Color>(data.color);

				if (onEntityCreated) {
					onEntityCreated(newEntity, data);
				}
			}
			receivedSnapshot = true;

			std::cout << "CLIENT: Received world state with " << worldPacket->entityCount << " entities" << std::endl;
		}
	}

	NCL::Scene& ReturnScene() {
		return clientScene;
	}

	bool CheckForSnapshot() {
		return receivedSnapshot;
	}

protected:
	NCL::Scene& clientScene;
	bool receivedSnapshot = false;
	EntityCreatedCallback onEntityCreated;

	ecs::Entity FindEntityByName(const std::string& name) {
		auto& registry = clientScene.getEcs();
		auto view = registry.view<components::Name>();
		for (auto enttEntity : view) {
			ecs::Entity entity(enttEntity, registry);
			if (entity.getComponents<components::Name>().name == name) {
				return entity;
			}
		}
		return ecs::Entity{};
	}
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
	FullPacketReceiver(std::string name, NCL::Scene& scene) : name(name), scene(scene) {}

	void ReceivePacket(int type, GamePacket* payload, int source);

	int GetState() { return latestID; };

protected:
	std::string name;
	NCL::Scene& scene;
	int latestID = 0;
};

class ClientPacketReceiver : public PacketReceiver {
public:
	using InputApplyCallback = std::function<void(int peerID, const ClientPacket& packet)>;

	ClientPacketReceiver(std::string name) : name(name) {}

	void SetInputCallback(InputApplyCallback cb) { onInputReceived = std::move(cb); }

	void ReceivePacket(int type, GamePacket* payload, int source) override {
		if (type == Client_State) {
			ClientPacket* clientPacket = (ClientPacket*)payload;
			if (onInputReceived) {
				onInputReceived(source, *clientPacket);
			}
		}
	}

protected:
	std::string name;
	InputApplyCallback onInputReceived;
};

class GameClientWrapper {
public:
	GameClientWrapper(std::string name, int clientID, NCL::Scene& scene);
	bool AttemptConnection();
	void Update();
	void ClientDisconnect();
	void SendStringMessage(std::string msg);
	void SendGamePacket(ClientPacket c);
	void SetPacketID(int id) { latestPacketID = id; };
	bool GetPacketID() { return latestPacketID; };
	void ChangeClientID(int newID) { clientID = newID; };

	bool HasServerShutdown() const { return shutdownReceiver->HasReceivedShutdown(); };

	NCL::Scene& GetScene() { return wrldReceiver->ReturnScene(); };

	bool CheckSceneSnapshot() { return wrldReceiver->CheckForSnapshot(); }

	void SetEntityCreatedCallback(WorldDataReceiver::EntityCreatedCallback cb) {
		wrldReceiver->SetEntityCreatedCallback(std::move(cb));
	}

	const NCL::CSC8503::GameClient& GetClient() const { return client; }
protected:
	int port;
	NCL::CSC8503::GameClient client;
	int clientID;

	StringPacketReceiver* strPacketReceiver;
	FullPacketReceiver* fullPcktReceiver;
	ShutdownPacketReceiver* shutdownReceiver;
	WorldDataReceiver* wrldReceiver;

	NCL::Scene& scene;
	int latestPacketID;
};

class GameServerWrapper {
public:
	GameServerWrapper(std::string name);
	
	void Update();
	void SendStringMessage(std::string msg);

	void SendPacket(GamePacket& p, int player);
	void SendPacket(GamePacket* p, int player);

	int GetCount() { return server->GetClientCount(); }
	void ServerDisconnect();

	int ReturnAck(int player) { return highestAck[player]; };
	int GetPacketID() { return highestPacketID; };
	void IteratePacketID() { highestPacketID++; };
	void SetCallback(ClientPacketReceiver::InputApplyCallback input) { clientPacketReceiver->SetInputCallback(input); }

	void Flush();

protected:
	int port;
	std::unique_ptr<NCL::CSC8503::GameServer> server;
	std::unique_ptr<ClientPacketReceiver> clientPacketReceiver;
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
	NetCodeSession(NCL::Scene& scene, bool runningServer, JPH::PhysicsSystem& physics);

	void UpdateAsClient(float dt, InputTracker inputList); //TODO: Abstract inputsinto one formal struct structure, need to do this one Ziyang sends me the list over

	void BroadcastSnapshot();

	void SendWorldState(NCL::Scene& scene, int peerID);
	void SendPeerPacket(GamePacket& packet, int peerID);

	void SetServerStatus(bool state) { runningServer = state; };
	bool GetServerStatus() { return runningServer; };
	bool HasServerShutdown() const { return Gclient.HasServerShutdown(); }

	bool SetupNetworking();
	void CloseNetworking();

	void SetEntityCreatedCallback(WorldDataReceiver::EntityCreatedCallback cb) {
		Gclient.SetEntityCreatedCallback(std::move(cb));
	}

	bool IsConnected() const;

	void SetPlayerCharacters(NCL::CSC8503::PlayerCharacter* hostChar, NCL::CSC8503::PlayerCharacter* clientChar) {
		hostCharacter = hostChar;
		clientCharacter = clientChar;
	}

	void Update(float dt, InputTracker inputList);
protected:
	std::unique_ptr<GameServerWrapper> Gserver;
	GameClientWrapper Gclient; //local client
	bool runningServer;
	bool singleplayer = false;

	NCL::Scene& scene;
	JPH::PhysicsSystem& physics;

	NCL::CSC8503::PlayerCharacter* hostCharacter = nullptr;
	NCL::CSC8503::PlayerCharacter* clientCharacter = nullptr;

	int lastClientCount = 0;
	ClientPacket lastClientInput{};
	bool hasClientInput = false;

	float snapshotTimer = 0.0f;
	float snapshotInterval = 0.05f;
};