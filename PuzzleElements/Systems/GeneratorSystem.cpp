#include "GeneratorSystem.h"
#include "Components/GeneratorComponent.h"
#include "Window.h"
#include "Vector.h"
#include "ecs-logger.hpp"
#include "components/transform.hpp"
#include "components/player.hpp"
#include "../Audio/AudioManager.h"
#include "Assets.h"

using namespace components;
using namespace Events;
using namespace systems;
using namespace NCL;

GeneratorSystem::GeneratorSystem(entt::registry& r, entt::dispatcher& d)
    : registry(r), dispatcher(d) {
	audioSystem = AudioManager::Instance().GetAudioSystem();
	audioSystem->createSound((NCL::Assets::SOUNDSDIR + "generator_activate.wav").c_str(), FMOD_DEFAULT, nullptr, &generatorActivateSound);
}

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
        ECS_INFO("Generator Entity {}: Activated by player! Distance: {}",(int)entity, distance);
		audioSystem->playSound(generatorActivateSound, nullptr, false, &channel);
        if (gen.outputSignalID != -1) {
          dispatcher.trigger<PuzzleSignalEvent>({gen.outputSignalID, true});
          ECS_INFO(
              "Generator Entity {}: Activated! Sending power signal to ID {}",(int)entity, gen.outputSignalID);
        }
      }
    }
  });
}