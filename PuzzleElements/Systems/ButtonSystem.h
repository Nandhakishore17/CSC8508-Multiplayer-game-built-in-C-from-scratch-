#pragma once
#include <entt/entt.hpp>
#include "../Events/PuzzleEvents.h"

class ButtonSystem {
public:
  ButtonSystem(entt::registry& r, entt::dispatcher& d);

  void Update(float dt);

private:
  entt::registry& registry;
  entt::dispatcher& dispatcher;
};
