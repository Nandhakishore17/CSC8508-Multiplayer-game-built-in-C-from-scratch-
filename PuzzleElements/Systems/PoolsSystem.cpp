#include "PoolsSystem.h"
#include "PlayerCharacter.h"
#include "components/player.hpp"
#include "components/transform.hpp"
#include "ecs-logger.hpp"
using namespace components;
using namespace Events;
using namespace systems;

PoolsSystem::PoolsSystem(entt::registry& r, entt::dispatcher& d,
                         JPH::BodyInterface& bi)
    : registry(r), dispatcher(d), BI(bi) {
  dispatcher.sink<PuzzleSignalEvent>().connect<&PoolsSystem::OnSignal>(*this);
}

void PoolsSystem::BuildSignalMap() {
  signalToEntities.clear();
  auto view = registry.view<PoolsComponent>();

  for (auto entity : view) {
    auto& pool = view.get<PoolsComponent>(entity);
    for (int id : pool.powerSignalIDs) {
      if (id != -1) {
        signalToEntities[id].push_back(entity);
      }
    }
  }
}

void PoolsSystem::OnSignal(const PuzzleSignalEvent& e) {
  auto it = signalToEntities.find(e.signalID);
  if (it != signalToEntities.end()) {
    for (auto entity : it->second) {
      auto& pool = registry.get<PoolsComponent>(entity);
      if (e.active) {
        pool.linkedSignalIDs.insert(e.signalID);
        ECS_INFO("Signal {} Added to Pool {}", e.signalID, (int)entity);
      } else {
        pool.linkedSignalIDs.erase(e.signalID);
        ECS_INFO("Signal {} Removed from Pool {}", e.signalID, (int)entity);
      }

      bool shouldActivate =
          (pool.linkedSignalIDs.size() >= pool.requiredSignals);
      if (shouldActivate != pool.hasPower) {
        pool.hasPower = shouldActivate;
        if (!registry.all_of<NeedsUpdateTag>(entity)) {
          registry.emplace<NeedsUpdateTag>(entity);
        }
      }
      ECS_INFO("Pool {} Status: {}/{} signals, Power: {}", (int)entity,
               pool.linkedSignalIDs.size(), pool.requiredSignals,
               pool.hasPower);
    }
  }
}

void PoolsSystem::Update(float dt) {
  auto view = registry.view<PoolsComponent, NeedsUpdateTag>();

  view.each([&](auto entity, PoolsComponent& pool, NeedsUpdateTag& needs) {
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
  });
  // damage application
  auto poolView = registry.view<PoolsComponent, JPH::BodyID, Transform>();
  auto playerView =
      registry.view<PlayerTag, JPH::BodyID, NCL::CSC8503::PlayerCharacter*>();

  poolView.each([&](auto poolEntity, PoolsComponent& pool,
                    JPH::BodyID& poolBodyID, Transform& poolTrans) {
    if (pool.state != PoolState::Active)
      return;
    JPH::RVec3 poolPos = BI.GetPosition(poolBodyID);
    Vector3 poolScale = poolTrans.getLocal().GetScale();

    float hX = poolScale.x * 0.5f;
    float hZ = poolScale.z * 0.5f;
    float hY = poolScale.y * 0.5f;
    float poolRangeXMin = poolPos.GetX() - hX;
    float poolRangeXMax = poolPos.GetX() + hX;
    float poolRangeZMin = poolPos.GetZ() - hZ;
    float poolRangeZMax = poolPos.GetZ() + hZ;
    float poolRangeYMax = poolPos.GetY() + hY;

    playerView.each([&](auto playerEntity, PlayerTag& player,
                        JPH::BodyID& playerBodyID,
                        NCL::CSC8503::PlayerCharacter* playerPtr) {

      if (!playerPtr)
        return;
      JPH::RVec3 playerPos = BI.GetPosition(playerBodyID);
      float playerX = playerPos.GetX();
      float playerZ = playerPos.GetZ();
      float playerY = playerPos.GetY();
      bool inside = playerX >= poolRangeXMin && playerX <= poolRangeXMax &&
                    playerZ >= poolRangeZMin && playerZ <= poolRangeZMax &&
                    playerY <= poolRangeYMax + 1.5f;

      if (inside) {
        playerPtr->TakeDamage(pool.damagePerSecond * dt,
                              NCL::CSC8503::ElementType::None);
        float health = playerPtr->GetHealth();

        ECS_INFO("Player {} took {} damage per second from Pool {}, Health: {}",
                 (int)playerEntity, pool.damagePerSecond, (int)poolEntity,
                 health);

      }
    });
  });
}
