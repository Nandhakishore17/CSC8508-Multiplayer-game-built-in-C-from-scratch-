#pragma once
#include <entt/entt.hpp>
namespace Events {
  struct ButtonPressedEvent {
    entt::entity button;
  };

  struct ButtonReleasedEvent {
    entt::entity button;
  };
} // namespace Events