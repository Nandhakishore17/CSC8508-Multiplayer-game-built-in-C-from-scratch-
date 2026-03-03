#pragma once
#include "../Events/PuzzleEvents.h"
#include <Jolt/Jolt.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <entt/entt.hpp>
namespace systems {
  class PlatformSystem {
  public:
    PlatformSystem(entt::registry& r, entt::dispatcher& d, JPH::BodyInterface& bodyInterface);

    void Update(float dt);

    void BuildSignalMap();

  private:
    void OnSignal(const Events::PuzzleSignalEvent& e);

    entt::registry& registry;
    entt::dispatcher& dispatcher;
    JPH::BodyInterface& bodyInterface;

    std::unordered_map<int, std::vector<entt::entity>> signalToPlatforms;
  };
} // namespace systems