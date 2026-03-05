#pragma once
#include <entt/entt.hpp>
namespace Events {
  struct PressurePlatePressedEvent {
    entt::entity pressureplate;
  };

  struct PressurePlateReleasedEvent {
    entt::entity pressureplate;
  };
} // namespace Events