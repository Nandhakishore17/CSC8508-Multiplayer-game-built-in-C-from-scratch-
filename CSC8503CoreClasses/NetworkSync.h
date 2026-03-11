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
#include "../loggers/net-logger.hpp"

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
	components::MeshType meshType;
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

	void AddEntity(int netID, const std::string& name, const NCL::Maths::Vector3& pos, const NCL::Maths::Quaternion& orient, components::MeshType mesh) {
		if (entityCount < 64) {
			entities[entityCount].networkID = netID;
			entities[entityCount].nameLength = std::min((int)name.length(), 63);
			memcpy(entities[entityCount].entityName, name.c_str(), entities[entityCount].nameLength);
			entities[entityCount].entityName[entities[entityCount].nameLength] = '\0';
			entities[entityCount].position = pos;
			entities[entityCount].orientation = orient;
			entities[entityCount].meshType = mesh;
			entityCount++;
		}
	}
};


struct SpawnPacket : public GamePacket {
	int networkID; // TODO rework packet so that it takes up less space
	NCL::Maths::Vector3 position;
	NCL::Maths::Quaternion orientation;
	NCL::Maths::Vector3 scale;
	NCL::Maths::Vector4 color;
	components::MeshType meshType;

	SpawnPacket() {
		type = BasicNetworkMessages::Spawn_Object;
		size = sizeof(SpawnPacket) - sizeof(GamePacket);
	}
};

struct DestroyPacket : public GamePacket {
	int networkID;

	DestroyPacket() {
		type = BasicNetworkMessages::Destroy_Object;
		size = sizeof(DestroyPacket) - sizeof(GamePacket);
		networkID = -1;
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
					NET_INFO(std::string("CLIENT: Skipped duplicate entity '") + entityName + "', assigned networkID " + std::to_string(data.networkID));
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

			NET_INFO(std::string("CLIENT: Received world state with " + std::to_string(worldPacket->entityCount) + " entities"));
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

class SpawnPacketReceiver : public PacketReceiver {
public:
	using SpawnCallback = std::function<void(const SpawnPacket&)>;

	SpawnPacketReceiver(NCL::Scene& scene) : scene(scene) {}

	void SetSpawnCallback(SpawnCallback cb) { onSpawn = std::move(cb); }

	void ReceivePacket(int type, GamePacket* payload, int source) override {
		if (type == Spawn_Object) {
			SpawnPacket* spawnPacket = (SpawnPacket*)payload;

			auto& registry = scene.getEcs();
			auto view = registry.view<components::NetworkObj>();
			for (auto enttEntity : view) {
				auto& netObj = registry.get<components::NetworkObj>(enttEntity);
				if (netObj.networkID == spawnPacket->networkID) { // this will need to be revised
					return;
				}
			}

			ecs::Entity newEntity = scene.createEntity("SpawnedObj_" + std::to_string(spawnPacket->networkID));
			newEntity.addComponent<components::NetworkObj>(spawnPacket->networkID);
			auto& netObj = newEntity.getComponents<components::NetworkObj>();
			netObj.mesh = spawnPacket->meshType;
			netObj.lastFullState.position = spawnPacket->position;
			netObj.lastFullState.orientation = spawnPacket->orientation;
			netObj.lastFullState.stateID = 0;

			auto& transform = newEntity.addComponent<components::Transform>();
			transform.getLocalMut()
				.SetPosition(spawnPacket->position)
				.SetOrientation(spawnPacket->orientation)
				.SetScale(spawnPacket->scale);

			newEntity.addComponent<components::Color>(spawnPacket->color);

			if (onSpawn) {
				onSpawn(*spawnPacket);
			}
		}
	}

protected:
	NCL::Scene& scene;
	SpawnCallback onSpawn;
};

class DestroyPacketReceiver : public PacketReceiver {
public:
	DestroyPacketReceiver(NCL::Scene& scene) : scene(scene) {}

	void ReceivePacket(int type, GamePacket* payload, int source) override {
		if (type == Destroy_Object) {
			DestroyPacket* destroyPacket = (DestroyPacket*)payload;

			auto& registry = scene.getEcs();
			auto view = registry.view<components::NetworkObj>();
			for (auto enttEntity : view) {
				auto& netObj = registry.get<components::NetworkObj>(enttEntity);
				if (netObj.networkID == destroyPacket->networkID) {
					registry.destroy(enttEntity);
					return;
				}
			}
		}
	}

protected:
	NCL::Scene& scene;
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

class DCPacketReceiver : public PacketReceiver {
public:
	DCPacketReceiver() {}

	void ReceivePacket(int type, GamePacket* payload, int source) {
		if (type == Player_Disconnected) {
			receivedDC = true;
		}
	}

	bool GetReceivedDC() { return receivedDC; }

protected:
	bool receivedDC = false;
};

class GameClientWrapper {
public:
	GameClientWrapper(std::string name, int clientID, NCL::Scene& scene);
	bool AttemptConnection(uint8_t a, uint8_t b, uint8_t c, uint8_t d);
	bool AttemptConnection(std::string charIP);

	void Update();
	void ClientDisconnect();
	void SendStringMessage(std::string msg);
	void SendGamePacket(ClientPacket c);
	void SetPacketID(int id) { latestPacketID = id; };
	int GetPacketID() { return latestPacketID; };
	void ChangeClientID(int newID) { clientID = newID; };
	void SetPort(int p) { port = p; }

	bool HasServerShutdown() const { return shutdownReceiver->HasReceivedShutdown(); };

	NCL::Scene& GetScene() { return wrldReceiver->ReturnScene(); };

	bool CheckSceneSnapshot() { return wrldReceiver->CheckForSnapshot(); }

	void SetEntityCreatedCallback(WorldDataReceiver::EntityCreatedCallback cb) {
		wrldReceiver->SetEntityCreatedCallback(std::move(cb));
	}

	SpawnPacketReceiver* accessSpawn() { return spwnReceiver; }

	const NCL::CSC8503::GameClient& GetClient() const { return client; }
protected:
	int port;
	NCL::CSC8503::GameClient client;
	int clientID;

	FullPacketReceiver* fullPcktReceiver;
	ShutdownPacketReceiver* shutdownReceiver;
	WorldDataReceiver* wrldReceiver;
	SpawnPacketReceiver* spwnReceiver;
	DestroyPacketReceiver* dstryReceiver;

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

	int ReturnAck(int player);

	int GetPacketID() { return highestPacketID; };
	void IteratePacketID() { highestPacketID++; };
	void SetCallback(ClientPacketReceiver::InputApplyCallback input) { clientPacketReceiver->SetInputCallback(input); }

	void Flush();

protected:
	int port;
	std::unique_ptr<NCL::CSC8503::GameServer> server;
	std::unique_ptr<ClientPacketReceiver> clientPacketReceiver;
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

	void BroadcastSpawn(const SpawnPacket& spawnPacket);
	void BroadcastDestroy(int networkID);

	void SendWorldState(NCL::Scene& scene, int peerID);
	void SendPeerPacket(GamePacket& packet, int peerID);

	void SetServerStatus(bool state) { runningServer = state; };
	bool GetServerStatus() { return runningServer; };
	bool HasServerShutdown() const { return Gclient.HasServerShutdown(); }

	bool SetupNetworking();
	void CloseNetworking();

	void SetPort(int port) { connectPort = port; }
	void SetHostIP(const std::string& ip) { connectIP = ip; }

	void SetEntityCreatedCallback(WorldDataReceiver::EntityCreatedCallback cb) {
		Gclient.SetEntityCreatedCallback(std::move(cb));
	}

	// Allows setting a callback for SpawnPacket reception on the client
	void SetSpawnCallback(SpawnPacketReceiver::SpawnCallback cb) {
		Gclient.accessSpawn()->SetSpawnCallback(std::move(cb));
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

	int connectPort = NetworkBase::GetDefaultPort();
	std::string connectIP = "127.0.0.1";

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