#pragma once
#include "Events/PuzzleEvents.h"
#include <entt/entt.hpp>
#include <unordered_map>
#include <vector>

namespace systems {
  class CableSystem {
  public:
    CableSystem(entt::registry& r, entt::dispatcher& d);
    void Update(float dt);
    void OnSignal(const Events::PuzzleSignalEvent& e);
    void BuildSignalMap();

  private:
    entt::registry& registry;
    entt::dispatcher& dispatcher;
    std::unordered_map<int, std::vector<entt::entity>> signalToCables;
  };
} // namespace systems