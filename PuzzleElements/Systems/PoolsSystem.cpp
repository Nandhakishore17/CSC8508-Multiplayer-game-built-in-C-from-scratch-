#include "PoolsSystem.h"

using namespace components;
using namespace Events;
using namespace systems;

PoolsSystem::PoolsSystem(entt::registry& r, entt::dispatcher& d)
    : registry(r), dispatcher(d) {
  dispatcher.sink<PuzzleSignalEvent>().connect<&PoolsSystem::OnSignal>(*this);
}

void PoolsSystem::BuildSignalMap() {
  signalToEntities.clear();
  auto view = registry.view<PoolsComponent>();
  for (auto entity : view) {
    auto& pool = view.get<PoolsComponent>(entity);
    if (pool.powerSignalID != -1)
      signalToEntities[pool.powerSignalID].push_back(entity);
    if (pool.solveSignalID != -1)
      signalToEntities[pool.solveSignalID].push_back(entity);
  }
}

void PoolsSystem::OnSignal(const PuzzleSignalEvent& e) {
  auto it = signalToEntities.find(e.signalID);
  if (it != signalToEntities.end()) {
    for (auto entity : it->second) {
      auto& pool = registry.get<PoolsComponent>(entity);

      if (pool.powerSignalID == e.signalID) {
        pool.hasPower = e.active;
      }

      if (pool.solveSignalID == e.signalID && e.active) {
        pool.puzzleSolved = true;
      }

      if (!registry.all_of<NeedsUpdateTag>(entity)) {
        registry.emplace<NeedsUpdateTag>(entity);
      }
    }
  }
}

void PoolsSystem::Update(float dt) {
  auto view = registry.view<PoolsComponent, NeedsUpdateTag>();

  view.each([&](auto entity, PoolsComponent& pool,NeedsUpdateTag& needs) {
    PoolState oldState = pool.state;

    // fsm
    switch (pool.state) {
    case PoolState::Inactive:
      if (pool.puzzleSolved) {
        pool.state = PoolState::Completed;
      } else if (pool.hasPower) {
        pool.state = PoolState::Active;
      }
      break;

    case PoolState::Active:
      if (pool.puzzleSolved) {
        pool.state = PoolState::Completed;
      } else if (!pool.hasPower) {
        pool.state = PoolState::Inactive;
      }
      break;

    case PoolState::Completed:
      registry.remove<NeedsUpdateTag>(entity);
      break;
    }

    // state changed event
    if (oldState != pool.state) {
      dispatcher.trigger<PoolsStateChangedEvent>({entity, pool.state});
    }
    // --- damage execution logic ---
    if (pool.state == PoolState::Active) {
      // physics check for player in pool bounds and apply damage
      // if (IsPlayerInBounds(playerPos, pool.minBounds, pool.maxBounds)) {
      //     player.health -= pool.damagePerSecond * dt;
      // }
    }
  });
}
