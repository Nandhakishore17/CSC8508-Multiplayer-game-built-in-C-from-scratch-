#pragma once
#include <entt/entt.hpp>
namespace Events {
  struct KeyPickedEvent {
    entt::entity key;
    entt::entity player;
  };

  struct KeyDroppedEvent {
    entt::entity key;
  };

  struct KeyUsedEvent {
    entt::entity key;
    entt::entity door;
  };
} // namespace Events