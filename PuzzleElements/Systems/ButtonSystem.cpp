#include "ButtonSystem.h"
#include "Components/ButtonComponent.h"
using namespace components;
using namespace Events;
using namespace systems;

ButtonSystem::ButtonSystem(entt::registry& r, entt::dispatcher& d)
    : registry(r), dispatcher(d) {}

void ButtonSystem::Update(float dt) {
  auto view = registry.view<ButtonComponent, NeedsUpdateTag>();
  view.each([&](auto entity, ButtonComponent& button,NeedsUpdateTag& needs) {
    switch (button.state) {
    case ButtonState::Inactive:
      if (button.isPressed) {
        button.state = ButtonState::Active;
        dispatcher.trigger<PuzzleSignalEvent>({button.signalID, true});
      }
      break;

    case ButtonState::Active:
      if (!button.isRepeatable) {
        button.state = ButtonState::Completed;
        registry.remove<NeedsUpdateTag>(entity);
      } else if (!button.isPressed) {
        button.state = ButtonState::Inactive;
        dispatcher.trigger<PuzzleSignalEvent>({button.signalID, false});
      }
      break;
    }
  });
}