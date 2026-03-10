#include "PlayerCharacter.h"

#include "Window.h"
#include "components/transform.hpp"

#include <cmath>

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include "InputActions.h"

JPH_SUPPRESS_WARNINGS

using namespace JPH;
using namespace NCL;
using namespace CSC8503;

PlayerCharacter::PlayerCharacter(NCL::Scene& scene, JPH::PhysicsSystem& physics,
                                 JPH::BodyInterface& bodyInterface)
    : scene(scene), physics(physics), bodyInterface(bodyInterface) {}

void PlayerCharacter::Update(float /*dt*/) { UpdateGroundDetection(); }

void PlayerCharacter::TakeDamage(float amount, ElementType /*type*/) {
  health -= amount;
  if (health < 0.0f) {
    health = 0.0f;
  }
}

PlayerCharacter::MovementInput PlayerCharacter::ReadWASD() const {
  MovementInput out;

  auto actions = NCL::CSC8503::Input::GetActions();

  out.moveX = actions.moveX;
  out.moveZ = actions.moveZ;

  out.jumpPressed = actions.jumpPressed;

  return out;
}

void PlayerCharacter::ApplyMovement(float moveX, float moveZ, float speed) {
  Vec3 currentVel = bodyInterface.GetLinearVelocity(bodyID);
  Vec3 newVel = moveX * Vec3::sAxisX() * speed +
                Vec3::sAxisY() * currentVel.GetY() +
                moveZ * Vec3::sAxisZ() * speed;
  bodyInterface.SetLinearVelocity(bodyID, newVel);
}

void PlayerCharacter::UpdateGroundDetection() {
  constexpr float kGroundProbe = 0.15f;
  RVec3 physPos = bodyInterface.GetCenterOfMassPosition(bodyID);
  RRayCast groundRay(physPos, Vec3(0, -(capsuleHalfExtent + kGroundProbe), 0));
  RayCastResult groundHit;
  IgnoreSingleBodyFilter ignoreMe(bodyID);
  grounded = physics.GetNarrowPhaseQuery().CastRay(groundRay, groundHit, {}, {},
                                                   ignoreMe);
}

void PlayerCharacter::PerformJump(float impulse) {
  bodyInterface.AddImpulse(bodyID, Vec3::sAxisY() * impulse);
}

void PlayerCharacter::ApplyNetworkInput(float moveX, float moveZ, bool jump, bool actionF, bool actionQ) {
    if (!entity.isValid()) {
        return;
    }

    float len = sqrtf(moveX * moveX + moveZ * moveZ);
    if (len > 1.0f) {
        moveX /= len;
        moveZ /= len;
    }
    ApplyMovement(moveX, moveZ, moveSpeed);

    bool jumpEdge = jump && !jumpKeyWasDown;
    jumpKeyWasDown = jump;

    if (jumpEdge && grounded) {
        PerformJump(jumpImpulse);
    }
}