#pragma once
#include <entt/entt.hpp>
#include "Components/PoolsComponent.h"
namespace Events {
  struct PoolsStateChangedEvent {
    entt::entity poolEntity;
    components::PoolState newState;
  };
} // namespace Events