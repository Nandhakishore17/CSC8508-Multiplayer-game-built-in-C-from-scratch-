#pragma once
struct _ENetHost;
struct _ENetPeer;
struct _ENetEvent;
#include "../components/networkObj.hpp"
#include <map>
#include <string>

enum BasicNetworkMessages {
  None,
  Hello,
  Message,
  String_Message,
  Delta_State,    // 1 byte per channel since the last state
  Full_State,     // Full transform etc
  Received_State, // received from a client, informs that its received packet n
  Client_State,
  Player_Connected,
  Player_Disconnected,
  Player_Health,
  Lobby_PlayerReady,
  Lobby_StartGame,
  Lobby_ShareName,
  Spawn_Object,
  Destroy_Object,
  Level_Change,
  Shutdown
};

struct GamePacket {

  short size;
  short type;

  GamePacket() {
    type = BasicNetworkMessages::None;
    size = 0;
  }

  GamePacket(short type) : GamePacket() { this->type = type; }

  int GetTotalSize() { return sizeof(GamePacket) + size; }
};

struct StringPacket : public GamePacket {
  char stringData[256];

  StringPacket(const std::string& message) {
    type = BasicNetworkMessages::String_Message;
    size = (short)message.length();

    memcpy(stringData, message.data(), size);
  };

  std::string GetStringFromData() {
    std::string realString(stringData);
    realString.resize(size);
    return realString;
  }
};

struct ShutdownPacket : public GamePacket {
  ShutdownPacket() {
    type = BasicNetworkMessages::Shutdown;
    size = sizeof(ShutdownPacket) - sizeof(GamePacket);
  }
};

struct AckPacket : public GamePacket {
  int ack;

  AckPacket(int acknowledgement) {
    type = BasicNetworkMessages::Received_State;
    size = sizeof(acknowledgement);

    ack = acknowledgement;
  }

  int GetAcknowledgementID() { return ack; }
};

struct LobbyReadyPacket : public GamePacket {
  bool ready;

  LobbyReadyPacket(bool isReady) {
    type = BasicNetworkMessages::Lobby_PlayerReady;
    size = sizeof(LobbyReadyPacket) - sizeof(GamePacket);
    ready = isReady;
  }
};

struct LobbyStartPacket : public GamePacket {
  LobbyStartPacket() {
    type = BasicNetworkMessages::Lobby_StartGame;
    size = sizeof(LobbyStartPacket) - sizeof(GamePacket);
  }
};

struct LobbyNamePacket : public GamePacket {
  char name[64];

  LobbyNamePacket(const std::string& playerName) {
    type = BasicNetworkMessages::Lobby_ShareName;
    size = sizeof(LobbyNamePacket) - sizeof(GamePacket);
    memset(name, 0, sizeof(name));
    strncpy_s(name, playerName.c_str(), sizeof(name) - 1);
  }
};

struct PlayerDCPacket : public GamePacket {
  PlayerDCPacket() {
    type = BasicNetworkMessages::Player_Disconnected;
    size = sizeof(PlayerDCPacket) - sizeof(GamePacket);
  }
};

struct FullPacket : public GamePacket {
  int objectID;
  NCL::CSC8503::NetworkState fullState;

  FullPacket() {
    type = Full_State;
    size = sizeof(FullPacket) - sizeof(GamePacket);
  }
};

struct DeltaPacket : public GamePacket {
  int fullID;
  int objectID;
  char pos[3];
  char orientation[4];

  DeltaPacket() {
    type = Delta_State;
    size = sizeof(DeltaPacket) - sizeof(GamePacket);
  }
};

struct ClientPacket : public GamePacket {
  // 0 = Which Character? 0 = Theta, 1 = Zeta
  // 1 = W, Move Z += 1
  // 2 = S, Move Z -= 1
  // 3 = A, Move Y += 1
  // 4 = D, Move Y -= 1
  // 5 = Jump, Jump = True - if zeta is selected, check for grounded state
  // 6 = F, Theta:GroundSlam, Zeta:FireProjectile
  // 7 = E or Q, Zeta:CableTeleport,Theta:Lockdown
  // 8 and 9 = MoveX and MoveZ values
  int lastID;
  char buttonstates[16];

  ClientPacket() {
    type = Client_State;
    size = sizeof(ClientPacket) - sizeof(GamePacket);
    lastID = 0;
    memset(buttonstates, 0, sizeof(buttonstates));
  }
};

enum class NetMeshType : uint8_t { None = 0, Cube, Capsule, Sphere };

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

  void AddEntity(int netID, const std::string& name,
                 const NCL::Maths::Vector3& pos,
                 const NCL::Maths::Quaternion& orient,
                 components::MeshType mesh) {
    if (entityCount < 64) {
      entities[entityCount].networkID = netID;
      entities[entityCount].nameLength = std::min((int)name.length(), 63);
      memcpy(entities[entityCount].entityName, name.c_str(),
             entities[entityCount].nameLength);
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

// Player health packet (new)
struct PlayerHealthPacket : public GamePacket {
  int networkID;
  float currentHealth;
  float maxHealth;

  PlayerHealthPacket() {
    type = BasicNetworkMessages::Player_Health;
    size = sizeof(PlayerHealthPacket) - sizeof(GamePacket);
    networkID = -1;
    currentHealth = 0.0f;
    maxHealth = 100.0f;
  }
};

struct LevelChangePacket : public GamePacket {
  int nextLevelState;

  LevelChangePacket(int state = 0) {
    type = BasicNetworkMessages::Level_Change;
    size = sizeof(LevelChangePacket) - sizeof(GamePacket);
    nextLevelState = state;
  }
};

class PacketReceiver {
public:
  virtual void ReceivePacket(int type, GamePacket* payload,
                             int source = -1) = 0;
};

class NetworkBase {
public:
  static void Initialise();
  static void Destroy();

  static int GetDefaultPort() { return 1234; }

  void RegisterPacketHandler(int msgID, PacketReceiver* receiver) {
    packetHandlers.insert(std::make_pair(msgID, receiver));
  }

protected:
  NetworkBase();
  ~NetworkBase();

  bool ProcessPacket(GamePacket* p, int peerID = -1);

  typedef std::multimap<int, PacketReceiver*>::const_iterator
      PacketHandlerIterator;

  bool GetPacketHandlers(int msgID, PacketHandlerIterator& first,
                         PacketHandlerIterator& last) const {
    auto range = packetHandlers.equal_range(msgID);

    if (range.first == packetHandlers.end()) {
      return false; // no handlers for this message type!
    }
    first = range.first;
    last = range.second;
    return true;
  }

  _ENetHost* netHandle;

  std::multimap<int, PacketReceiver*> packetHandlers;
};