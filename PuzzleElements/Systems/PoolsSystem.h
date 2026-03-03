#pragma once
#include "Components/PoolsComponent.h"
#include "Events/PoolsEvents.h"
#include "Events/PuzzleEvents.h"
#include <entt/entt.hpp>
#include <unordered_map>
#include <vector>
namespace systems {
  class PoolsSystem {
  public:
    PoolsSystem(entt::registry& r, entt::dispatcher& d);

    void Update(float dt);
    void BuildSignalMap();

  private:
    void OnSignal(const Events::PuzzleSignalEvent& e);

    entt::registry& registry;
    entt::dispatcher& dispatcher;

    std::unordered_map<int, std::vector<entt::entity>> signalToEntities;
  };
} // namespace systems