#include "KeySystem.h"
#include "../Components/KeyComponent.h"
using namespace components;
using namespace Events;
using namespace systems;

KeySystem::KeySystem(entt::registry& r, entt::dispatcher& d)
    : registry(r), dispatcher(d) {}

void KeySystem::Update(float dt) {
 
  auto view = registry.view<KeyComponent, NeedsUpdateTag>();
  view.each([this](auto entity, KeyComponent& key,NeedsUpdateTag& needs) {
    if (key.state == KeyState::Active) {
      key.state = KeyState::Completed;
      dispatcher.trigger<PuzzleSignalEvent>({key.signalID, true});
      registry.remove<NeedsUpdateTag>(entity);
    }
  });
}
