#include "PressurePlateSystem.h"
#include "../ecs/include/ecs/ecs-logger.hpp"
#include "../CSC8503CoreClasses/components/player.hpp"
#include "../CSC8503CoreClasses/components/transform.hpp"
#include "../PuzzleElements/Components/PressureplateComponent.h"
#include <vector>

using namespace components;
using namespace Events;
using namespace systems;

PressurePlateSystem::PressurePlateSystem(entt::registry& r, entt::dispatcher& d)
    : registry(r), dispatcher(d) {}

void PressurePlateSystem::Update(float dt) {

  std::vector<NCL::Maths::Vector3> playerPositions;
  auto playerView = registry.view<PlayerTag, Transform>();
  playerView.each([&](auto entity, PlayerTag& player, Transform& transform) {
    playerPositions.push_back(playerView.get<Transform>(entity).getGlobal().GetColumn(3));
  });

  auto view = registry.view<PressurePlateComponent, Transform>();
  view.each([&](auto entity, PressurePlateComponent& plate,
                Transform& transform) {
    NCL::Maths::Vector3 platePos = transform.getGlobal().GetColumn(3);
    bool someoneIsOnPlate = false;

    for (const auto& playerPos : playerPositions) {
      NCL::Maths::Vector3 diff = playerPos - platePos;

      float dist = Vector::Length(diff);

      if (dist <= plate.activationRadius) {
        someoneIsOnPlate = true;
        break;
      }
    }
    if (someoneIsOnPlate && plate.state == PressurePlateState::Inactive) {
      plate.state = PressurePlateState::Active;
      plate.isPressed = true;

      if (plate.signalID != -1) {
        dispatcher.trigger<PuzzleSignalEvent>({plate.signalID, true});
      }
    } else if (!someoneIsOnPlate && plate.state == PressurePlateState::Active) {
      plate.state = PressurePlateState::Inactive;
      plate.isPressed = false;

      if (plate.signalID != -1) {
        dispatcher.trigger<PuzzleSignalEvent>({plate.signalID, false});
      }
    }
  });
}