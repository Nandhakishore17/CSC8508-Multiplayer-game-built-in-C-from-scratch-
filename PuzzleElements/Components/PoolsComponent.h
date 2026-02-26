#pragma once
#include "../NCLCoreClasses/Vector.h" 
namespace components {
  enum class PoolState { Inactive, Active, Completed };

  struct PoolsComponent {
    PoolState state = PoolState::Inactive;

    bool hasPower = false;
    bool puzzleSolved = false;
    int powerSignalID = -1;
    int solveSignalID = -1;

    float damagePerSecond;

    // pool bounds for player interaction
    NCL::Maths::Vector3 minBounds;
    NCL::Maths::Vector3 maxBounds;
  };
} // namespace components