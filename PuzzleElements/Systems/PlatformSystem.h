#pragma once
#include "../Events/PuzzleEvents.h"
#include <entt/entt.hpp>
namespace systems {
  class PlatformSystem {
  public:
    PlatformSystem(entt::registry& r, entt::dispatcher& d);

    void Update(float dt);

    void BuildSignalMap();

  private:
    void OnSignal(const Events::PuzzleSignalEvent& e);

    entt::registry& registry;
    entt::dispatcher& dispatcher;

    std::unordered_map<int, std::vector<entt::entity>> signalToPlatforms;
  };
} // namespace systems