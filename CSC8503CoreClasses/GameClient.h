#pragma once
#include "NetworkBase.h"
#include <stdint.h>
#include <thread>
#include <atomic>

namespace NCL {
	namespace CSC8503 {
		class GameObject;
		class GameClient : public NetworkBase {
		public:
			GameClient();
			~GameClient();

			bool Connect(uint8_t a, uint8_t b, uint8_t c, uint8_t d, int portNum, int timeoutMs = 5000);
            bool Disconnect();

			void SendPacket(GamePacket&  payload);

			void UpdateClient();

			bool IsConnected() const { return netPeer != nullptr && connected; }
		protected:	
			_ENetPeer* netPeer = nullptr;
			bool connected = false;
		};
	}
}

