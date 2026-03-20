#include "ZetaCharacter.h"

#include "components/color.hpp"
#include "components/lights.hpp"
#include "components/networkObj.hpp"
#include "components/player.hpp"
#include "components/transform.hpp"

#include "Debug.h"
#include "NetworkSync.h"
#include "Window.h"
#include "settings/PhysicsSettings.hpp"
#include "settings/ZetaSettings.hpp"

#include <cmath>

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>

#include "PhysicsSetup.h"

#include "Assets.h"
#include "fmod.hpp"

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

namespace {
  struct MarkedForDestroy {};
} // namespace

// ── Construction ───────────────────────────────────────────────────────────

ZetaCharacter::ZetaCharacter(NCL::Scene& scene, JPH::PhysicsSystem& physics,
                             JPH::BodyInterface& bi,
                             const NCL::Rendering::Mesh& capsuleMesh,
                             const NCL::Rendering::Mesh& inSphereMesh,
                             const Vector2& position)
    : PlayerCharacter(scene, physics, bi), sphereMesh(inSphereMesh) {
  // Configure base-class fields
  health = settings::Zeta::MaxHealth;
  maxHealth = settings::Zeta::MaxHealth;
  mass = settings::Zeta::Mass;
  moveSpeed = settings::Zeta::MoveSpeed;
  jumpImpulse = settings::Zeta::JumpImpulse;
  capsuleHalfExtent = 1.5f; // 0.5 radius + 1.0 half-height
  maxJumps = settings::Zeta::MaxJumps;

  // Create entity
  entity = scene.createEntity("Zeta");
  auto& t = entity.addComponent<components::Transform>();
  t.getLocalMut()
      .SetPosition({position.x, settings::Zeta::GroundY, position.y})
      .SetScale({settings::Zeta::ScaleX, settings::Zeta::ScaleY,
                 settings::Zeta::ScaleZ});
  entity.addComponent<Rendering::Mesh>(capsuleMesh);
  entity.addComponent<components::Color>(settings::Zeta::Color);
  entity.addComponent<components::PlayerTag>(
      components::PlayerTag{.playerIndex = 0});
  entity.addComponent<components::NetworkObj>();
  entity.getComponents<components::NetworkObj>().mesh = MeshType::Zeta;

  // Create physics body
  JPH::Ref<JPH::Shape> shape = new CapsuleShape(0.5f, 1.0f);

  BodyCreationSettings bodySettings(
      shape, RVec3(position.x, settings::Zeta::GroundY, position.y),
      Quat::sIdentity(), EMotionType::Dynamic, NCL::Physics::Layers::MOVING);
  bodySettings.mOverrideMassProperties =
      EOverrideMassProperties::CalculateInertia;
  bodySettings.mMassPropertiesOverride.mMass = mass;
  bodySettings.mLinearDamping = settings::Physics::LinearDamping;
  bodySettings.mGravityFactor = settings::Zeta::GravityScale;
  bodySettings.mAllowedDOFs =
      EAllowedDOFs::TranslationX | EAllowedDOFs::TranslationY |
      EAllowedDOFs::TranslationZ | EAllowedDOFs::RotationY;

  Body* body = bodyInterface.CreateBody(bodySettings);
  bodyInterface.AddBody(body->GetID(), EActivation::Activate);
  bodyID = body->GetID();
  entity.addComponent<JPH::BodyID>(bodyID);

  auto lEntity = scene.createEntity("Zeta Light");
  auto& lT = lEntity.addComponent<components::Transform>();
  lT.getLocalMut().SetPosition({0, 4.0f, 0});
  lT.setParent(entity);

  lEntity.addComponent<components::PointLight>(settings::Zeta::Color, 10.0f,
                                               10.0f);

  if (audioSystem) {
    audioSystem->createSound((NCL::Assets::SOUNDSDIR + "zap.wav").c_str(),
                             FMOD_DEFAULT, nullptr, &zapSound);
    audioSystem->createSound(
        (NCL::Assets::SOUNDSDIR + "cable_teleport.mp3").c_str(), FMOD_DEFAULT,
        nullptr, &cableTeleportSound);
    audioSystem->createSound((NCL::Assets::SOUNDSDIR + "land.wav").c_str(),
                             FMOD_DEFAULT, nullptr, &landSound);
    audioSystem->createSound((NCL::Assets::SOUNDSDIR + "jump.wav").c_str(),
                             FMOD_DEFAULT, nullptr, &jumpSound);
    audioSystem->createSound(
        (NCL::Assets::SOUNDSDIR + "projectile_hit.aiff").c_str(), FMOD_DEFAULT,
        nullptr, &projectileHitSound);
  }
}

// ── HandleInput ────────────────────────────────────────────────────────────

void ZetaCharacter::HandleInput(float dt) {
  if (!entity.isValid())
    return;

  const Keyboard* kb = Window::GetKeyboard();

  float moveX = 0.0f;
  float moveZ = 0.0f;
  bool jumpDown = false;
  bool fireDown = false;
  bool interactDown = false;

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
    fireDown = fireDown || kb->KeyDown(KeyCodes::F);
    interactDown = interactDown || kb->KeyDown(KeyCodes::E);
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
    fireDown = fireDown || (buttons & XINPUT_GAMEPAD_X);
    interactDown = interactDown || (buttons & XINPUT_GAMEPAD_B);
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
    // Apply small deadzone
    if (std::fabs(padX) > dead) {
      moveX += padX;
    }
    if (std::fabs(padZ) > dead) {
      moveZ += padZ;
    }

    // Map to same semantics used on Windows:
    // jump -> Cross (index 2), fire -> Square (3), interact -> Circle (1)
    jumpDown = jumpDown || win->GetController()->GetButton(2);
    fireDown = fireDown || win->GetController()->GetButton(3);
    interactDown = interactDown || win->GetController()->GetButton(1);
  }
#endif

  float len = std::sqrt(moveX * moveX + moveZ * moveZ);
  if (len > 1.0f) {
    moveX /= len;
    moveZ /= len;
  }

  bool jumpEdge = jumpDown && !jumpKeyWasDown;
  jumpKeyWasDown = jumpDown;

  bool firePressed = fireDown && !fireKeyWasDown;
  fireKeyWasDown = fireDown;

  bool interactPressed = interactDown && !interactKeyWasDown;
  interactKeyWasDown = interactDown;

  ApplyMovement(moveX, moveZ, moveSpeed);

  if (jumpEdge && jumpCount < maxJumps) {
    if (jumpCount > 0) {
      Vec3 v = bodyInterface.GetLinearVelocity(bodyID);
      bodyInterface.SetLinearVelocity(bodyID, Vec3(v.GetX(), 0.0f, v.GetZ()));
    }

    PerformJump(jumpImpulse);

    jumpCount++;
    if (audioSystem && jumpSound) {
      audioSystem->playSound(jumpSound, nullptr, false, &jumpChannel);
      if (jumpChannel) {
        float pitch = 0.5f + (0.5f * (jumpCount));
        jumpChannel->setPitch(pitch);
      }
    }
  }

  if (firePressed) {
    FireZap(moveX, moveZ);
  }

  if (interactPressed) {
    CheckCableTeleport();
  }
}

void ZetaCharacter::ApplyNetworkInput(float moveX, float moveZ, bool jump,
                                      bool actionF, bool actionQ) {
  if (!entity.isValid())
    return;

  float len = sqrtf(moveX * moveX + moveZ * moveZ);
  if (len > 1.0f) {
    moveX /= len;
    moveZ /= len;
  }
  ApplyMovement(moveX, moveZ, moveSpeed);

  bool jumpEdge = jump && !jumpKeyWasDown;
  jumpKeyWasDown = jump;

  if (jumpEdge && jumpCount < maxJumps) {
    if (jumpCount > 0) {
      JPH::Vec3 v = bodyInterface.GetLinearVelocity(bodyID);
      bodyInterface.SetLinearVelocity(bodyID,
                                      JPH::Vec3(v.GetX(), 0.0f, v.GetZ()));
    }
    PerformJump(jumpImpulse);
    jumpCount++;
  }

  if (actionF) {
    FireZap(moveX, moveZ);
  }

  if (actionQ) {
    CheckCableTeleport();
  }
}
// ── Update ─────────────────────────────────────────────────────────────────

void ZetaCharacter::Update(float dt) {
  PlayerCharacter::Update(dt);
  UpdateProjectiles(dt);
  CheckProjectileCollisions();

  if (cableSoundTimer > 0.0f) {
    cableSoundTimer -= dt;
    if (cableSoundTimer <= 0.0f) {
      if (cableTeleportChannel)
        cableTeleportChannel->stop();
    }
  }

  audioSystem->update();
}

// ── Rock Vulnerability ─────────────────────────────────────────────────────

void ZetaCharacter::TakeDamage(float amount, ElementType type) {
  if (type == ElementType::Rock) {
    amount *= settings::Zeta::RockDamageMulti;
  }
  PlayerCharacter::TakeDamage(amount, type);
}

// ── HUD ────────────────────────────────────────────────────────────────────

void ZetaCharacter::DrawHUD(float& yOffset) {
  if (!entity.isValid())
    return;

  auto pos =
      entity.getComponents<components::Transform>().getLocal().GetPosition();
  char buf[128];
  snprintf(buf, sizeof(buf),
           "Zeta HP: %.0f/%.0f | Jumps: %d/%d | Pos: %.1f, %.1f, %.1f", health,
           maxHealth, jumpCount, maxJumps, pos.x, pos.y, pos.z);
  Debug::Print(buf, Vector2(5, yOffset), Debug::CYAN);
  yOffset += 5.0f;
}

// ── Fire Zap ───────────────────────────────────────────────────────────────

void ZetaCharacter::FireZap(float moveX, float moveZ) {

  audioSystem->playSound(zapSound, nullptr, false, &zapChannel);
  auto playerPos =
      entity.getComponents<components::Transform>().getLocal().GetPosition();

  float dirX = (fabsf(moveX) > 0.01f) ? moveX : 0.0f;
  float dirZ = (fabsf(moveZ) > 0.01f) ? moveZ : 1.0f;
  float dirLen = sqrtf(dirX * dirX + dirZ * dirZ);
  if (dirLen > 0.01f) {
    dirX /= dirLen;
    dirZ /= dirLen;
  }

  NCL::Maths::Vector3 dir{dirX, 0, dirZ};
  float r = settings::Zeta::ProjectileRadius;

  auto proj = scene.createEntity("Zap");
  auto& pt = proj.addComponent<components::Transform>();
  NCL::Maths::Vector3 spawnPos = playerPos;
  spawnPos.x += dir.x * 1.5f;
  spawnPos.z += dir.z * 1.5f;
  pt.getLocalMut().SetPosition(spawnPos).SetScale({r, r, r});
  proj.addComponent<Rendering::Mesh>(sphereMesh);
  proj.addComponent<components::Color>(settings::Zeta::ProjectileColor);
  proj.addComponent<Projectile>(Projectile{
      .element = ElementType::Electric,
      .lifetime = 0.0f,
      .maxLifetime = settings::Zeta::ProjectileLifetime,
      .speed = settings::Zeta::ProjectileSpeed,
      .direction = dir,
  });

  JPH::Ref<JPH::Shape> shape = new SphereShape(r);

  // Register for network replication so remote clients can see the projectile
  auto& netObj = proj.addComponent<components::NetworkObj>();
  netObj.networkID = nextProjectileNetID++;
  netObj.mesh = components::MeshType::Sphere;

  BodyCreationSettings projSettings(
      shape, RVec3(spawnPos.x, spawnPos.y, spawnPos.z), Quat::sIdentity(),
      EMotionType::Dynamic, NCL::Physics::Layers::MOVING);
  projSettings.mOverrideMassProperties =
      EOverrideMassProperties::CalculateInertia;
  projSettings.mMassPropertiesOverride.mMass = 0.1f;
  projSettings.mGravityFactor = 0.0f;

  Body* projBody = bodyInterface.CreateBody(projSettings);
  bodyInterface.AddBody(projBody->GetID(), EActivation::Activate);
  bodyInterface.SetLinearVelocity(
      projBody->GetID(), Vec3(dir.x * settings::Zeta::ProjectileSpeed, 0,
                              dir.z * settings::Zeta::ProjectileSpeed));
  proj.addComponent<JPH::BodyID>(projBody->GetID());

  projectiles.push_back(ProjectileInfo{
      .handle = proj.getHandle(),
      .bodyID = projBody->GetID(),
  });

  if (netcode) {
    SpawnPacket sp;
    sp.networkID = netObj.networkID;
    sp.position = spawnPos;
    sp.orientation = NCL::Maths::Quaternion();
    sp.scale = {r, r, r};
    sp.color = settings::Zeta::ProjectileColor;
    sp.meshType = components::MeshType::Sphere;
    netcode->BroadcastSpawn(sp);
  }
}

// ── Cable Teleport ─────────────────────────────────────────────────────────

void ZetaCharacter::CheckCableTeleport() {
  if (!entity.isValid())
    return;

  auto playerPos =
      entity.getComponents<components::Transform>().getLocal().GetPosition();

  auto& ecs = scene.getEcs();
  auto cableView = ecs.view<CableNode, components::Transform>();

  for (auto [e, cable, cableT] : cableView.each()) {
    auto nodePos = cableT.getLocal().GetPosition();
    float dx = playerPos.x - nodePos.x;
    float dz = playerPos.z - nodePos.z;
    float dist = sqrtf(dx * dx + dz * dz);

    if (dist < settings::Zeta::CableTriggerDist) {
      if (cable.linkedNode != ecs::INVALID_ENTITY_HANDLE &&
          ecs.valid(cable.linkedNode)) {
        auto destPos = ecs.get<components::Transform>(cable.linkedNode)
                           .getLocal()
                           .GetPosition();
        bodyInterface.SetPosition(bodyID,
                                  RVec3(destPos.x, destPos.y + 1.0f, destPos.z),
                                  EActivation::Activate);
        bodyInterface.SetLinearVelocity(bodyID, Vec3(0, 0, 0));

        if (cableTeleportChannel) {
          bool playing = false;
          cableTeleportChannel->isPlaying(&playing);
          if (playing)
            cableTeleportChannel->stop();
        }
        audioSystem->playSound(cableTeleportSound, nullptr, false,
                               &cableTeleportChannel);
        cableSoundTimer = CableSoundDuration;
      }
      break;
    }
  }
}

// ── Projectile lifetime ────────────────────────────────────────────────────

void ZetaCharacter::UpdateProjectiles(float dt) {
  auto& ecs = scene.getEcs();

  for (int i = static_cast<int>(projectiles.size()) - 1; i >= 0; --i) {
    auto& pi = projectiles[i];
    if (!ecs.valid(pi.handle)) {
      projectiles.erase(projectiles.begin() + i);
      continue;
    }

    auto& proj = ecs.get<Projectile>(pi.handle);
    proj.lifetime += dt;

    if (proj.lifetime >= proj.maxLifetime) {
      DestroyProjectile(i);
    }
  }
}

void ZetaCharacter::DestroyProjectile(int index) {
  auto& ecs = scene.getEcs();
  auto& pi = projectiles[index];

  int netID = -1;
  if (ecs.all_of<components::NetworkObj>(pi.handle)) {
    netID = ecs.get<components::NetworkObj>(pi.handle).networkID;
  }

  ecs.destroy(pi.handle);
  projectiles.erase(projectiles.begin() + index);

  if (netcode && netID >= 0) {
    netcode->BroadcastDestroy(netID);
  }
}

// ── Projectile collisions (Generator + Water enemies) ──────────────────────

void ZetaCharacter::CheckProjectileCollisions() {
  auto& ecs = scene.getEcs();
  const JPH::NarrowPhaseQuery& narrowPhase = physics.GetNarrowPhaseQuery();

  for (int i = static_cast<int>(projectiles.size()) - 1; i >= 0; --i) {
    auto& pi = projectiles[i];
    if (!ecs.valid(pi.handle))
      continue;

    auto& proj = ecs.get<Projectile>(pi.handle);
    if (proj.element != ElementType::Electric)
      continue;

    JPH::RVec3 projPos = bodyInterface.GetCenterOfMassPosition(pi.bodyID);

    JPH::SphereShape queryShape(settings::Zeta::ProjectileRadius * 2.0f);

    JPH::AllHitCollisionCollector<JPH::CollideShapeCollector> collector;
    narrowPhase.CollideShape(&queryShape, JPH::Vec3::sReplicate(1.0f),
                             JPH::RMat44::sTranslation(projPos),
                             JPH::CollideShapeSettings{}, JPH::RVec3::sZero(),
                             collector, {}, {},
                             JPH::IgnoreSingleBodyFilter(pi.bodyID));

    bool destroyed = false;

    if (!collector.mHits.empty()) {
      for (const JPH::CollideShapeResult& hit : collector.mHits) {
        JPH::BodyID hitBodyID = hit.mBodyID2;

        auto bodyView = ecs.view<JPH::BodyID>();
        for (auto [e, bodyId] : bodyView.each()) {
          if (bodyId != hitBodyID)
            continue;

          if (ecs.all_of<Generator>(e)) {
            auto& gen = ecs.get<Generator>(e);
            if (!gen.isOn) {
              gen.isOn = true;
              if (ecs.all_of<components::Color>(e)) {
                ecs.get<components::Color>(e).color =
                    settings::Zeta::GeneratorOnColor;
              }
            }
          } else if (ecs.all_of<EnemyTag>(e)) {
            auto& enemy = ecs.get<EnemyTag>(e);
            if (enemy.alive && enemy.element == ElementType::Water) {
              enemy.alive = false;
              enemy.health = 0;
              ecs.emplace_or_replace<MarkedForDestroy>(e);
            }
          } else if (ecs.all_of<EnemyAI, EnemyHealth>(e)) {
            if (enemySystem) {
              enemySystem->DamageEnemy(ecs::EntityHandle(e),
                                       settings::Zeta::ProjectileDamage);
            }
          }
          // Check if it's Chargeable (Theta)
          else if (ecs.all_of<ChargeableTag>(e)) {
            auto& charge = ecs.get<ChargeableTag>(e);
            charge.isCharged = true;
            charge.chargeTimer = charge.chargeDuration;
            if (ecs.all_of<components::Color>(e)) {
              ecs.get<components::Color>(e).color =
                  NCL::Maths::Vector4{0.3f, 0.8f, 1.0f, 1.0f};
            }
          }
          break;
        }
      }
      destroyed = true;
    }

    if (destroyed) {
      audioSystem->playSound(projectileHitSound, nullptr, false,
                             &projectileHitChannel);
      projectileHitChannel->setVolume(0.5f);
      DestroyProjectile(i);
    }
  }

  auto destroyView = ecs.view<MarkedForDestroy>();
  for (auto [e] : destroyView.each()) {
    if (netcode && ecs.all_of<components::NetworkObj>(e)) {
      auto& netObj = ecs.get<components::NetworkObj>(e);
      if (netObj.networkID >= 0) {
        netcode->BroadcastDestroy(netObj.networkID);
      }
    }
    ecs.destroy(e);
  }
}

void ZetaCharacter::OnLand() {
  jumpCount = 0;
  audioSystem->playSound(landSound, nullptr, false, &landChannel);
}
