#include "ButtonSystem.h"
#include "Components/ButtonComponent.h"
#include "Window.h"
#include "Vector.h"
#include "ecs-logger.hpp"
#include "components/player.hpp"
#include "components/transform.hpp"
using namespace components;
using namespace Events;
using namespace systems;
using namespace NCL;
#include "../Audio/AudioManager.h"
#include "Assets.h"

ButtonSystem::ButtonSystem(entt::registry& r, entt::dispatcher& d)
    : registry(r), dispatcher(d) {
	audioSystem = AudioManager::Instance().GetAudioSystem();
	audioSystem->createSound((NCL::Assets::SOUNDSDIR + "button_press.wav").c_str(), FMOD_DEFAULT, nullptr, &buttonPressSound);
}

void ButtonSystem::Update(float dt) {

  const Keyboard* kb = NCL::Window::GetKeyboard();
  //if only one player can touch button
 Vector3 playerPos;
 auto playerView = registry.view<components::PlayerTag, components::Transform>();
 playerView.each([&](auto entity, PlayerTag& player, Transform& transform) {
    playerPos = transform.getGlobal().GetColumn(3);
  });

  auto view = registry.view<ButtonComponent, NeedsUpdateTag, components::Transform>();
 view.each([&](auto entity, ButtonComponent& button, NeedsUpdateTag& needs, components::Transform& transform) {
   Vector3 buttonPos = transform.getGlobal().GetColumn(3);
    float dist = Vector::Length(playerPos - buttonPos);
   const float interactRange = 2.0f; 
   bool inRange = (dist < interactRange);
   bool keyPressed = kb->KeyPressed(KeyCodes::E);

    switch (button.state) {
    case ButtonState::Inactive:
      if (inRange && keyPressed) {
        button.isPressed = true;
        button.state = ButtonState::Active;
        dispatcher.trigger<PuzzleSignalEvent>({button.signalID, true});
        ECS_INFO("Button {} pressed via E key!", (uint32_t)entity & 0xFFFFF);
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
        ECS_INFO("Button {} toggled OFF via E key!", (uint32_t)entity & 0xFFFFF);
		audioSystem->playSound(buttonPressSound, nullptr, false, &channel);
      }
      break;
    case ButtonState::Completed:
      registry.remove<NeedsUpdateTag>(entity);
      break;
    }
  });
}