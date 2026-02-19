#include "KeySystem.h"
#include "../Components/KeyComponent.h"

KeySystem::KeySystem(entt::registry& r, entt::dispatcher& d)
    : registry(r), dispatcher(d) {}

void KeySystem::Update(float dt) {
 
  auto view = registry.view<KeyComponent, NeedsUpdateTag>();

  for (auto entity : view) {
    auto& key = view.get<KeyComponent>(entity);

    if (key.state == KeyState::Active) {

      key.state = KeyState::Completed;

      dispatcher.trigger<PuzzleSignalEvent>({key.signalID, true});

      registry.remove<NeedsUpdateTag>(entity);
    }
  }
}
