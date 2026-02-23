#pragma once

#include "GameTechRendererInterface.h"
#include "Shader.h"
#include "scene.hpp"

#include <ecs/entity.hpp>
#include <vector>

#include <Jolt/Jolt.h>

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyActivationListener.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>

namespace NCL::CSC8503 {

  /// Co-op puzzle-platformer level (TestLevel2).
  /// Two characters ¡ª Zeta (fast / electric) and Theta (heavy / strong) ¡ª
  /// must work together to solve puzzles and reach the goal.
  class CoopLevel {
  public:
    CoopLevel(NCL::Scene& scene, GameTechRendererInterface& renderer,
              JPH::PhysicsSystem& physics);
    ~CoopLevel();

    void UpdateGame(float dt);

  private:
    // ©¤©¤ Initialisation ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤
    void InitialiseAssets();
    void InitWorld();

    void SpawnZeta(float x, float y, float z);
    void SpawnTheta(float x, float y, float z);
    void BuildLevel();

    // ©¤©¤ Per-frame systems (high-cohesion, each does one job) ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤
    void HandleCharacterSwitch();
    void HandleActiveInput(float dt);
    void HandleZapAbility(float dt);
    void HandleDoubleJump(float dt);
    void HandleLockdown();
    void HandleGroundSlam(float dt);
    void HandleCableTeleport();

    void UpdateZapProjectiles(float dt);
    void UpdatePressurePlates();
    void UpdatePuzzleDoors(float dt);
    void UpdatePowerGenerators();
    void UpdatePoweredDoors(float dt);
    void UpdateWaterHazards(float dt);
    void UpdateChargeable(float dt);

    void UpdateAbilityParticles(float dt);

    void UpdateCamera(float dt);
    void SyncPhysicsToTransforms();
    void DrawHUD();

    // ©¤©¤ Helpers ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤
    ecs::Entity CreateBox(const char* name, float x, float y, float z,
                          float sx, float sy, float sz,
                          NCL::Maths::Vector4 color, bool isStatic);
    ecs::Entity CreateSphere(const char* name, float x, float y, float z,
                             float radius, NCL::Maths::Vector4 color,
                             bool isStatic);

    void SpawnAbilityParticle(NCL::Maths::Vector3 pos,
                              NCL::Maths::Vector3 vel,
                              NCL::Maths::Vector4 color, float size,
                              float lifetime);

    // ©¤©¤ Data ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤
    NCL::Scene& scene;
    GameTechRendererInterface& renderer;
    JPH::PhysicsSystem& physics;
    JPH::TempAllocatorImpl tempAllocator{10 * 1024 * 1024};

    JPH::JobSystemThreadPool jobSystem{
        JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers,
        static_cast<int>(std::thread::hardware_concurrency() - 1)};

    JPH::BodyInterface* bodyInterface = nullptr;

    // Assets
    NCL::Rendering::Mesh cubeMesh{};
    NCL::Rendering::Mesh capsuleMesh{};
    NCL::Rendering::Mesh sphereMesh{};
    NCL::Rendering::SharedShader basicShader = nullptr;
    NCL::Rendering::SharedTexture skybox = nullptr;

    // Entities
    ecs::Entity zetaEntity{};
    ecs::Entity thetaEntity{};
    ecs::Entity cameraEntity{};

    // Projectiles
    struct ProjectileInfo {
      ecs::EntityHandle handle;
      JPH::BodyID bodyID;
      float lifetime;
      float maxLifetime;
    };
    std::vector<ProjectileInfo> projectiles;

    // Ability VFX particles
    struct VfxParticle {
      ecs::EntityHandle handle;
      JPH::BodyID bodyID;
      float lifetime;
      float maxLifetime;
    };
    std::vector<VfxParticle> abilityParticles;
  };

} // namespace NCL::CSC8503
