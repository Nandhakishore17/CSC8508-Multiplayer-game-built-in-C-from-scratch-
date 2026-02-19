#pragma once
#include "../NCLCoreClasses/Vector.h"

using namespace NCL::CSC8503;

enum class PlatformState { Inactive, Active, Completed };
enum class PlatformMovementMode { FixedTrack, PlayerControlled };

struct PlatformComponent {
  PlatformState state = PlatformState::Inactive;
  PlatformMovementMode mode = PlatformMovementMode::FixedTrack;

  Vector3 currentPosition;
  float speed;

  // For FixedTrack mode
  Vector3 startPos;
  Vector3 endPos;
  float progress = 0.0f;
  bool movingToEnd = true;

  // For PlayerControlled mode
  Vector3 inputVelocity;

  bool hasPower = false;
  bool puzzleSolved = false;
  int powerSignalID = -1;
  int solveSignalID = -1;
};