#pragma once
#include "Components/PoolsComponent.h"
#include "Events/PuzzleEvents.h"
#include <entt/entt.hpp>
#include <unordered_map>
#include <vector>

class PoolsSystem {
public:
  PoolsSystem(entt::registry& r, entt::dispatcher& d);

  void Update(float dt);
  void BuildSignalMap();

private:
  void OnSignal(const PuzzleSignalEvent& e);

  entt::registry& registry;
  entt::dispatcher& dispatcher;

  std::unordered_map<int, std::vector<entt::entity>> signalToEntities;
};