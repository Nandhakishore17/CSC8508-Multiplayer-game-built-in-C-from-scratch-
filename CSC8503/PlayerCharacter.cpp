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

#include "../Audio/AudioManager.h"
#include "Assets.h"

JPH_SUPPRESS_WARNINGS

using namespace JPH;
using namespace NCL;
using namespace CSC8503;

PlayerCharacter::PlayerCharacter(NCL::Scene& scene, JPH::PhysicsSystem& physics,
                                 JPH::BodyInterface& bodyInterface)
    : scene(scene), physics(physics), bodyInterface(bodyInterface) {
  audioSystem = AudioManager::Instance().GetAudioSystem();

  if (audioSystem) {
    audioSystem->createSound((NCL::Assets::SOUNDSDIR + "pain_1.wav").c_str(), FMOD_DEFAULT, nullptr,
                             &pain1Sound);
    audioSystem->createSound((NCL::Assets::SOUNDSDIR + "pain_2.wav").c_str(), FMOD_DEFAULT, nullptr,
                             &pain2Sound);
    audioSystem->createSound((NCL::Assets::SOUNDSDIR + "pain_3.wav").c_str(), FMOD_DEFAULT, nullptr,
                             &pain3Sound);

    painSounds.push_back(pain1Sound);
    painSounds.push_back(pain2Sound);
    painSounds.push_back(pain3Sound);
  }
}

void PlayerCharacter::Update(float /*dt*/) {
  UpdateGroundDetection();

  if (!initialGroundCheckDone) {
    wasGroundedLastFrame = grounded;
    initialGroundCheckDone = true;
  } else {
    if (grounded && !wasGroundedLastFrame) {
      OnLand();
    }
    wasGroundedLastFrame = grounded;
  }

  audioSystem->update();
}

void PlayerCharacter::TakeDamage(float amount, ElementType /*type*/) {
  float before = health;
  health -= amount;
  if (health < 0.0f) {
    health = 0.0f;
  }

  bool shouldPlay = false;
  if (hurtChannel) {
    bool isPlaying = false;
    hurtChannel->isPlaying(&isPlaying);
    if (!isPlaying)
      shouldPlay = true;
  } else {
    shouldPlay = true;
  }

  if (shouldPlay && audioSystem && !painSounds.empty()) {
    audioSystem->playSound(painSounds[rand() % painSounds.size()], nullptr,
                           false, &hurtChannel);
  }
}

PlayerCharacter::MovementInput PlayerCharacter::ReadWASD() const {
  MovementInput input;
  const Keyboard* kb = Window::GetKeyboard();
  if (!kb)
    return input;

  if (kb->KeyDown(KeyCodes::W))
    input.moveZ += 1.0f;
  if (kb->KeyDown(KeyCodes::S))
    input.moveZ -= 1.0f;
  if (kb->KeyDown(KeyCodes::A))
    input.moveX -= 1.0f;
  if (kb->KeyDown(KeyCodes::D))
    input.moveX += 1.0f;

  bool jumpKeyDown = kb->KeyDown(KeyCodes::SPACE);
  // NOTE: jumpPressed is edge-detected by the caller using jumpKeyWasDown
  input.jumpPressed = jumpKeyDown;

  // Normalize diagonal
  float len = sqrtf(input.moveX * input.moveX + input.moveZ * input.moveZ);
  if (len > 1.0f) {
    input.moveX /= len;
    input.moveZ /= len;
  }

  return input;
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

void PlayerCharacter::ApplyNetworkInput(float moveX, float moveZ, bool jump,
                                        bool actionF, bool actionQ) {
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