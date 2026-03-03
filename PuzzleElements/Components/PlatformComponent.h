#pragma once
#include "../NCLCoreClasses/Vector.h"

namespace components {
  enum class PlatformState { Inactive, Active, Completed };
  enum class PlatformMovementMode { FixedTrack, PlayerControlled };

  struct PlatformComponent {
    PlatformState state = PlatformState::Inactive;
    PlatformMovementMode mode = PlatformMovementMode::FixedTrack;

    NCL::Maths::Vector3 currentPosition;
    float speed;

    // For FixedTrack mode
    NCL::Maths::Vector3 startPos;
    NCL::Maths::Vector3 endPos;
    float progress = 0.0f;
    bool movingToEnd = true;

    // For PlayerControlled mode
    NCL::Maths::Vector3 inputVelocity;

    bool hasPower = false;
    bool puzzleSolved = false;
    int powerSignalID = -1;
    int solveSignalID = -1;
  };
} // namespace components