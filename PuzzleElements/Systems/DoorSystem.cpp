#include "DoorSystem.h"
#include "Components/DoorComponent.h"
using namespace components;

DoorSystem::DoorSystem(entt::registry& r, entt::dispatcher& d)
    : registry(r), dispatcher(d) {
  dispatcher.sink<PuzzleSignalEvent>().connect<&DoorSystem::OnSignal>(*this);
}

void DoorSystem::BuildSignalMap() {
  signalToDoors.clear();
  auto view = registry.view<DoorComponent>();
  for (auto entity : view) {
    auto& door = view.get<DoorComponent>(entity);
    if (door.powerSignalID != -1) {
      signalToDoors[door.powerSignalID].push_back(entity);
    }
    if (door.solveSignalID != -1) {
      signalToDoors[door.solveSignalID].push_back(entity);
    }
  }
}

void DoorSystem::OnSignal(const PuzzleSignalEvent& e) {
  auto it = signalToDoors.find(e.signalID);
  if (it != signalToDoors.end()) {
    for (auto entity : it->second) {
      if (!registry.all_of<NeedsUpdateTag>(entity)) {
        registry.emplace<NeedsUpdateTag>(entity);
      }
      auto& door = registry.get<DoorComponent>(entity);

      if (door.powerSignalID == e.signalID) {
        door.hasPower = e.active;
      }
      if (door.solveSignalID == e.signalID && e.active) {
        door.puzzleSolved = true;
      }
    }
  }
}

void DoorSystem::Update(float dt) {

  auto view = registry.view<DoorComponent,NeedsUpdateTag>();
  view.each([this](auto entity, DoorComponent& door) {
    switch (door.state) {
    case DoorState::Inactive:
      if (door.puzzleSolved) {
        door.state = DoorState::Completed;
        registry.remove<NeedsUpdateTag>(entity);
      }
      if (door.hasPower) {
        door.state = DoorState::Active;
      }
      // TODO: set physics to block player from passing through
      break;

    case DoorState::Active:
        
      if (door.puzzleSolved) {
        door.state = DoorState::Completed;
        registry.remove<NeedsUpdateTag>(entity);
      }
      if (!door.hasPower) {
        door.state = DoorState::Inactive;
      }
      // TODO: set physics to allow player to pass through
      break;

    case DoorState::Completed:
      registry.remove<NeedsUpdateTag>(entity);
      break;
    }
  });
}