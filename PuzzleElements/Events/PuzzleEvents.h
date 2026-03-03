#pragma once
#include <entt/entt.hpp>
#include "Components/PoolsComponent.h"
// tags for system processing
struct IsActiveTag {};
struct NeedsUpdateTag {};

struct PuzzleSignalEvent {
  int signalID;
  bool active; 
};

struct PoolsStateChangedEvent {
  entt::entity entity;
  components::PoolState state;
};
