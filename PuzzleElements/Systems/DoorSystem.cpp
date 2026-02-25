#include "DoorSystem.h"
#include "Components/DoorComponent.h"
#include "../ecs/include/ecs/ecs-logger.hpp"
#include "../CSC8503CoreClasses/components/player.hpp"
#include "../CSC8503CoreClasses/components/transform.hpp"
using namespace components;
using namespace systems;
using namespace Events;

DoorSystem::DoorSystem(entt::registry& r, entt::dispatcher& d)
    : registry(r), dispatcher(d) {
  dispatcher.sink<PuzzleSignalEvent>().connect<&DoorSystem::OnSignal>(*this);
}

void DoorSystem::BuildSignalMap() {
  signalToDoors.clear();
  auto view = registry.view<DoorComponent>();
  for (auto entity : view) {
    auto& door = view.get<DoorComponent>(entity);
    if (door.powerSignalID != -1) {
      signalToDoors[door.powerSignalID].push_back(entity);
    }
    if (door.solveSignalID != -1) {
      signalToDoors[door.solveSignalID].push_back(entity);
    }
  }
}

void DoorSystem::OnSignal(const PuzzleSignalEvent& e) {
  auto it = signalToDoors.find(e.signalID);
  if (it != signalToDoors.end()) {
    for (auto entity : it->second) {
      if (!registry.all_of<NeedsUpdateTag>(entity)) {
        registry.emplace<NeedsUpdateTag>(entity);
      }
      auto& door = registry.get<DoorComponent>(entity);

      if (door.powerSignalID == e.signalID) {
        door.hasPower = e.active;
      }
      if (door.solveSignalID == e.signalID && e.active) {
        door.puzzleSolved = true;
      }
    }
  }
}

void DoorSystem::Update(float dt) {

  auto view = registry.view<DoorComponent,NeedsUpdateTag,Transform>();
  view.each([this](auto entity, DoorComponent& door,NeedsUpdateTag& need , Transform& Doortransform) {
    switch (door.state) {
    case DoorState::Inactive:
      if (door.puzzleSolved) {
        door.state = DoorState::Completed;
        registry.remove<NeedsUpdateTag>(entity);
        return;
      }
      if (door.hasPower) {
        door.state = DoorState::Active;
      }
      // TODO: set physics to block player from passing through
      break;

    case DoorState::Active:
        if (door.isExitDoor) {

          // Door position
          Vector3 doorPos = Doortransform.getGlobal().GetColumn(3);

          auto playerView = registry.view<PlayerTag, Transform>();

          for (auto playerEntity : playerView) {

            auto& Playertransform = playerView.get<Transform>(playerEntity);

            Vector3 playerPos = Playertransform.getGlobal().GetColumn(3);

            // 计算距离
            Vector3 diff = playerPos - doorPos;
            float distSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
            float distance = sqrt(distSq);

            const float touchThreshold = 2.0f; // 可调

            if (distance <= touchThreshold) {

              // 如果 PlayerTag 里有 index
              int playerIndex =
                  registry.get<PlayerTag>(playerEntity).playerIndex;

              OnPlayerTouchDoor(entity, playerIndex);
            }
          }
        auto playerView = registry.view<PlayerTag, Transform>();
        for (auto playerEntity : playerView) {
          auto& player = playerView.get<PlayerTag>(playerEntity);
          auto& Playertransform = playerView.get<Transform>(playerEntity);

          //play touch the door
          Vector3 playerPos = Playertransform.getGlobal().GetColumn(3);
          Vector3 doorPos = Doortransform.getGlobal().GetColumn(3);

        }
      }
      // TODO: set physics to allow player to pass through
      if (door.puzzleSolved) {
        door.state = DoorState::Completed;
        registry.remove<NeedsUpdateTag>(entity);
      }
      if (!door.hasPower) {
        door.state = DoorState::Inactive;
      }
      
      break;

    case DoorState::Completed:
      registry.remove<NeedsUpdateTag>(entity);
      break;
    }
  });
}

void DoorSystem::OnPlayerTouchDoor(entt::entity doorEntity, int playerIndex) {
  auto& door = registry.get<DoorComponent>(doorEntity);
  if (door.isExitDoor && door.PlayerIndex == playerIndex) {
    if (!door.PlayerExited) {
      door.PlayerExited = true;
      ECS_INFO("Player {} exited through the door!", playerIndex);

      if (door.solveSignalID != -1) {
        dispatcher.trigger(PuzzleSignalEvent{door.solveSignalID, true});
        ECS_INFO("Triggered solve signal {} for door {}", door.solveSignalID,(int)doorEntity);
      }
    }
  }
}