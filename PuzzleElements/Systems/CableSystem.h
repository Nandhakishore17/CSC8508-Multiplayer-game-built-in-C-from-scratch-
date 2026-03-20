#pragma once
#include "Events/PuzzleEvents.h"
#include <Jolt/Jolt.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <entt/entt.hpp>
#include <unordered_map>
#include <vector>

namespace systems {
  class CableSystem {
  public:
    CableSystem(entt::registry& r, entt::dispatcher& d, JPH::BodyInterface& BI);
    void Update(float dt);
    void OnSignal(const Events::PuzzleSignalEvent& e);
    void BuildSignalMap();

  private:
    entt::registry& registry;
    entt::dispatcher& dispatcher;
    JPH::BodyInterface& bodyInterface;
    std::unordered_map<int, std::vector<entt::entity>> signalToCables;

    bool prevInteractDown;
  };
} // namespace systems