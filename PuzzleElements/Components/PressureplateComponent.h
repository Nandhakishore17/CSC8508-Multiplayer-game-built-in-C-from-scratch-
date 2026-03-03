#pragma once
#include "../ecs/include/ecs/entity.hpp"
#include "Events/PuzzleEvents.h"
namespace components {
  enum class PressurePlateState { 
	Inactive,
	Active,
  };

  struct PressurePlateComponent {
	PressurePlateState state = PressurePlateState::Inactive;
	int signalID = -1;
    float weightThreshold = 20.0f;//min weight to active the pressureplate
    float currentWeight = 0.0f;
	bool isRepeatable = false; // repeatable/once-only plate
	bool isPressed = false;    // is pressed this frame
    float activationRadius = 1.5f;
  };
} // namespace components