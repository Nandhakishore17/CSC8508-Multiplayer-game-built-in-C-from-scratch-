#include "GeneratorSystem.h"
#include "../Audio/AudioManager.h"
#include "Assets.h"
#include "Components/GeneratorComponent.h"
#include "Vector.h"
#include "Window.h"
#include "components/player.hpp"
#include "components/transform.hpp"
#include "ecs-logger.hpp"

#ifdef _WIN32
#include "Windows.h"
#include <Xinput.h>
#pragma comment(lib, "Xinput.lib")
#endif

#ifdef _PS5
#include "..\PS5Core\PS5Controller.h"
#include "..\PS5Core\PS5Window.h"
using namespace NCL::PS5;
#endif

using namespace components;
using namespace Events;
using namespace systems;
using namespace NCL;

GeneratorSystem::GeneratorSystem(entt::registry& r, entt::dispatcher& d)
    : registry(r), dispatcher(d) {
  audioSystem = AudioManager::Instance().GetAudioSystem();
  audioSystem->createSound(
      (NCL::Assets::SOUNDSDIR + "generator_activate.wav").c_str(), FMOD_DEFAULT,
      nullptr, &generatorActivateSound);
}

void GeneratorSystem::Update(float dt) {
  const Keyboard* kb = Window::GetKeyboard();
  if (!kb)
    return;

  // playerIndex ZETA = 0
  Vector3 playerPos;
  bool playerFound = false;
  auto playerView = registry.view<PlayerTag, Transform>();

  playerView.each([&](auto entity, PlayerTag& player, Transform& transform) {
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
      bool controllerInteract = false;

#ifdef _WIN32
      XINPUT_STATE state{};
      if (XInputGetState(0, &state) == ERROR_SUCCESS) {
        const WORD buttons = state.Gamepad.wButtons;
        controllerInteract = (buttons & XINPUT_GAMEPAD_B) != 0;
      }
#endif

#ifdef _PS5
      auto win = static_cast<NCL::PS5::PS5Window*>(NCL::Window::GetWindow());
      if (win && win->GetController()) {
        controllerInteract =
            controllerInteract || win->GetController()->GetButton(1);
      }
#endif

      bool keyboardInteract = (kb && kb->KeyPressed(KeyCodes::E));

      if (keyboardInteract || controllerInteract) {
        gen.state = GeneratorState::Active;
        ECS_INFO("Generator Entity {}: Activated by player! Distance: {}",
                 (int)entity, distance);
        audioSystem->playSound(generatorActivateSound, nullptr, false,
                               &channel);
        if (gen.outputSignalID != -1) {
          dispatcher.trigger<PuzzleSignalEvent>({gen.outputSignalID, true});
          ECS_INFO(
              "Generator Entity {}: Activated! Sending power signal to ID {}",
              (int)entity, gen.outputSignalID);
        }
      }
    }
  });
}