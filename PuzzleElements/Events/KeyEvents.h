#pragma once
#include <entt/entt.hpp>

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
