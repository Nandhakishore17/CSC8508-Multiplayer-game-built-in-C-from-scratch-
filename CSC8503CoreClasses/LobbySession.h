#pragma once
#include "GameServer.h"
#include "GameClient.h"
#include "NetworkBase.h"
#include <string>
#include <functional>

namespace NCL::CSC8503 {
	class LobbySession : public PacketReceiver {
	public:
		using StartCallback = std::function<void()>;

		explicit LobbySession(bool isHost, int port, const std::string& remoteIP = "");

		~LobbySession();

		void Update();

		void SendStart();

		void SendReady(bool ready);

		void SendName(const std::string& name);

		bool RemoteIsReady() const { return remoteReady; }
		bool WantsToStart() const { return startRequested; }
		bool IsConnected() const;
		const std::string& GetRemoteName() const { return remoteName; }

		void SetStartCallback(StartCallback cb) { onStart = std::move(cb); }

		void ReceivePacket(int type, GamePacket* payload, int source) override;

	protected:
		bool host;
		std::unique_ptr<GameServer> server;
		std::unique_ptr<GameClient> client;
		bool remoteReady = false;
		bool startRequested = false;
		std::string remoteName;
		StartCallback onStart;

		std::string localName;
		bool clientConnected = false;
	};
}