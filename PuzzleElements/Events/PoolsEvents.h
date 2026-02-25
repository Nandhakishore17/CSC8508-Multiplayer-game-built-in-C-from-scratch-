#pragma once
#include <entt/entt.hpp>
#include "Components/PoolsComponent.h"

struct PoolsStateChangedEvent {
  entt::entity poolEntity;
  components::PoolState newState;
};