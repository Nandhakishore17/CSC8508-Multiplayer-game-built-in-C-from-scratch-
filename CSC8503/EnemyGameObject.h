#pragma once

#include "StateMachine.h"
#include <ecs/entity.hpp>
#include <Jolt/Jolt.h>
#include <Vector.h>
#include <scene.hpp>
using namespace NCL::Maths;
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/PhysicsSystem.h>

namespace NCL::CSC8503 {


  // ECS component to store enemy AI data
  struct EnemyAI {
    StateMachine* stateMachine = nullptr;
    ecs::EntityHandle playerHandle;
    Vector3 patrolPointA;
    Vector3 patrolPointB;
    Vector3 currentTarget;
    Vector3 lastKnownPlayerPosition;
    float patrolSpeed = 5.0f;
    float chaseSpeed = 10.0f;
    float chaseRange = 15.0f;
    float attackRange = 3.0f;
    float lostSightTimer = 0.0f;
    float lostSightDelay = 2.0f;
    bool movingToA = true;
    bool hasLineOfSight = false;
  };

  // Manager class for enemy AI system
  class EnemySystem {
  public:
    EnemySystem(NCL::Scene& scene, JPH::BodyInterface& body_interface,
                JPH::PhysicsSystem& physics);
    ~EnemySystem();

    // Create an enemy entity with AI
    ecs::Entity SpawnEnemy(const Vector3& position,
                           const Vector3& patrolA,
                           const Vector3& patrolB,
                           ecs::EntityHandle playerHandle);

    ecs::Entity
        RaycastFind(const JPH::Vec3& rayOrigin, const NCL::Maths::Vector3& dir,
                const float rayLength = 1000.0f,
                const ecs::EntityHandle& ignoreEntity = ecs::EntityHandle());

    // Update all enemies
    void UpdateEnemies(float dt);

  private:
    void InitializeStateMachine(EnemyAI& ai, ecs::EntityHandle enemyHandle);

    // State behaviors
    void PatrolBehavior(ecs::EntityHandle enemyHandle, EnemyAI& ai, float dt);
    void ChaseBehavior(ecs::EntityHandle enemyHandle, EnemyAI& ai, float dt);
    void AttackBehavior(ecs::EntityHandle enemyHandle, EnemyAI& ai, float dt);

    // Helper methods
    float GetDistanceToPlayer(const ecs::EntityHandle& enemyHandle,
                              const EnemyAI& ai) const;
    bool CanSeePlayer(const ecs::EntityHandle& enemyHandle,
                      const EnemyAI& ai) const;

    NCL::Scene& scene;
    JPH::BodyInterface& bodyInterface;
    JPH::PhysicsSystem& physics;
  };

} // namespace NCL::CSC8503