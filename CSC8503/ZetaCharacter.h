#pragma once

#include "EnemyGameObject.h"
#include "Mesh.h"
#include "PlayerCharacter.h"

#include <vector>

#include "fmod.hpp"

class NetCodeSession;

namespace NCL::CSC8503 {

  class ZetaCharacter : public PlayerCharacter {
  public:
    /// Spawn Zeta into the scene and physics world.
    ZetaCharacter(NCL::Scene& scene, JPH::PhysicsSystem& physics,
                  JPH::BodyInterface& bodyInterface,
                  std::function<void(ecs::Entity&)> entityInitFunc,
                  const NCL::Rendering::Mesh& sphereMesh,
                  const Vector2& position);

    // ── PlayerCharacter interface ──────────────────────────────────
    void HandleInput(float dt) override;

    void ApplyNetworkInput(float moveX, float moveZ, bool jump, bool actionF,
                           bool actionQ) override;

    void Update(float dt) override;
    void TakeDamage(float amount, ElementType type) override;
    void DrawHUD(float& yOffset) override;
    const char* GetName() const override { return "Zeta"; }

    // ── Zeta-specific ──────────────────────────────────────────────
    int GetJumpCount() const { return jumpCount; }
    int GetMaxJumps() const { return maxJumps; }

    struct ProjectileInfo {
      ecs::EntityHandle handle;
      JPH::BodyID bodyID;
    };
    std::vector<ProjectileInfo>& GetProjectiles() { return projectiles; }

    void SetNetcode(NetCodeSession* nc) { netcode = nc; }

    void SetEnemySystem(EnemySystem* es) { enemySystem = es; }

  private:
    void FireZap(float moveX, float moveZ);
    void CheckCableTeleport();
    void UpdateProjectiles(float dt);
    void CheckProjectileCollisions();
    void DestroyProjectile(int index);
    void OnLand() override;

    const NCL::Rendering::Mesh& sphereMesh;

    int jumpCount = 0;
    int maxJumps = 2;

    bool fireKeyWasDown = false;
    bool interactKeyWasDown = false;

    std::vector<ProjectileInfo> projectiles;

    int nextProjectileNetID = 10000;
    NetCodeSession* netcode = nullptr;

    EnemySystem* enemySystem = nullptr;

    FMOD::Channel* zapChannel = nullptr;
    FMOD::Channel* cableTeleportChannel = nullptr;
    FMOD::Channel* landChannel = nullptr;
    FMOD::Channel* jumpChannel = nullptr;
    FMOD::Channel* projectileHitChannel = nullptr;

    FMOD::Sound* zapSound;
    FMOD::Sound* cableTeleportSound;
    FMOD::Sound* landSound;
    FMOD::Sound* jumpSound;
    FMOD::Sound* projectileHitSound;

    float cableSoundTimer = 0.0f;
    static constexpr float CableSoundDuration = 0.5f;
  };

} // namespace NCL::CSC8503
