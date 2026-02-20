#pragma once
#include "../ecs/include/ecs/entity.hpp"
#include "Events/PuzzleEvents.h"
namespace components {
  enum class PressureplateState { 
	Inactive,
	Active,
	Completed
  };

  struct PressureplateComponent {
	PressureplateState state = PressureplateState::Inactive;
	int signalID = -1;
	bool isRepeatable = false; // repeatable/once-only plate
	bool isPressed = false;    // is pressed this frame
  };
} // namespace components