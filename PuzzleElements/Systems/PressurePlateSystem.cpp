#include "PressurePlateSystem.h"
#include "ecs-logger.hpp"
#include "components/transform.hpp"
#include "Components/PressureplateComponent.h"
#include <vector>
#include "../Audio/AudioManager.h"
#include "Assets.h"

using namespace components;
using namespace Events;
using namespace systems;

PressurePlateSystem::PressurePlateSystem(entt::registry& r, entt::dispatcher& d,JPH::BodyInterface& BI,JPH::PhysicsSystem& PS)
    : registry(r), dispatcher(d),bodyInterface(BI),physicsSystem(PS) { 
    audioSystem = AudioManager::Instance().GetAudioSystem();
	audioSystem->createSound((NCL::Assets::SOUNDSDIR + "pressure_plate.ogg").c_str(), FMOD_DEFAULT, nullptr, &pressurePlateActivateSound);
}

void PressurePlateSystem::Update(float dt) {
  auto physicsView = registry.view<Transform, JPH::BodyID>();

  auto plateView = registry.view<PressurePlateComponent, Transform>();

  plateView.each(
      [&](auto entity, PressurePlateComponent& plate, Transform& transform) {
        NCL::Maths::Vector3 platePos = transform.getGlobal().GetColumn(3);
        float totalWeightOnPlate = 0.0f;

        physicsView.each([&](auto objEntity, Transform& objTransform,JPH::BodyID& bodyID) {
          if (entity == objEntity)
            return;
          NCL::Maths::Vector3 objPos = objTransform.getGlobal().GetColumn(3);
          NCL::Maths::Vector3 diff = objPos - platePos;

          float verticalDiff = objPos.y - platePos.y;
          float horizontalDist = Vector::Length(Vector3(diff.x, 0, diff.z));

          if (horizontalDist <= plate.activationRadius && verticalDiff > 0 &&
              verticalDiff < 2.5f) {
            float mass = 0.0f;

            JPH::BodyLockRead lock(physicsSystem.GetBodyLockInterface(),
                                   bodyID);
            if (lock.Succeeded()) {
              const JPH::Body& body = lock.GetBody();

              if (body.IsDynamic() || body.IsKinematic()) {
                float invMass = body.GetMotionProperties()->GetInverseMassUnchecked();
                if (invMass > 0.0f) {
                  mass = 1.0f / invMass;
                }
              }
            }

            totalWeightOnPlate += mass;
          }
        });

        plate.currentWeight = totalWeightOnPlate;
        bool thresholdMet = (totalWeightOnPlate >= plate.weightThreshold);
        //ECS_INFO("Pressure Plate current weight: {}", totalWeightOnPlate);
        if (thresholdMet && plate.state == PressurePlateState::Inactive) {
          ECS_INFO("Pressure Plate activated with weight {}",totalWeightOnPlate);
          plate.state = PressurePlateState::Active;
          plate.isPressed = true;
          if (plate.signalID != -1) {
            dispatcher.trigger<PuzzleSignalEvent>({plate.signalID, true});
          }
	  audioSystem->playSound(pressurePlateActivateSound, nullptr, false, &channel);
        } else if (!thresholdMet && plate.state == PressurePlateState::Active && plate.isRepeatable) {
          plate.state = PressurePlateState::Inactive;
          plate.isPressed = false;
          ECS_INFO("Pressure Plate released with weight {}",totalWeightOnPlate);
          if (plate.signalID != -1) {
            dispatcher.trigger<PuzzleSignalEvent>({plate.signalID, false});
          }
        }
      });
}