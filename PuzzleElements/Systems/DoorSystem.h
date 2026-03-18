#pragma once
#include "../Events/PuzzleEvents.h"
#include <entt/entt.hpp>
#include <unordered_map>
#include <Jolt/Jolt.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <vector>
#include "fmod.hpp"

namespace systems {
  class DoorSystem {
  public:
    DoorSystem(entt::registry& r, entt::dispatcher& d, JPH::BodyInterface& BI);
    void Update(float dt);

    void BuildSignalMap();

  private:
    void OnSignal(const Events::PuzzleSignalEvent& e);
    void OnPlayerTouchDoor(entt::entity door, int playerIndex);

    entt::registry& registry;
    entt::dispatcher& dispatcher;
    JPH::BodyInterface& BI;

    // tag map: signalID -> list of entities with that signal
    std::unordered_map<int, std::vector<entt::entity>> signalToDoors;

	FMOD::System* audioSystem = nullptr;

	FMOD::Channel* channel = nullptr;
	FMOD::Sound* doorOpenSound = nullptr;
  };
}
