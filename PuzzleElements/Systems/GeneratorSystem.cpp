#include "GeneratorSystem.h"
#include "Components/GeneratorComponent.h"
#include "Window.h"
#include "Vector.h"
#include "../ecs/include/ecs/ecs-logger.hpp"
#include "../CSC8503CoreClasses/components/player.hpp"
#include "../CSC8503CoreClasses/components/transform.hpp"

using namespace components;
using namespace Events;
using namespace systems;
using namespace NCL;

GeneratorSystem::GeneratorSystem(entt::registry& r, entt::dispatcher& d)
    : registry(r), dispatcher(d) {}

void GeneratorSystem::Update(float dt) {
  const Keyboard* kb = Window::GetKeyboard();
  if (!kb)
    return;

  //playerIndex ZETA = 0
  Vector3 playerPos;
  bool playerFound = false;
  auto playerView = registry.view<PlayerTag, Transform>();

 playerView.each([&](auto entity, PlayerTag& player,Transform& transform) {
    if (playerView.get<PlayerTag>(entity).playerIndex == 0) {
      playerPos = playerView.get<Transform>(entity).getGlobal().GetColumn(3);
      playerFound = true;
    }
  });
  auto view = registry.view<GeneratorComponent, Transform>();
  view.each([&](auto entity, GeneratorComponent& gen, Transform& transform) {
    Vector3 genPos = transform.getGlobal().GetColumn(3);

    Vector3 diff = playerPos - genPos;
    float distance = Vector::Length(diff);

    if (gen.state == GeneratorState::Inactive &&
        distance <= gen.interactRange) {
      if (kb->KeyPressed(KeyCodes::E)) {
        gen.state = GeneratorState::Active;

        if (gen.outputSignalID != -1) {
          dispatcher.trigger<PuzzleSignalEvent>({gen.outputSignalID, true});
          ECS_INFO(
              "Generator Entity {}: Activated! Sending power signal to ID {}",(int)entity, gen.outputSignalID);
        }
      }
    }
  });
}