#pragma once

struct PoolsStateChangedEvent {
  entt::entity poolEntity;
  PoolState newState;
};