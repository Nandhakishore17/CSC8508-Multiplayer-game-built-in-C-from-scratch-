#pragma once

#include "StateMachine.h"
#include <Vector.h>
#include <ecs/entity.hpp>
#include <scene.hpp>
#include <fmod.hpp>
#include "../Audio/AudioManager.h"
#include <vector>
using namespace NCL::Maths;
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/PhysicsSystem.h>

namespace NCL::CSC8503 {

  // Forward declarations
  class NavigationMesh;
  class PlayerCharacter;

  // Enemy type enumeration
  enum class EnemyType {
    Rock, // Heavy, slow, high damage
    Water // Fast, agile, lower damage
  };

  // Type-specific parameters for different enemy variants
  struct EnemyTypeParams {
    float patrolSpeed = 5.0f;
    float chaseSpeed = 10.0f;
    float chaseRange = 15.0f;
    float attackRange = 3.0f;
    float lostSightDelay = 2.0f;
    float maxHealth = 100.0f;
    float attackDamage = 10.0f;
    float attackCooldown = 1.5f;
    Vector4 color = {1.0f, 0.2f, 0.2f, 0.0f}; // rgba
    Vector3 scale = {0.8f, 1.5f, 0.8f};
  };

  struct EnemyHealth {
    float currentHealth = 100.0f;
    float maxHealth = 100.0f;
    bool isAlive = true;

    void TakeDamage(float damageAmount) {
      if (!isAlive)
        return;
      currentHealth -= damageAmount;
      if (currentHealth <= 0.0f) {
        currentHealth = 0.0f;
        isAlive = false;
      }
    }
  };

  struct EnemyAttack {
    float attackDamage = 10.0f;
    float attackCooldown = 1.5f;
    float attackTimer = 0.0f;
    bool canAttack = true;

    // Dash attack properties
    bool isDashing = false;
    float dashSpeed = 20.0f;
    float dashDuration = 0.5f;
    float dashTimer = 0.0f;
    Vector3 dashDirection;

    void ResetAttack() {
      attackTimer = attackCooldown;
      canAttack = false;
    }

    void UpdateCooldown(float dt) {
      if (attackTimer > 0.0f) {
        attackTimer -= dt;
        if (attackTimer <= 0.0f) {
          canAttack = true;
        }
      }
    }

    void StartDash(const Vector3& direction) {
      isDashing = true;
      dashTimer = dashDuration;
      dashDirection = direction;
    }

    void UpdateDash(float dt) {
      if (isDashing) {
        dashTimer -= dt;
        if (dashTimer <= 0.0f) {
          isDashing = false;
        }
      }
    }
  };

  // ECS component to store enemy AI data
  struct EnemyAI {
    EnemyType type = EnemyType::Rock;
    EnemyTypeParams typeParams;

    std::vector<ecs::EntityHandle> playerHandles;
    ecs::EntityHandle currentTargetPlayer;

    // Patrol
    Vector3 patrolPointA;
    Vector3 patrolPointB;
    Vector3 currentTarget;
    bool movingToA = true;

    // AI parameters
    float patrolSpeed = 5.0f;
    float chaseSpeed = 10.0f;
    float chaseRange = 15.0f;
    float attackRange = 3.0f;

    // line of sight
    bool hasLineOfSight = false;
    bool hasPlayedAlertSound = false;
    float lostSightTimer = 0.0f;
    float lostSightDelay = 2.0f;
    Vector3 lastKnownPlayerPosition;

    // pathfinding data
    std::vector<Vector3> currentPath;
    int currentPathIndex = 0;
    float pathRecalculateTimer = 0.0f;
    float pathRecalculateInterval = 0.5f;

    StateMachine* stateMachine = nullptr;
    std::string currentStateName = "PATROL";

    FMOD::System* audioSystem = nullptr;

    FMOD::Sound* attackSound = nullptr;
    FMOD::Sound* deathSound = nullptr;
    FMOD::Sound* alertSound = nullptr;
  };

  // Manager class for enemy AI system
  class EnemySystem {
  public:
    EnemySystem(NCL::Scene& scene, JPH::BodyInterface& body_interface,
                JPH::PhysicsSystem& physics, NavigationMesh* navMesh = nullptr);
    ~EnemySystem();

    // Set player character references for damage
    void SetPlayerCharacters(PlayerCharacter* zetaChar,
                             PlayerCharacter* thetaChar) {
      zetaCharacter = zetaChar;
      thetaCharacter = thetaChar;
    }

    // Create an enemy entity with AI - default type (Rock)
    ecs::Entity SpawnEnemy(const Vector3& position, const Vector3& patrolA,
                           const Vector3& patrolB,
                           const std::vector<ecs::EntityHandle>& playerHandles);

    // Create an enemy entity with specific type
    ecs::Entity
    SpawnEnemyOfType(EnemyType type, const Vector3& position,
                     const Vector3& patrolA, const Vector3& patrolB,
                     const std::vector<ecs::EntityHandle>& playerHandles);

    ecs::Entity
    RaycastFind(const JPH::Vec3& rayOrigin, const NCL::Maths::Vector3& dir,
                const float rayLength = 1000.0f,
                const ecs::EntityHandle& ignoreEntity = ecs::EntityHandle());

    // Update all enemies
    void UpdateEnemies(float dt);
    void DamageEnemy(ecs::EntityHandle enemyHandle, float damageAmount);
    bool IsEnemyAlive(ecs::EntityHandle enemyHandle) const;
    float GetEnemyHealth(ecs::EntityHandle enemyHandle) const;
    void CheckProjectileEnemyCollisions(
        const std::vector<ecs::EntityHandle>& projectiles,
        float projectileDamage = 80.0f);

    void SetEnemyDestroyCallback(std::function<void(int networkID)> cb) {
      onEnemyDestroyed = std::move(cb);
    }

  private:
    EnemyTypeParams GetTypeParams(EnemyType type) const;

    void InitializeStateMachine(EnemyAI& ai, ecs::EntityHandle enemyHandle);

    // State behaviors
    void PatrolBehavior(ecs::EntityHandle enemyHandle, EnemyAI& ai, float dt);
    void ChaseBehavior(ecs::EntityHandle enemyHandle, EnemyAI& ai, float dt);
    void AttackBehavior(ecs::EntityHandle enemyHandle, EnemyAI& ai, float dt);

    // Attack behaviors - type specific
    void RockEnemyAttack(ecs::EntityHandle enemyHandle, EnemyAI& ai,
                         EnemyAttack& attack, float dt);
    void WaterEnemyAttack(ecs::EntityHandle enemyHandle, EnemyAI& ai,
                          EnemyAttack& attack, float dt);

    PlayerCharacter* zetaCharacter = nullptr;
    PlayerCharacter* thetaCharacter = nullptr;

    // Helper methods
    float GetDistanceToPlayer(const ecs::EntityHandle& enemyHandle,
                              const EnemyAI& ai) const;

    bool CanSeePlayer(const ecs::EntityHandle& enemyHandle,
                      const EnemyAI& ai) const;

    ecs::EntityHandle
    FindClosestVisiblePlayer(const ecs::EntityHandle& enemyHandle,
                             const EnemyAI& ai) const;

    // Pathfinding functions
    bool FindPath(const Vector3& start, const Vector3& end,
                  std::vector<Vector3>& outPath);
    void FollowPath(ecs::EntityHandle enemyHandle, EnemyAI& ai, float speed,
                    float dt);
    void DrawDebugInfo(ecs::EntityHandle enemyHandle, const EnemyAI& ai);

    NCL::Scene& scene;
    JPH::BodyInterface& bodyInterface;
    JPH::PhysicsSystem& physics;
    NavigationMesh* navigationMesh;

    int enemySerial = 0;

    std::function<void(int)> onEnemyDestroyed;
  };

} // namespace NCL::CSC8503