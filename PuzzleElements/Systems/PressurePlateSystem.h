#pragma once
#include <entt/entt.hpp>
#include <Jolt/Jolt.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include "Events/PuzzleEvents.h"
namespace systems {
	class PressurePlateSystem {
	public:
          PressurePlateSystem(entt::registry& r, entt::dispatcher& d, JPH::BodyInterface& BI, JPH::PhysicsSystem& PS);

		  void Update(float dt);

	private:
          entt::registry& registry;
          entt::dispatcher& dispatcher;
          JPH::BodyInterface& bodyInterface;
          JPH::PhysicsSystem& physicsSystem;
  };
}