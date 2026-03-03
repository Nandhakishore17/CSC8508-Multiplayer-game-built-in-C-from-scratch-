#pragma once
#include <entt/entt.hpp>
#include "Components/PoolsComponent.h"

// tags for system processing
namespace Events {
	struct IsActiveTag {};
	struct NeedsUpdateTag {
            bool dummy = true; 
        };

	struct PuzzleSignalEvent {
		int signalID;
		bool active; 
	};
}

struct PuzzleSignalEvent {
  int signalID;
  bool active; 
};

struct PoolsStateChangedEvent {
  entt::entity entity;
  components::PoolState state;
};

