#include "NetworkSync.h"
#include "NetworkBase.h"
#include "GameServer.h"
#include "GameClient.h"
#include <iostream>
#include <string>
#include "net-logger.hpp"

#include "components/transform.hpp"
#include "components/networkObj.hpp"
#include "components/color.hpp"

#include "../NCLCoreClasses/Maths.h"
#include "../NCLCoreClasses/Vector.h"
#include "../NCLCoreClasses/Quaternion.h"

#include "../CSC8503/PlayerCharacter.h"

using namespace NCL;
using namespace CSC8503;
using namespace NCL::Maths;
using namespace components;

bool IPTokenise(std::string& rawList, std::vector<unsigned int>& ipreference) {
    std::vector<unsigned int> tokens(4, 0);
	if (sscanf_s(rawList.c_str(), "%u.%u.%u.%u", &tokens[0], &tokens[1], &tokens[2], &tokens[3]) == 4) {
		if ((tokens[0] < 1000 && tokens[1] < 1000 && tokens[2] < 1000 && tokens[3] < 1000)) {
			ipreference = tokens;
			return true;
}
	}
	return false;
}

// manage server and client here

GameClientWrapper::GameClientWrapper(std::string name, int clientID, NCL::Scene& scene)
	: port(NetworkBase::GetDefaultPort()),
	client(),
	clientID(clientID),
	fullPcktReceiver(new FullPacketReceiver(name, scene)),
	shutdownReceiver(new ShutdownPacketReceiver(name)),
	scene(scene),
	wrldReceiver(new WorldDataReceiver(scene)),
	spwnReceiver(new SpawnPacketReceiver(scene)),
	dstryReceiver(new DestroyPacketReceiver(scene))
{
	client.RegisterPacketHandler(Full_State, fullPcktReceiver);
	client.RegisterPacketHandler(Delta_State, fullPcktReceiver);
	client.RegisterPacketHandler(Shutdown, shutdownReceiver);
	client.RegisterPacketHandler(Hello, wrldReceiver);
	client.RegisterPacketHandler(Spawn_Object, spwnReceiver);
	client.RegisterPacketHandler(Destroy_Object, dstryReceiver);
	latestPacketID = 0;
}

bool GameClientWrapper::AttemptConnection(std::string charIP) {
	std::vector<unsigned int> ipSegments;
		
	if (IPTokenise(charIP, ipSegments)) {
		if (ipSegments.size() != 4) {
			NET_INFO("IP Segments are incorrect!");
		}
		else {
			return AttemptConnection(ipSegments[0], ipSegments[1], ipSegments[2], ipSegments[3]);
		}
	}
	return false;
}

bool GameClientWrapper::AttemptConnection(uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
	constexpr int maxRetries = 10;
	constexpr int retryDelayMs = 1000;

	for (int attempt = 0; attempt < maxRetries; ++attempt) {
		bool success = client.Connect(a, b, c, d, port, retryDelayMs);
		if (success) {
			return true;
		}
		NET_DEBUG("CLIENT: Attempt " + std::to_string(attempt + 1) + "/" + std::to_string(maxRetries)
			+ " failed, retrying...\n");
	}
	NET_DEBUG("CLIENT: All connection attempts exhausted.\n");
	return false;
}

void GameClientWrapper::Update() {
	client.UpdateClient();
	SetPacketID(fullPcktReceiver->GetState());
}

void GameClientWrapper::SendStringMessage(std::string msg) {
	StringPacket stringMsg(msg);
	client.SendPacket(stringMsg);
}

void GameClientWrapper::ClientDisconnect() {
	ShutdownPacket end;
	client.SendPacket(end);
	if (client.Disconnect()) {
		NET_DEBUG("Disconnected...\n");
	}
	else {
		NET_DEBUG("Failure: Is not connected\n");
	}
}

void GameClientWrapper::SendGamePacket(ClientPacket c) {
	client.SendPacket(c);
}

GameServerWrapper::GameServerWrapper(std::string name) {
	port = NetworkBase::GetDefaultPort();
	server = std::make_unique<NCL::CSC8503::GameServer>(port, 2);
	clientPacketReceiver = std::make_unique<ClientPacketReceiver>(name);
	dcPacketReceiver = std::make_unique<DCPacketReceiver>();
	server->RegisterPacketHandler(BasicNetworkMessages::Client_State, clientPacketReceiver.get());
	server->RegisterPacketHandler(BasicNetworkMessages::Player_Disconnected, dcPacketReceiver.get());
	highestPacketID = 0;
	highestAck.assign(2, 0);
}

int GameServerWrapper::ReturnAck(int player) {
	if (player < 0 || player >= static_cast<int>(highestAck.size())) return 0;
	return highestAck[player];
}

void GameServerWrapper::Update() { server->UpdateServer(); }

void GameServerWrapper::SendStringMessage(std::string msg) {
	StringPacket serverMsg(msg);
	server->SendGlobalPacket(serverMsg);
}

void GameServerWrapper::SendPacket(GamePacket& p, int player) {
	server->SendPeerPacket(p,player);
}

void GameServerWrapper::SendPacket(GamePacket* p, int player) {
	if (p != nullptr) {
		server->SendPeerPacket(*p, player);
	}
}

void GameServerWrapper::ServerDisconnect() {
	server->Shutdown();
}

bool GameServerWrapper::HasPlayerDisconnected() {
	if (dcPacketReceiver && dcPacketReceiver->GetReceivedDC()) {
		return true;
	}
	return false;
}

void GameServerWrapper::Flush() {
	server->Flush();
}

void FullPacketReceiver::ReceivePacket(int type, GamePacket* payload, int source) {
	if (type == Full_State) {
		FullPacket* fullPacket = (FullPacket*)payload;
		latestID = fullPacket->fullState.stateID;

		auto& registry = scene.getEcs();
		auto view = registry.view<components::NetworkObj>();
		for (auto enttEntity : view) {
			ecs::Entity entity(enttEntity, registry);
			auto& netObj = entity.getComponents<components::NetworkObj>();
			if (netObj.networkID == fullPacket->objectID) {
				NetworkSync::ReadPacket(entity, *payload);
				break;
			}
		}
	}
	else if (type == Delta_State) {
		DeltaPacket* deltaPacket = (DeltaPacket*)payload;

		auto& registry = scene.getEcs();
		auto view = registry.view<components::NetworkObj>();
		for (auto enttEntity : view) {
			ecs::Entity entity(enttEntity, registry);
			auto& netObj = entity.getComponents<components::NetworkObj>();
			if (netObj.networkID == deltaPacket->objectID) {
				NetworkSync::ReadPacket(entity, *payload);
				break;
			}
		}
	}
}

// manage packets here

bool NetworkSync::ReadPacket(ecs::Entity entity, GamePacket& p) {
	if (!entity.isValid() || !entity.hasAllComponents<components::NetworkObj>()) {
		return false;
	}

	if (p.type == Delta_State) {
		return ReadDeltaPacket(entity, (DeltaPacket&)p);
	}

	if (p.type == Full_State) {
		return ReadFullPacket(entity, (FullPacket&)p);
	}
	return false;
}

bool NetworkSync::WritePacket(ecs::Entity entity, GamePacket** p, bool deltaFrame, int stateID) {
	if (!entity.isValid() || !entity.hasAllComponents<components::NetworkObj>()) {
		return false;
	}

	if (deltaFrame) {
		if (WriteDeltaPacket(entity, p, stateID)) { 
			return true;
		}
		return WriteFullPacket(entity, p);
	}
	return WriteFullPacket(entity, p);
}

bool NetworkSync::ReadDeltaPacket(ecs::Entity entity, DeltaPacket& p) {
	auto& netObj = entity.getComponents<components::NetworkObj>();

	if (p.fullID != netObj.lastFullState.stateID) {
		netObj.deltaErrors++;
		return false;
	}

	if (entity.hasAllComponents<components::Transform>()) {
		Vector3 fullPos = netObj.lastFullState.position;
		Quaternion fullOrientation = netObj.lastFullState.orientation;

		fullPos.x += p.pos[0];
		fullPos.y += p.pos[1];
		fullPos.z += p.pos[2];

		fullOrientation.x += ((float)p.orientation[0]) / 127.0f;
		fullOrientation.y += ((float)p.orientation[1]) / 127.0f;
		fullOrientation.z += ((float)p.orientation[2]) / 127.0f;
		fullOrientation.w += ((float)p.orientation[3]) / 127.0f;

		auto& transform = entity.getComponents<components::Transform>();
		auto& localTransform = transform.getLocalMut();
		localTransform.SetPosition(fullPos);
		localTransform.SetOrientation(fullOrientation);
	}

	return true;
}

bool NetworkSync::ReadFullPacket(ecs::Entity entity, FullPacket& p) {
	auto& netObj = entity.getComponents<components::NetworkObj>();

	if (p.fullState.stateID < netObj.lastFullState.stateID) {
		netObj.fullErrors++;
		return false;
	}

	netObj.lastFullState = p.fullState;

	if (entity.hasAllComponents<components::Transform>()) {
		auto& transform = entity.getComponents<components::Transform>();
		auto& localTransform = transform.getLocalMut();
		localTransform.SetPosition(netObj.lastFullState.position);
		localTransform.SetOrientation(netObj.lastFullState.orientation);
	}

	if (entity.hasAllComponents<components::Color>()) {
		entity.getComponents<components::Color>().color = netObj.lastFullState.color;
	}

	netObj.stateHistory.emplace_back(netObj.lastFullState);

	return true;
}

bool NetworkSync::WriteDeltaPacket(ecs::Entity entity, GamePacket** p, int stateID) {
	auto& netObj = entity.getComponents<components::NetworkObj>();

	NetworkState state;
	if (!GetNetworkState(netObj,stateID,state)) {
		return false;
	}

	if (!entity.hasAllComponents<components::Transform>()) {
		return false;
	}

	auto& transform = entity.getComponents<components::Transform>();

	const auto& localTransform = transform.getLocal();

	Vector3 currentPos = localTransform.GetPosition();
	Quaternion currentOrientation = localTransform.GetOrientation();

	Vector3 deltaPos = currentPos - state.position;
	Quaternion deltaOrientation = currentOrientation - state.orientation;

	DeltaPacket* dp = new DeltaPacket();
	dp->fullID = stateID;
	dp->objectID = netObj.networkID;

	dp->pos[0] = (char)deltaPos.x;
	dp->pos[1] = (char)deltaPos.y;
	dp->pos[2] = (char)deltaPos.z;

	dp->orientation[0] = (char)(deltaOrientation.x * 127.0f);
	dp->orientation[1] = (char)(deltaOrientation.y * 127.0f);
	dp->orientation[2] = (char)(deltaOrientation.z * 127.0f);
	dp->orientation[3] = (char)(deltaOrientation.w * 127.0f);

	*p = dp;
	return true;
}

bool NetworkSync::WriteFullPacket(ecs::Entity entity, GamePacket** p) {
	auto& netObj = entity.getComponents<components::NetworkObj>();

	if (!entity.hasAllComponents<components::Transform>()) {
		return false;
	}

	auto& transform = entity.getComponents<components::Transform>();
	const auto& localTransform = transform.getLocal();

	FullPacket* fp = new FullPacket();
	fp->objectID = netObj.networkID;
	fp->fullState.position = localTransform.GetPosition();
	fp->fullState.orientation = localTransform.GetOrientation();
	fp->fullState.stateID = netObj.lastFullState.stateID++;

	if (entity.hasAllComponents<components::Color>()) {
		fp->fullState.color = entity.getComponents<components::Color>().color;
	}

	*p = fp;
	return true;
}

bool NetworkSync::GetNetworkState(const components::NetworkObj& netObj, int stateID, NetworkState& state) {
	for (const auto& historyState : netObj.stateHistory) {
		if (historyState.stateID == stateID) {
			state = historyState;
			return true;
		}
	}
	return false;
}

void NetworkSync::UpdateRegistryStateHistory(ecs::Ecs& registry, int minID) {
	auto view = registry.view<components::NetworkObj>();
	for (auto enttEntity : view) {
		ecs::Entity entity(enttEntity, registry);
		UpdateLocalStateHistory(entity, minID);
	}
}

void NetworkSync::UpdateLocalStateHistory(ecs::Entity entity, int minID) {
	auto& netObj = entity.getComponents<components::NetworkObj>();
	for (auto i = netObj.stateHistory.begin(); i < netObj.stateHistory.end();) {
		if ((*i).stateID < minID) {
			i = netObj.stateHistory.erase(i);
		}
		else {
			++i;
		}
	}
}

NetCodeSession::NetCodeSession(NCL::Scene& scene, bool runningServer, JPH::PhysicsSystem& physics) : scene(scene), physics(physics), runningServer(runningServer), Gclient("client", 1, scene), Gserver(nullptr) {
	if (runningServer) {
		Gserver = std::make_unique<GameServerWrapper>("Host");
		Gclient.ChangeClientID(0);
		this->singleplayer = false;
		lastClientCount++;

		Gserver->SetCallback([this](int peerID, const ClientPacket& packet) {

			if (peerID == 0) {
				NET_DEBUG("SERVER: Ignoring packet from host's own client (peerID=0)\n");
				return;
			}

			if (clientCharacter == nullptr) {
				NET_DEBUG("SERVER: clientCharacter is null - was SetPlayerCharacters called?\n");
				return;
			}
			
			lastClientInput = packet;
			hasClientInput = true;
		});
	}
}

void NetCodeSession::BroadcastSnapshot() {
	ecs::Ecs& registry = scene.getEcs();

	auto view = registry.view<components::NetworkObj>();
	int latestServerPID = Gserver->GetPacketID();

	if (Gserver->GetCount() > lastClientCount) {
		int newClientID = Gserver->GetCount() - 1;
		SendWorldState(scene, newClientID);
		lastClientCount = Gserver->GetCount();
	}
	else {
		for (int i = 0; i < Gserver->GetCount(); i++) { // each connected player
			int playerAck = Gserver->ReturnAck(i);
			int diff = playerAck - latestServerPID;
			int absDiff = std::abs(diff);

			bool delta = (absDiff < 10);

			for (auto enttEntity : view) {
				GamePacket* newPacket = nullptr;
				ecs::Entity entity(enttEntity, registry);
				if (NetworkSync::WritePacket(entity, &newPacket, delta, latestServerPID)) {
					Gserver->SendPacket(newPacket, i);
				}
				delete newPacket;
			}
		}
		Gserver->IteratePacketID();
	}

    if (Gserver && Gserver->GetCount() > 0) {
        Gserver->Flush();
    }
}

void NetCodeSession::BroadcastSpawn(const SpawnPacket& spawnPacket) {
	if (!Gserver) return;
	SpawnPacket pkt = spawnPacket;
	for (int i = 0; i < Gserver->GetCount(); i++) {
		Gserver->SendPacket(pkt, i);
	}
	Gserver->Flush();
}

void NetCodeSession::BroadcastDestroy(int networkID) {
	if (!Gserver) return;
	DestroyPacket pkt;
	pkt.networkID = networkID;
	for (int i = 0; i < Gserver->GetCount(); i++) {
		Gserver->SendPacket(pkt, i);
	}
	Gserver->Flush();
}

void NetCodeSession::SendWorldState(NCL::Scene&, int peerID) {
	WorldDataPacket worldPacket;

	auto& registry = scene.getEcs();
	auto view = registry.view<components::NetworkObj>();

	for (auto enttEntity : view) {
		ecs::Entity entity(enttEntity, registry);

		auto& netObj = entity.getComponents<components::NetworkObj>();
		MeshType mt = netObj.mesh;
		auto& transform = entity.getComponents<components::Transform>();
		const auto& localTransform = transform.getLocal();

		std::string name = "";
		if (entity.hasAllComponents<components::Name>()) {
			name = entity.getComponents<components::Name>().name;
		}
		worldPacket.AddEntity(netObj.networkID, name, localTransform.GetPosition(), localTransform.GetOrientation(), netObj.mesh);
		
		auto& ed = worldPacket.entities[worldPacket.entityCount - 1];
		ed.scale = localTransform.GetScale();

		if (entity.hasAllComponents<components::Color>()) {
			ed.color = entity.getComponents<components::Color>().color;
		}
		else {
			ed.color = NCL::Maths::Vector4(1,1,1,1);
		}
		
		ed.meshType = mt;

		ed.isStatic = true;
		if (entity.hasAllComponents<JPH::BodyID>()) {
			auto& bodyId = entity.getComponents<JPH::BodyID>();
			JPH::BodyLockRead lock(physics.GetBodyLockInterface(), bodyId);
			if (lock.Succeeded()) {
				ed.isStatic = (lock.GetBody().GetMotionType() == JPH::EMotionType::Static);
			}
		}

		if (worldPacket.entityCount >= 64) {
			SendPeerPacket(worldPacket, peerID);
			worldPacket = WorldDataPacket();
		}
	}

	if (worldPacket.entityCount > 0) {
		SendPeerPacket(worldPacket, peerID);
	}
}

void NetCodeSession::SendPeerPacket(GamePacket& packet, int peerID) {
	Gserver->SendPacket(packet, peerID);
}

void NetCodeSession::UpdateAsClient(float dt, InputTracker inputList) {
	ClientPacket newPacket;

	if (inputList.player1) {
		newPacket.buttonstates[0] = 1;
	}

	float len = sqrtf(inputList.moveX * inputList.moveX + inputList.moveZ * inputList.moveZ);
	if (len > 1.0f) {
		inputList.moveX /= len;
		inputList.moveZ /= len;
	}

	if (inputList.moveZ > 0.f) { newPacket.buttonstates[1] = 1; }
	if (inputList.moveZ < 0.f) { newPacket.buttonstates[2] = 1; }
	if (inputList.moveX < 0.f) { newPacket.buttonstates[3] = 1; }
	if (inputList.moveX > 0.f) { newPacket.buttonstates[4] = 1; }

	newPacket.buttonstates[8] = static_cast<char>(inputList.moveX * 127.0f);
	newPacket.buttonstates[9] = static_cast<char>(inputList.moveZ * 127.0f);

	if (inputList.jump) { newPacket.buttonstates[5] = 1; }
	if (inputList.f)    { newPacket.buttonstates[6] = 1; }
	if (inputList.q)    { newPacket.buttonstates[7] = 1; }

	newPacket.lastID = Gclient.GetPacketID();
	Gclient.SendGamePacket(newPacket);
}

bool NetCodeSession::SetupNetworking() {
    if (runningServer && Gserver != nullptr) {
        std::atomic<bool> connected{ false };
        std::atomic<bool> keepRunning{ true };

        std::thread serverConnectionThread([this, &keepRunning]() {
            while (keepRunning) {
                Gserver->Update();
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
        });

        Gclient.SetPort(connectPort);
        connected = Gclient.AttemptConnection(connectIP);

        keepRunning = false;
        if (serverConnectionThread.joinable()) {
            serverConnectionThread.join();
        }

        return connected;
    }

    Gclient.SetPort(connectPort); 
    return Gclient.AttemptConnection(connectIP);
}

bool NetCodeSession::IsConnected() const {
	return Gclient.GetClient().IsConnected();
}

void NetCodeSession::CloseNetworking() {
	if (runningServer) {
		Gserver->ServerDisconnect();
	}
	Gclient.ClientDisconnect();

}

void NetCodeSession::RenderNotifications(float dt) { //todo move this into main menu so that we can have other notifications.
	//for (auto& n : notifications) {
	//	n.timeRemaining -= dt;
	//}

	//std::erase_if(notifications, [](const Notification*& n) { return n->timeRemaining <= 0.0f; });

	//if (notifications.empty()) { return; }

	//const float padding = 10.0f;
	//ImVec2 viewportSize = ImGui::GetMainViewport()->Size();
	//float yOffset = padding;

	//for (size_t i = 0; i < notifications.size(); ++i) {
	//	auto& n = notifications[i];
	//	float alpha = std::min(n.timeRemaining, 1.0f); // fade out in last second

	//	ImGui::SetNextWindowPos(ImVec2(viewportSize.x - padding, yOffset), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
	//	ImGui::SetNextWindowBgAlpha(0.75f * alpha);

	//	std::string windowName = "##notification_" + std::to_string(i);
	//	ImGui::Begin(windowName.c_str(), nullptr,
	//		ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
	//		ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
	//		ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove);

	//	ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.3f, 0.3f, alpha));
	//	ImGui::TextUnformatted(n.message.c_str());
	//	ImGui::PopStyleColor();

	//	yOffset += ImGui::GetWindowHeight() + 4.0f;
	//	ImGui::End();
	//}
}

void NetCodeSession::Update(float dt, InputTracker inputList) {
	if (runningServer) {
		Gserver->Update();

		if (Gserver->HasPlayerDisconnected()) {
			notifications.push_back({ "Player has disconnected.", 5.0f });
			NET_DEBUG("SERVER: Player Disconnect.");
		}

		if (clientCharacter != nullptr && hasClientInput) {
			float moveX = static_cast<float>(static_cast<signed char>(lastClientInput.buttonstates[8])) / 127.0f;
			float moveZ = static_cast<float>(static_cast<signed char>(lastClientInput.buttonstates[9])) / 127.0f;
			bool jump    = lastClientInput.buttonstates[5] != 0;
			bool actionF = lastClientInput.buttonstates[6] != 0;
			bool actionQ = lastClientInput.buttonstates[7] != 0;
			clientCharacter->ApplyNetworkInput(moveX, moveZ, jump, actionF, actionQ);
		}

		BroadcastSnapshot();

	}
	Gclient.Update();
	if (!runningServer) {
		UpdateAsClient(dt, inputList);
	}
}
