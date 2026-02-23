#pragma once
#include <entt/entt.hpp>

struct DoorOpenEvent {
  entt::entity Door;
};

struct DoorClosedEvent {
  entt::entity Door;
};

struct FinishTheLevel {
  entt::entity Door;
  entt::entity Player;
};