#pragma once
#include <entt/entt.hpp>
// tags for system processing
struct IsActiveTag {};
struct NeedsUpdateTag {};

struct PuzzleSignalEvent {
  int signalID;
  bool active; 
};
