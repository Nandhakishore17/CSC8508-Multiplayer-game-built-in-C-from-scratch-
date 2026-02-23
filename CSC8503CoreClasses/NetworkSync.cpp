#include "NetworkSync.h"
#include "components/transform.hpp"
#include "components/networkObj.hpp"

using namespace NCL;
using namespace CSC8503;
using namespace NCL::Maths;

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
		if (!WriteDeltaPacket(entity, p, stateID)) { // if we fail...
			return WriteFullPacket(entity, p);
		}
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