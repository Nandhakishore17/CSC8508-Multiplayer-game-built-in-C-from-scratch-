#pragma once
#include "../Events/PuzzleEvents.h"
#include <entt/entt.hpp>
namespace systems {
  class KeySystem {
  public:
    KeySystem(entt::registry& r, entt::dispatcher& d);

    void Update(float dt);

  private:
    entt::registry& registry;
    entt::dispatcher& dispatcher;
  };
} // namespace systems