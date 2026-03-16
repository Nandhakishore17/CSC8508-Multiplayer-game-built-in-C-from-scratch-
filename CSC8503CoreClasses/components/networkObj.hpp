#pragma once

#include "Vector.h"
#include "Quaternion.h"
#include <vector>
#include <cstdint>

namespace NCL::CSC8503 {
	class NetworkState {
	public:
		NetworkState() : stateID(0), color(1, 1, 1, 1) {}

		NCL::Maths::Vector3 position;
		NCL::Maths::Quaternion orientation;
		NCL::Maths::Vector4 color;
		int stateID;
	};
}

namespace components {
	enum class MeshType {
		Cube,
		Sphere,
		Capsule,
		Theta, // these ones are for the custom models if we get them implemented
		Zeta
	};

	struct NetworkObj {
		int networkID = -1;
		int deltaErrors = 0;
		int fullErrors = 0;
		MeshType mesh = MeshType::Cube;

		NCL::CSC8503::NetworkState lastFullState;
		std::vector<NCL::CSC8503::NetworkState> stateHistory;

		NetworkObj() = default;
		explicit NetworkObj(int id) : networkID(id) {}
	};
}