#include "PlatformSystem.h"
#include "Components/PlatformComponent.h"
#include "../ecs/include/ecs/ecs-logger.hpp"
#include "../CSC8503CoreClasses/components/transform.hpp"
using namespace components;
using namespace Events;
using namespace systems;

PlatformSystem::PlatformSystem(entt::registry& r, entt::dispatcher& d,JPH::BodyInterface& bodyInterface)
    : registry(r), dispatcher(d), bodyInterface(bodyInterface) {

  dispatcher.sink<PuzzleSignalEvent>().connect<&PlatformSystem::OnSignal>(
      *this);
}

void PlatformSystem::BuildSignalMap() {
  signalToPlatforms.clear();
  auto view = registry.view<PlatformComponent>();
  for (auto entity : view) {
    auto& p = view.get<PlatformComponent>(entity);
    if (p.powerSignalID != -1)
      signalToPlatforms[p.powerSignalID].push_back(entity);
    if (p.solveSignalID != -1)
      signalToPlatforms[p.solveSignalID].push_back(entity);
  }
}

void PlatformSystem::OnSignal(const PuzzleSignalEvent& e) {
  auto it = signalToPlatforms.find(e.signalID);
  if (it != signalToPlatforms.end()) {
    for (auto entity : it->second) {
      auto& p = registry.get<PlatformComponent>(entity);
      if (p.powerSignalID == e.signalID)
        p.hasPower = e.active;
      if (p.solveSignalID == e.signalID && e.active)
        p.puzzleSolved = true;

      if (!registry.all_of<NeedsUpdateTag>(entity)) {
        registry.emplace<NeedsUpdateTag>(entity);
      }
    }
  }
}

void PlatformSystem::Update(float dt) {

  auto view = registry.view<PlatformComponent, NeedsUpdateTag,Transform,JPH::BodyID>();
    view.each([&](auto entity, PlatformComponent& p,NeedsUpdateTag& needs, Transform& transform,JPH::BodyID& bodyID) {

    // FSM
    switch (p.state) {
    case PlatformState::Inactive:
      if (p.puzzleSolved)
        p.state = PlatformState::Completed;
      else if (p.hasPower)
        p.state = PlatformState::Active;
      break;
    case PlatformState::Active:
      if (p.puzzleSolved)
        p.state = PlatformState::Completed;
      else if (!p.hasPower)
        p.state = PlatformState::Inactive;
      break;
    case PlatformState::Completed:
      registry.remove<NeedsUpdateTag>(entity); 
      break;
    }

    // movement logic
    if (p.state == PlatformState::Active) {
      Vector3 oldPos = p.currentPosition;

      if (p.mode == PlatformMovementMode::FixedTrack) {
        // fixed track movement
        p.progress += (p.movingToEnd ? 1.0f : -1.0f) * p.speed * dt;
        if (p.progress >= 1.0f) {
          p.progress = 1.0f;
          p.movingToEnd = false;
        }
        if (p.progress <= 0.0f) {
          p.progress = 0.0f;
          p.movingToEnd = true;
        }

        p.currentPosition = p.startPos + ((p.endPos - p.startPos) * p.progress);
      } else if (p.mode == PlatformMovementMode::PlayerControlled) {
        // player controlled movement
        float len = NCL::Maths::Vector::Length(p.inputVelocity);
        if (len > 0.001f) {
          NCL::Maths::Vector3 dir =
              NCL::Maths::Vector::Normalise(p.inputVelocity);
          p.currentPosition += dir * (p.speed * dt);
        }
      }
      if (Vector::Length(p.currentPosition - oldPos) > 0.0001f) {
        // update ECS Transform position
        transform.getLocalMut().SetPosition(p.currentPosition);

        // update Jolt Body position
        bodyInterface.SetPositionAndRotation(
            bodyID,
            JPH::RVec3(p.currentPosition.x, p.currentPosition.y,p.currentPosition.z),
            JPH::Quat::sIdentity(),
            JPH::EActivation::Activate // activate the body to apply the new position
        );
      }
    }
    // If inactive, do not modify currentPosition, achieving "freeze in place"

  });
}
