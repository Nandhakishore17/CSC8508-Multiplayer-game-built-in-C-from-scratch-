#pragma once

#include "Vector.h"
#include "Quaternion.h"
#include <vector>
#include <cstdint>

namespace NCL::CSC8503 {
	class NetworkState {
	public:
		NetworkState() : stateID(0) {}

		NCL::Maths::Vector3 position;
		NCL::Maths::Quaternion orientation;
		int stateID;
	};
}

namespace components {
	struct NetworkObj {
		int networkID = -1;
		int deltaErrors = 0;
		int fullErrors = 0;

		NCL::CSC8503::NetworkState lastFullState;
		std::vector<NCL::CSC8503::NetworkState> stateHistory;

		NetworkObj() = default;
		explicit NetworkObj(int id) : networkID(id) {}
	};
}