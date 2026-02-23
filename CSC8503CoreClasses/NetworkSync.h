#pragma once
#include "GameObject.h"
#include "NetworkBase.h"
#include "NetworkState.h"
#include "components/transform.hpp"
#include "components/networkObj.hpp"
#include <memory>
#include "ecs/entity.hpp"

namespace NCL::CSC8503 {
	class GameObject;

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
		char	buttonstates[8];

		ClientPacket() {
			size = sizeof(ClientPacket);
		}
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

		static bool GetNetworkState(const components::NetworkObj& netObj, int stateID, NetworkState& state);
	};
}