#pragma once
#include <entt/entt.hpp>

struct ButtonPressedEvent {
  entt::entity button;
};

struct ButtonReleasedEvent {
  entt::entity button;
};
