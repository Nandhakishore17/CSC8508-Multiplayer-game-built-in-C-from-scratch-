#pragma once

namespace NCL {
	using namespace Maths;
	namespace CSC8503 {
		class NetworkState	{
		public:
			NetworkState();
			virtual ~NetworkState();

			Vector3		position;
			Quaternion	orientation;
			int			stateID;

			// Add copy assignment operator to fix E0349
			NetworkState& operator=(const NetworkState& other) {
				if (this != &other) {
					position = other.position;
					orientation = other.orientation;
					stateID = other.stateID;
				}
				return *this;
			}
		};
	}
}

