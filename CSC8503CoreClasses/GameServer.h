#pragma once
#include "NetworkBase.h"
#include <unordered_map>

struct _ENetPeer;

namespace NCL {
	namespace CSC8503 {
		class GameWorld;
		class GameServer : public NetworkBase {
		public:
			GameServer(int onPort, int maxClients);
			virtual ~GameServer();

			bool Initialise();
			void Shutdown();

			void SetGameWorld(GameWorld &g);

			bool SendGlobalPacket(int msgID);
			bool SendGlobalPacket(GamePacket& packet);

			bool SendPeerPacket(GamePacket& packet, int peerMapping);

			virtual void UpdateServer();
            int GetClientCount() { return clientCount; };

			void Flush();

		protected:
			int			port;
			int			clientMax;
			int			clientCount;
			GameWorld*	gameWorld;

			std::unordered_map<int, _ENetPeer*> connectedPeers;

			int incomingDataRate;
			int outgoingDataRate;
		};
	}
}
