#include "PlatformSystem.h"
#include "Components/PlatformComponent.h"
#include "ecs-logger.hpp"
#include "components/transform.hpp"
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
    for (int id : p.powerSignalIDs) {
      if (id != -1) {
        signalToPlatforms[id].push_back(entity);
      }
    }
  }
}

void PlatformSystem::OnSignal(const PuzzleSignalEvent& e) {
  auto it = signalToPlatforms.find(e.signalID);
  if (it != signalToPlatforms.end()) {
    for (auto entity : it->second) {
      auto& p = registry.get<PlatformComponent>(entity);
      if (e.active) {
        p.linkedSignalIDs.insert(e.signalID);
        ECS_INFO("Signal {} Added to Platform {}", e.signalID, (int)entity);
      } else {
        p.linkedSignalIDs.erase(e.signalID);
        ECS_INFO("Signal {} Removed from Platform {}", e.signalID, (int)entity);
      }

      bool shouldActivate = (p.linkedSignalIDs.size() >= p.requiredSignals);
      if (shouldActivate != p.hasPower) {
        p.hasPower = shouldActivate;
        if (!registry.all_of<NeedsUpdateTag>(entity)) {
          registry.emplace<NeedsUpdateTag>(entity);
        }
      }
      ECS_INFO("Platform {} Status: {}/{} signals, Power: {}", (int)entity,
               p.linkedSignalIDs.size(), p.requiredSignals, p.hasPower);
    }
  }
}

void PlatformSystem::Update(float dt) {

	const float maxDt = 0.1f;
	float safeDt = std::min(dt, maxDt);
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
      if (std::isnan(p.currentPosition.x)) {
          p.currentPosition = transform.getLocal().GetPosition();
      }
      if (p.mode == PlatformMovementMode::FixedTrack) {

        if (p.waypoints.size() < 2)
          return;

        NCL::Maths::Vector3 target = p.waypoints[p.currentWaypointIndex];

        NCL::Maths::Vector3 dir = target - p.currentPosition;

        float distance = NCL::Maths::Vector::Length(dir);

        if (distance > 0.0001f) {
          dir = NCL::Maths::Vector::Normalise(dir);

          float moveStep = p.speed * safeDt;

          if (moveStep >= distance) {
            p.currentPosition = target;
          } else {
            p.currentPosition += dir * moveStep;
          }
        }

        if (distance < 0.05f) {

          if (p.pingPong) {
            // pingpong
            ECS_INFO("Platform {} reached waypoint {}, moving to next", (int)entity, p.currentWaypointIndex);
            if (p.forward)
              p.currentWaypointIndex++;
            else
              p.currentWaypointIndex--;
           
            if (p.currentWaypointIndex >= p.waypoints.size()) {
             p.forward = false;
              p.currentWaypointIndex = p.waypoints.size() - 2;
            }
            if (p.currentWaypointIndex < 0) {
              p.forward = true;
              p.currentWaypointIndex = 1;
            } else if (p.currentWaypointIndex == 0 && !p.forward) {
              p.currentWaypointIndex = 0;
              p.forward = true;
            }
            ECS_INFO("Platform {} next waypoint index {}, forward: {}", (int)entity, p.currentWaypointIndex, p.forward);
          } else if (p.loop) {
            // loop
            ECS_INFO("Platform {} reached waypoint {}, looping to next",(int)entity, p.currentWaypointIndex);
            p.currentWaypointIndex =
                (p.currentWaypointIndex + 1) % p.waypoints.size();
          } else {
            // single
            ECS_INFO("Platform {} reached final waypoint {}, stopping",(int)entity, p.currentWaypointIndex);
            if (p.currentWaypointIndex < p.waypoints.size() - 1)
              p.currentWaypointIndex++;
          }
        }
      } else if (p.mode == PlatformMovementMode::PlayerControlled) {
        // player controlled movement
        float len = NCL::Maths::Vector::Length(p.inputVelocity);
        if (len > 0.001f) {
          NCL::Maths::Vector3 dir =
              NCL::Maths::Vector::Normalise(p.inputVelocity);
          p.currentPosition += dir * (p.speed * safeDt);
        }
      }
      float distSq = NCL::Maths::Vector::LengthSquared(p.currentPosition - oldPos);
	  ECS_INFO("speed: {}, dt: {}, distSq: {}", p.speed, safeDt, distSq);
      if (distSq > 0.000001f && distSq < 1000000.0f) {
        // update ECS Transform position
        transform.getLocalMut().SetPosition(p.currentPosition);

        // update Jolt Body position
        bodyInterface.SetPositionAndRotation(
            bodyID,
            JPH::RVec3(p.currentPosition.x, p.currentPosition.y, p.currentPosition.z),
            JPH::Quat::sIdentity(),
            JPH::EActivation::Activate
        );
      }
    }
    // If inactive, do not modify currentPosition, achieving "freeze in place"

  });
}
