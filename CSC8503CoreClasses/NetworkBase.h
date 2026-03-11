#pragma once
struct _ENetHost;
struct _ENetPeer;
struct _ENetEvent;
#include <map>
#include <string>

enum BasicNetworkMessages {
	None,
	Hello,
	Message,
	String_Message,
	Delta_State,	//1 byte per channel since the last state
	Full_State,		//Full transform etc
	Received_State, //received from a client, informs that its received packet n
	Client_State,
	Player_Connected,
	Player_Disconnected,
	Lobby_PlayerReady,
	Lobby_StartGame,
	Lobby_ShareName,
	Spawn_Object,
	Destroy_Object,
	Shutdown
};

struct GamePacket {
	short size;
	short type;

	GamePacket() {
		type		= BasicNetworkMessages::None;
		size		= 0;
	}

	GamePacket(short type) : GamePacket() {
		this->type	= type;
	}

	int GetTotalSize() {
		return sizeof(GamePacket) + size;
	}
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

	int GetAcknowledgementID() {
		return ack;
	}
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

class PacketReceiver {
public:
	virtual void ReceivePacket(int type, GamePacket* payload, int source = -1) = 0;
};

class NetworkBase	{
public:
	static void Initialise();
	static void Destroy();

	static int GetDefaultPort() {
		return 1234;
	}

	void RegisterPacketHandler(int msgID, PacketReceiver* receiver) {
		packetHandlers.insert(std::make_pair(msgID, receiver));
	}
protected:
	NetworkBase();
	~NetworkBase();

	bool ProcessPacket(GamePacket* p, int peerID = -1);

	typedef std::multimap<int, PacketReceiver*>::const_iterator PacketHandlerIterator;

	bool GetPacketHandlers(int msgID, PacketHandlerIterator& first, PacketHandlerIterator& last) const {
		auto range = packetHandlers.equal_range(msgID);

		if (range.first == packetHandlers.end()) {
			return false; //no handlers for this message type!
		}
		first	= range.first;
		last	= range.second;
		return true;
	}

	_ENetHost* netHandle;

	std::multimap<int, PacketReceiver*> packetHandlers;
};