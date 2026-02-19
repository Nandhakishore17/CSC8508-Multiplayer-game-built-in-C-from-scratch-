#pragma once
#include "../Events/PuzzleEvents.h"
#include <entt/entt.hpp>
#include <unordered_map>
#include <vector>

class DoorSystem {
public:
  DoorSystem(entt::registry& r, entt::dispatcher& d);
  void Update(float dt);

  void BuildSignalMap();

private:
  void OnSignal(const PuzzleSignalEvent& e);

  entt::registry& registry;
  entt::dispatcher& dispatcher;

  // tag map: signalID -> list of entities with that signal
  std::unordered_map<int, std::vector<entt::entity>> signalToDoors;
};