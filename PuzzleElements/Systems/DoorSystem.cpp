#include "DoorSystem.h"
#include "Components/DoorComponent.h"
#include "ecs-logger.hpp"
#include "components/player.hpp"
#include "components/transform.hpp"
#include "components/color.hpp"
#include "../Audio/AudioManager.h"

using namespace components;
using namespace systems;
using namespace Events;
DoorSystem::DoorSystem(entt::registry& r, entt::dispatcher& d, JPH::BodyInterface& bi)
    : registry(r), dispatcher(d), BI(bi) {
  dispatcher.sink<PuzzleSignalEvent>().connect<&DoorSystem::OnSignal>(*this);
  audioSystem = AudioManager::Instance().GetAudioSystem();
  audioSystem->createSound("Assets/Audio/door_open.wav", FMOD_DEFAULT, nullptr, &doorOpenSound);
}

void DoorSystem::BuildSignalMap() {
  signalToDoors.clear();
  auto view = registry.view<DoorComponent>();

  for (auto entity : view) {
    auto& door = view.get<DoorComponent>(entity);
    for (int id : door.powerSignalIDs) {
      if (id != -1) {
        signalToDoors[id].push_back(entity);
      }
    }
  }
}
void DoorSystem::OnSignal(const PuzzleSignalEvent& e) {
  auto it = signalToDoors.find(e.signalID);
  if (it == signalToDoors.end())
    return;

  for (auto entity : it->second) {
    auto& door = registry.get<DoorComponent>(entity);

    if (e.active) {
      door.linkedSignalIDs.insert(e.signalID);
      ECS_INFO("Signal {} Added to Door {}", e.signalID, (int)entity);
    } else {
      door.linkedSignalIDs.erase(e.signalID);
      ECS_INFO("Signal {} Removed from Door {}", e.signalID, (int)entity);
    }

    bool shouldOpen = (door.linkedSignalIDs.size() >= door.requiredSignals);
    if (shouldOpen != door.hasPower) {
      door.hasPower = shouldOpen;
      if (!registry.all_of<NeedsUpdateTag>(entity)) {
        registry.emplace<NeedsUpdateTag>(entity);
      }
    }
    ECS_INFO("Door {} Status: {}/{} signals, Power: {}", (int)entity,
             door.linkedSignalIDs.size(), door.requiredSignals, door.hasPower);
  }
}

void DoorSystem::Update(float dt) {
  auto view = registry.view<DoorComponent,NeedsUpdateTag,Transform,JPH::BodyID,Color>();
  view.each([this](auto entity, DoorComponent& door,NeedsUpdateTag& need , Transform& Doortransform, JPH::BodyID& bodyID, Color& doorColor) {

    switch (door.state) {
    case DoorState::Inactive:
      BI.SetIsSensor(bodyID, false);
      if (door.puzzleSolved) {
        door.state = DoorState::Completed;
        registry.remove<NeedsUpdateTag>(entity);
		audioSystem->playSound(doorOpenSound, nullptr, false, &channel);
        return;
      }
      if (door.hasPower) {
        door.state = DoorState::Active;
        BI.SetIsSensor(bodyID, true);
        ECS_INFO("door {} Active", (int)entity);
      }
        
      break;

    case DoorState::Active:
      if (door.isrepeatable && !door.hasPower) {
        door.state = DoorState::Inactive;
        BI.SetIsSensor(bodyID, false);
        doorColor.color =
            NCL::Maths::Vector4(0.1f, 0.8f, 0.1f, 1.0f);
        ECS_INFO("Door {} Closed (Power Lost)", (int)entity);
        break;
      }
      BI.SetIsSensor(bodyID, true);
      doorColor.color = NCL::Maths::Vector4(0.2f, 0.6f, 1.0f, 1.0f); // same as player when active 
        if (door.isExitDoor) {
          // Door position
          Vector3 doorPos = Doortransform.getGlobal().GetColumn(3);
          auto playerView = registry.view<PlayerTag, Transform>();

          for (auto playerEntity : playerView) {

            auto& Playertransform = playerView.get<Transform>(playerEntity);

            Vector3 playerPos = Playertransform.getGlobal().GetColumn(3);

            Vector3 diff = playerPos - doorPos;
            float distance = Vector::Length(diff);

            const float touchThreshold = 4.0f; 

            if (distance <= touchThreshold) {

              int playerIndex = registry.get<PlayerTag>(playerEntity).playerIndex;

              OnPlayerTouchDoor(entity, playerIndex);
            }
          }
        }

      if (door.puzzleSolved) {
        door.state = DoorState::Completed;
        registry.remove<NeedsUpdateTag>(entity);
      }
      if (!door.hasPower) {
        door.state = DoorState::Inactive;
        BI.SetIsSensor(bodyID, false);
        doorColor.color = NCL::Maths::Vector4(0.1f, 0.8f, 0.1f, 1.0f);
        ECS_INFO("door {} Closed", (int)entity);
      }
      
      break;

    case DoorState::Completed:
      BI.SetIsSensor(bodyID, true);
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

      dispatcher.trigger(LevelCompleteEvent{playerIndex});

      if (door.solveSignalID != -1) {
        dispatcher.trigger(PuzzleSignalEvent{door.solveSignalID, true});
        ECS_INFO("Triggered solve signal {} for door {}", door.solveSignalID,(int)doorEntity);
      }
    }
  }
}