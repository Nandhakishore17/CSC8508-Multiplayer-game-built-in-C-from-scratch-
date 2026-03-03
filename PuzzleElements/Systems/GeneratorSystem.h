#pragma once
#include "Events/PuzzleEvents.h"
#include <entt/entt.hpp>

namespace systems {
  class GeneratorSystem {
  public:
    GeneratorSystem(entt::registry& r, entt::dispatcher& d);
    ~GeneratorSystem() = default;

    void Update(float dt);

  private:
    entt::registry& registry;
    entt::dispatcher& dispatcher;
  };
} // namespace systems