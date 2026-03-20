#include "ThetaCharacter.h"

#include "components/color.hpp"
#include "components/networkObj.hpp"
#include "components/player.hpp"
#include "components/transform.hpp"

#include "settings/PhysicsSettings.hpp"
#include "settings/ZetaSettings.hpp"

#include "Debug.h"
#include "Window.h"

#include <cmath>
#include <vector>

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>

#include "Assets.h"
#include "PhysicsSetup.h"

#ifdef _WIN32
#include "Windows.h"
#include <Xinput.h>

#pragma comment(lib, "Xinput.lib")
#endif

#ifdef _PS5
#include "..\PS5Core\PS5Controller.h"
#include "..\PS5Core\PS5Window.h"
using namespace NCL::PS5;
#endif

JPH_SUPPRESS_WARNINGS

using namespace JPH;
using namespace NCL;
using namespace CSC8503;
using namespace components;

// ── Construction ───────────────────────────────────────────────────────────

ThetaCharacter::ThetaCharacter(NCL::Scene& scene, JPH::PhysicsSystem& physics,
                               JPH::BodyInterface& bi,
                               const NCL::Rendering::Mesh& capsuleMesh,
                               const Vector2& position)
    : PlayerCharacter(scene, physics, bi) {
  // Configure base-class fields
  health = settings::Theta::MaxHealth;
  maxHealth = settings::Theta::MaxHealth;
  mass = settings::Theta::Mass;
  moveSpeed = settings::Theta::MoveSpeed;
  jumpImpulse = settings::Theta::JumpImpulse;
  capsuleHalfExtent =
      settings::Theta::CapsuleHalfHeight + settings::Theta::CapsuleRadius;

  // Create entity
  entity = scene.createEntity("Theta");
  auto& t = entity.addComponent<components::Transform>();
  t.getLocalMut()
      .SetPosition({position.x, settings::Theta::GroundY, position.y})
      .SetScale({settings::Theta::ScaleX, settings::Theta::ScaleY,
                 settings::Theta::ScaleZ});
  entity.addComponent<Rendering::Mesh>(capsuleMesh);
  entity.addComponent<components::Color>(settings::Theta::Color);
  entity.addComponent<components::PlayerTag>(
      components::PlayerTag{.playerIndex = 1});
  entity.addComponent<ChargeableTag>(ChargeableTag{.isCharged = false});
  entity.addComponent<components::NetworkObj>();
  entity.getComponents<components::NetworkObj>().mesh = MeshType::Theta;

  JPH::Ref<JPH::Shape> shape = new CapsuleShape(
      settings::Theta::CapsuleHalfHeight, settings::Theta::CapsuleRadius);

  // Create physics body — bigger, heavier capsule
  BodyCreationSettings bodySettings(
      shape, RVec3(position.x, settings::Theta::GroundY, position.y),
      Quat::sIdentity(), EMotionType::Dynamic, NCL::Physics::Layers::MOVING);
  bodySettings.mOverrideMassProperties =
      EOverrideMassProperties::CalculateInertia;
  bodySettings.mMassPropertiesOverride.mMass = mass;
  bodySettings.mLinearDamping = settings::Physics::LinearDamping;
  bodySettings.mGravityFactor = settings::Theta::GravityScale;
  bodySettings.mAllowedDOFs =
      EAllowedDOFs::TranslationX | EAllowedDOFs::TranslationY |
      EAllowedDOFs::TranslationZ | EAllowedDOFs::RotationY;

  Body* body = bodyInterface.CreateBody(bodySettings);
  bodyInterface.AddBody(body->GetID(), EActivation::Activate);
  bodyID = body->GetID();
  entity.addComponent<JPH::BodyID>(bodyID);

  if (audioSystem) {
    audioSystem->createSound((NCL::Assets::SOUNDSDIR + "lockdown.wav").c_str(),
                             FMOD_DEFAULT, nullptr, &lockdownSound);
    audioSystem->createSound(
        (NCL::Assets::SOUNDSDIR + "lockdown_reversed.wav").c_str(),
        FMOD_DEFAULT, nullptr, &lockdownSoundReversed);
    audioSystem->createSound(
        (NCL::Assets::SOUNDSDIR + "ground_slam.wav").c_str(), FMOD_DEFAULT,
        nullptr, &groundSlamSound);
    audioSystem->createSound(
        (NCL::Assets::SOUNDSDIR + "theta_land.wav").c_str(), FMOD_DEFAULT,
        nullptr, &landSound);
  }
}

// ── HandleInput ────────────────────────────────────────────────────────────

void ThetaCharacter::HandleInput(float dt) {
  if (!entity.isValid())
    return;

  const Keyboard* kb = Window::GetKeyboard();

  float moveX = 0.0f;
  float moveZ = 0.0f;

  bool jumpDown = false;
  bool slamDown = false;
  bool lockdownDown = false;

  if (kb) {
    if (kb->KeyDown(KeyCodes::W))
      moveZ += 1.0f;
    if (kb->KeyDown(KeyCodes::S))
      moveZ -= 1.0f;
    if (kb->KeyDown(KeyCodes::A))
      moveX -= 1.0f;
    if (kb->KeyDown(KeyCodes::D))
      moveX += 1.0f;

    jumpDown = jumpDown || kb->KeyDown(KeyCodes::SPACE);
    slamDown = slamDown || kb->KeyDown(KeyCodes::F);
    lockdownDown = lockdownDown || kb->KeyDown(KeyCodes::Q);
  }

#ifdef _WIN32
  XINPUT_STATE state{};
  if (XInputGetState(0, &state) == ERROR_SUCCESS) {
    const SHORT lx = state.Gamepad.sThumbLX;
    const SHORT ly = state.Gamepad.sThumbLY;
    const SHORT deadzone = XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE;

    float padX = 0.0f;
    float padZ = 0.0f;

    if (std::abs(lx) > deadzone) {
      padX = static_cast<float>(lx) / 32767.0f;
    }
    if (std::abs(ly) > deadzone) {
      padZ = static_cast<float>(ly) / 32767.0f;
    }

    moveX += padX;
    moveZ += padZ;

    const WORD buttons = state.Gamepad.wButtons;
    jumpDown = jumpDown || (buttons & XINPUT_GAMEPAD_A);
    slamDown = slamDown || (buttons & XINPUT_GAMEPAD_X);
    lockdownDown = lockdownDown || (buttons & XINPUT_GAMEPAD_B);
  }
#endif

#ifdef _PS5
  // PS5 controller mapping: axes 0/1 = left stick x/y, buttons indices:
  // 0=Triangle,1=Circle,2=Cross,3=Square
  auto win = static_cast<NCL::PS5::PS5Window*>(NCL::Window::GetWindow());
  if (win && win->GetController()) {
    const float dead = 0.15f;
    float padX = win->GetController()->GetAxis(0);
    float padZ = -win->GetController()->GetAxis(1);
    if (std::fabs(padX) > dead) {
      moveX += padX;
    }
    if (std::fabs(padZ) > dead) {
      moveZ += padZ;
    }

    // Map to same semantics used on Windows:
    // jump -> Cross (2), slam -> Square (3), lockdown -> Circle (1)
    jumpDown = jumpDown || win->GetController()->GetButton(2);
    slamDown = slamDown || win->GetController()->GetButton(3);
    lockdownDown = lockdownDown || win->GetController()->GetButton(1);
  }
#endif

  bool lockdownEdge = lockdownDown && !lockdownKeyWasDown;
  lockdownKeyWasDown = lockdownDown;

  if (lockdownEdge) {
    isLockedDown = !isLockedDown;
    if (isLockedDown) {
      bodyInterface.SetLinearVelocity(bodyID, Vec3(0, 0, 0));
      bodyInterface.SetMotionType(bodyID, EMotionType::Kinematic,
                                  EActivation::DontActivate);

      if (audioSystem && lockdownSound) {
        audioSystem->playSound(lockdownSound, nullptr, false, &lockdownChannel);
        if (lockdownChannel) {
          lockdownChannel->setPitch(0.5f);
        }
      }
    } else {
      bodyInterface.SetMotionType(bodyID, EMotionType::Dynamic,
                                  EActivation::Activate);

      if (audioSystem && lockdownSoundReversed) {
        audioSystem->playSound(lockdownSoundReversed, nullptr, false,
                               &lockdownChannel);
      }
    }
  }

  if (isLockedDown) {
    return;
  }

  bool jumpEdge = jumpDown && !jumpKeyWasDown;
  jumpKeyWasDown = jumpDown;

  bool slamEdge = slamDown && !slamKeyWasDown;
  slamKeyWasDown = slamDown;

  prevYVelocity = bodyInterface.GetLinearVelocity(bodyID).GetY();

  float len = std::sqrt(moveX * moveX + moveZ * moveZ);
  if (len > 1.0f) {
    moveX /= len;
    moveZ /= len;
  }

  ApplyMovement(moveX, moveZ, moveSpeed);

  if (jumpEdge && grounded) {
    PerformJump(jumpImpulse);
  }

  if (slamEdge && !grounded) {
    slamActivated = true;
    bodyInterface.AddImpulse(bodyID, Vec3(0, -settings::Theta::SlamImpulse, 0));
  }

  if (grounded && slamActivated) {
    slamActivated = false;

    if (audioSystem && groundSlamSound) {
      audioSystem->playSound(groundSlamSound, nullptr, false,
                             &groundSlamChannel);
    }

    PerformGroundSlam();
  }
}
void ThetaCharacter::ApplyNetworkInput(float moveX, float moveZ, bool jump,
                                       bool actionF, bool actionQ) {
  if (!entity.isValid())
    return;

  if (actionQ && !lockdownKeyWasDown) {
    isLockedDown = !isLockedDown;
    if (isLockedDown) {
      bodyInterface.SetLinearVelocity(bodyID, JPH::Vec3(0, 0, 0));
      bodyInterface.SetMotionType(bodyID, JPH::EMotionType::Kinematic,
                                  JPH::EActivation::DontActivate);
    } else {
      bodyInterface.SetMotionType(bodyID, JPH::EMotionType::Dynamic,
                                  JPH::EActivation::Activate);
    }
  }
  lockdownKeyWasDown = actionQ;

  if (isLockedDown)
    return;

  bool jumpEdge = jump && !jumpKeyWasDown;
  jumpKeyWasDown = jump;

  bool slamPressed = actionF && !slamKeyWasDown;
  slamKeyWasDown = actionF;

  prevYVelocity = bodyInterface.GetLinearVelocity(bodyID).GetY();

  float len = sqrtf(moveX * moveX + moveZ * moveZ);
  if (len > 1.0f) {
    moveX /= len;
    moveZ /= len;
  }

  ApplyMovement(moveX, moveZ, moveSpeed);

  if (jumpEdge && grounded) {
    PerformJump(jumpImpulse);
  }

  if (slamPressed && !grounded) {
    slamActivated = true;
    bodyInterface.AddImpulse(bodyID,
                             JPH::Vec3(0, -settings::Theta::SlamImpulse, 0));
  }

  if (grounded && slamActivated) {
    slamActivated = false;
    PerformGroundSlam();
  }
}

// ── Update ─────────────────────────────────────────────────────────────────

void ThetaCharacter::Update(float dt) {
  PlayerCharacter::Update(dt);

  // Tick down charge timer
  if (entity.isValid() && entity.hasAllComponents<ChargeableTag>()) {
    auto& charge = entity.getComponents<ChargeableTag>();
    if (charge.isCharged) {
      charge.chargeTimer -= dt;
      if (charge.chargeTimer <= 0.0f) {
        charge.isCharged = false;
        charge.chargeTimer = 0.0f;
        // Restore default color
        if (entity.hasAllComponents<components::Color>()) {
          entity.getComponents<components::Color>().color =
              settings::Theta::Color;
        }
      }
    }
  }
}

bool ThetaCharacter::IsCharged() {
  if (entity.isValid() && entity.hasAllComponents<ChargeableTag>()) {
    return entity.getComponents<ChargeableTag>().isCharged;
  }
  return false;
}

// ── Water Vulnerability (immune when charged) ──────────────────────────────

void ThetaCharacter::TakeDamage(float amount, ElementType type) {
  if (type == ElementType::Water) {
    if (IsCharged()) {
      return; // Electric charge makes Theta immune to water
    }
    health = 0.0f; // Instant death — rusting
    return;
  }
  PlayerCharacter::TakeDamage(amount, type);
}

// ── HUD ────────────────────────────────────────────────────────────────────

void ThetaCharacter::DrawHUD(float& yOffset) {
  if (!entity.isValid())
    return;

  auto pos =
      entity.getComponents<components::Transform>().getLocal().GetPosition();
  char buf[128];
  const char* stateStr =
      isLockedDown ? "LOCKED" : (IsCharged() ? "CHARGED" : "FREE");
  snprintf(buf, sizeof(buf), "Theta HP: %.0f/%.0f | %s | Pos: %.1f, %.1f, %.1f",
           health, maxHealth, stateStr, pos.x, pos.y, pos.z);
  Debug::Print(buf, Vector2(5, yOffset), Debug::YELLOW);
  yOffset += 5.0f;
}

// ── Ground Slam AoE ────────────────────────────────────────────────────────

void ThetaCharacter::PerformGroundSlam() {
  if (!entity.isValid())
    return;

  auto thetaPos =
      entity.getComponents<components::Transform>().getLocal().GetPosition();

  auto& ecs = scene.getEcs();

  // Phase 1: Collect dynamic bodies within slam radius (under lock)
  struct SlamTarget {
    JPH::BodyID id;
    float nx, nz, force;
  };
  std::vector<SlamTarget> targets;

  auto bodyView = ecs.view<JPH::BodyID, components::Transform>();
  for (auto [e, bId, transform] : bodyView.each()) {
    if (e == entity.getHandle())
      continue;

    auto pos = transform.getLocal().GetPosition();
    float dx = pos.x - thetaPos.x;
    float dz = pos.z - thetaPos.z;
    float dist = sqrtf(dx * dx + dz * dz);

    if (dist < settings::Theta::SlamRadius && dist > 0.01f) {
      // Check if body is dynamic while holding the lock
      bool isDynamic = false;
      {
        JPH::BodyLockRead lock(physics.GetBodyLockInterface(), bId);
        isDynamic = lock.Succeeded() && !lock.GetBody().IsStatic();
      } // lock released here

      if (isDynamic) {
        float nx = dx / dist;
        float nz = dz / dist;
        float falloff = 1.0f - (dist / settings::Theta::SlamRadius);
        float force = settings::Theta::SlamForce * falloff;
        targets.push_back({bId, nx, nz, force});
      }
    }
  }

  // Phase 2: Apply impulses (no lock held)
  for (auto& t : targets) {
    bodyInterface.AddImpulse(
        t.id, Vec3(t.nx * t.force, t.force * 0.5f, t.nz * t.force));
  }

  CheckPressurePlates();
}

// ── Check Pressure Plates ──────────────────────────────────────────────────

void ThetaCharacter::CheckPressurePlates() {
  if (!entity.isValid())
    return;

  auto thetaPos =
      entity.getComponents<components::Transform>().getLocal().GetPosition();

  auto& ecs = scene.getEcs();
  auto plateView = ecs.view<PressurePlate, components::Transform>();

  for (auto [e, plate, plateT] : plateView.each()) {
    if (plate.isActivated)
      continue;

    auto platePos = plateT.getLocal().GetPosition();
    float dx = thetaPos.x - platePos.x;
    float dz = thetaPos.z - platePos.z;
    float dist = sqrtf(dx * dx + dz * dz);

    if (dist < settings::Theta::PlateSize && mass >= plate.requiredMass) {
      plate.isActivated = true;
      if (ecs.all_of<components::Color>(e)) {
        ecs.get<components::Color>(e).color = settings::Theta::PlateOnColor;
      }
    }
  }
}

void ThetaCharacter::OnLand() {
  audioSystem->playSound(landSound, nullptr, false, &landChannel);
  landChannel->setPitch(0.1f);
}
