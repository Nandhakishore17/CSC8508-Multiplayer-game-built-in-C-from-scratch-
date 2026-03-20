#include "ButtonSystem.h"
#include "Components/ButtonComponent.h"
#include "Vector.h"
#include "Window.h"
#include "components/player.hpp"
#include "components/transform.hpp"
#include "ecs-logger.hpp"
using namespace components;
using namespace Events;
using namespace systems;
using namespace NCL;
#include "../Audio/AudioManager.h"
#include "Assets.h"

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

ButtonSystem::ButtonSystem(entt::registry& r, entt::dispatcher& d)
    : registry(r), dispatcher(d) {
  audioSystem = AudioManager::Instance().GetAudioSystem();
  audioSystem->createSound(
      (NCL::Assets::SOUNDSDIR + "button_press.wav").c_str(), FMOD_DEFAULT,
      nullptr, &buttonPressSound);
}

void ButtonSystem::Update(float dt) {

  const Keyboard* kb = NCL::Window::GetKeyboard();
  // if only one player can touch button
  Vector3 playerPos;
  auto playerView =
      registry.view<components::PlayerTag, components::Transform>();
  playerView.each([&](auto entity, PlayerTag& player, Transform& transform) {
    playerPos = transform.getGlobal().GetColumn(3);
  });

  // Track controller edge state so holding a button doesn't spam presses
  static bool prevControllerInteract = false;

  auto view =
      registry.view<ButtonComponent, NeedsUpdateTag, components::Transform>();
  view.each([&](auto entity, ButtonComponent& button, NeedsUpdateTag& needs,
                components::Transform& transform) {
    Vector3 buttonPos = transform.getGlobal().GetColumn(3);
    float dist = Vector::Length(playerPos - buttonPos);
    const float interactRange = 2.0f;
    bool inRange = (dist < interactRange);

    // Keyboard edge
    bool keyboardPressed = (kb && kb->KeyPressed(KeyCodes::E));

    // Controller current-down
    bool controllerDown = false;
#ifdef _WIN32
    XINPUT_STATE state{};
    if (XInputGetState(0, &state) == ERROR_SUCCESS) {
      const WORD buttons = state.Gamepad.wButtons;
      controllerDown = (buttons & XINPUT_GAMEPAD_B) != 0;
    }
#endif

#ifdef _PS5
    auto win = static_cast<NCL::PS5::PS5Window*>(NCL::Window::GetWindow());
    if (win && win->GetController()) {
      controllerDown = controllerDown || win->GetController()->GetButton(1);
    }
#endif

    // Controller edge
    bool controllerPressed = controllerDown && !prevControllerInteract;
    prevControllerInteract = controllerDown;

    bool keyPressed = keyboardPressed || controllerPressed;

    switch (button.state) {
    case ButtonState::Inactive:
      if (inRange && keyPressed) {
        button.isPressed = true;
        button.state = ButtonState::Active;
        dispatcher.trigger<PuzzleSignalEvent>({button.signalID, true});
        ECS_INFO("Button {} pressed via input!", (uint32_t)entity & 0xFFFFF);
        audioSystem->playSound(buttonPressSound, nullptr, false, &channel);
      }
      break;

    case ButtonState::Active:
      if (!button.isRepeatable) {
        button.state = ButtonState::Completed;
        registry.remove<NeedsUpdateTag>(entity);
      } else if (inRange && keyPressed) {
        button.isPressed = false;
        button.state = ButtonState::Inactive;
        dispatcher.trigger<PuzzleSignalEvent>({button.signalID, false});
        ECS_INFO("Button {} toggled OFF via input!",
                 (uint32_t)entity & 0xFFFFF);
        audioSystem->playSound(buttonPressSound, nullptr, false, &channel);
      }
      break;
    case ButtonState::Completed:
      registry.remove<NeedsUpdateTag>(entity);
      break;
    }
  });
}