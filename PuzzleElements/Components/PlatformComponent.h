#pragma once
#include "../NCLCoreClasses/Vector.h"
#include <vector>
#include <set>
namespace components {
  enum class PlatformState { Inactive, Active, Completed };
  enum class PlatformMovementMode { FixedTrack, PlayerControlled };

  struct PlatformComponent {
    PlatformState state = PlatformState::Inactive;
    PlatformMovementMode mode = PlatformMovementMode::FixedTrack;

    NCL::Maths::Vector3 currentPosition;
    float speed;

    // For FixedTrack mode
    std::vector<NCL::Maths::Vector3> waypoints;
    int currentWaypointIndex = 0;
    bool loop = false;      
    bool pingPong = true; 
    bool forward = true;   

    // For PlayerControlled mode
    NCL::Maths::Vector3 inputVelocity;

    bool hasPower = false;
    bool puzzleSolved = false;

    // signal listeners
    std::vector<int> powerSignalIDs;
    int solveSignalID = -1;
    std::set<int> linkedSignalIDs;
    int requiredSignals = 0; // number of signals required
  };
} // namespace components