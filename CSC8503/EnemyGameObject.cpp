#include "EnemyGameObject.h"
#include "PlayerCharacter.h"
#include "State.h"
#include "StateTransition.h"
#include "NavigationMesh.h"
#include "NavigationPath.h"
#include "components/color.hpp"
#include "components/transform.hpp"
#include "Debug.h"
#include "ZetaComponents.h"
#include "ThetaCharacter.h"
#include "ZetaCharacter.h"

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseQuery.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <algorithm>

using namespace NCL;
using namespace CSC8503;
using namespace JPH;

EnemySystem::EnemySystem(NCL::Scene& scene, JPH::BodyInterface& bodyInterface,
                         JPH::PhysicsSystem& inPhysics, NavigationMesh* navMesh)
	: scene(scene), bodyInterface(bodyInterface), physics(inPhysics), navigationMesh(navMesh) {}

EnemySystem::~EnemySystem() {
  // Clean up all state machines
  auto& ecs = scene.getEcs();
  auto view = ecs.view<EnemyAI>();

  for (auto entity : view) {
    auto& ai = view.get<EnemyAI>(entity);

    // Release sounds
    if (ai.attackSound)
      ai.attackSound->release();
    if (ai.alertSound)
      ai.alertSound->release();
    if (ai.deathSound)
      ai.deathSound->release();

    if (ai.stateMachine) {
      delete ai.stateMachine;
      ai.stateMachine = nullptr;
    }
  }
}

// Get type-specific parameters
EnemyTypeParams EnemySystem::GetTypeParams(EnemyType type) const {
    EnemyTypeParams params;

    switch (type) {
    case EnemyType::Rock: {
        // Heavy, slow, high damage rock enemy
        params.patrolSpeed = 4.0f;
        params.chaseSpeed = 8.0f;
        params.chaseRange = 12.0f;
        params.attackRange = 4.0f;
        params.lostSightDelay = 3.0f;
        params.maxHealth = 150.0f;
        params.attackDamage = 25.0f;      // High damage, slow attack
        params.attackCooldown = 2.0f;     // Slower cooldown
        params.color = { 1.0f, 0.0f, 0.0f, 1.0f }; // Red
        params.scale = { 1.0f, 1.8f, 1.0f }; // Taller, bulkier
        break;
    }
    case EnemyType::Water: {
        // Fast, agile, lower damage water enemy
        params.patrolSpeed = 7.0f;
        params.chaseSpeed = 14.0f;
        params.chaseRange = 18.0f;
        params.attackRange = 2.5f;
        params.lostSightDelay = 1.0f;
        params.maxHealth = 80.0f;
        params.attackDamage = 15.0f;      // Lower damage, fast attack
        params.attackCooldown = 0.8f;     // Faster cooldown
        params.color = { 0.2f, 0.5f, 1.0f, 1.0f }; // Blue
        params.scale = { 0.6f, 1.3f, 0.6f }; // Smaller, sleeker
        break;
    }
    default:
        break;
    }

    return params;
}

ecs::Entity EnemySystem::SpawnEnemy(const Vector3& position,
                                    const Vector3& patrolA,
                                    const Vector3& patrolB,
                                    const std::vector<ecs::EntityHandle>& playerHandles) {

    // return default type (Metal) for now
    return SpawnEnemyOfType(EnemyType::Rock, position, patrolA, patrolB, playerHandles);
}

ecs::Entity EnemySystem::SpawnEnemyOfType(EnemyType type,
                                          const Vector3& position,
                                          const Vector3& patrolA,
                                          const Vector3& patrolB,
                                          const std::vector<ecs::EntityHandle>& playerHandles) {

  auto& ecs = scene.getEcs();

  // Get type-specific parameters
  EnemyTypeParams typeParams = GetTypeParams(type);

  // Create enemy entity
  std::string enemyName = (type == EnemyType::Rock) ? "RockEnemy_" : "WaterEnemy_";
  auto enemyEntity = scene.createEntity(enemyName + std::to_string(enemySerial++));

  // Add transform component
  auto& transform = enemyEntity.addComponent<components::Transform>();
  transform.getLocalMut().SetPosition(position).SetScale({0.8f, 1.5f, 0.8f});

  // Add visual components
  enemyEntity.addComponent<components::Color>(typeParams.color);


  // Create and initialize AI component
  EnemyAI ai;
  ai.type = type;
  ai.typeParams = typeParams;
  ai.playerHandles = playerHandles;
  ai.patrolPointA = patrolA;
  ai.patrolPointB = patrolB;
  ai.currentTarget = patrolA;
  ai.stateMachine = new StateMachine();

  // Set AI parameters from type params
  ai.patrolSpeed = typeParams.patrolSpeed;
  ai.chaseSpeed = typeParams.chaseSpeed;
  ai.chaseRange = typeParams.chaseRange;
  ai.attackRange = typeParams.attackRange;
  ai.lostSightDelay = typeParams.lostSightDelay;

  // Initialize audio system
  ai.audioSystem = AudioManager::Instance().GetAudioSystem();

  if (ai.audioSystem) {
    if (type == EnemyType::Rock) {
      // Rock enemy sounds
      ai.audioSystem->createSound("Assets/Audio/RockAttack.wav", FMOD_DEFAULT,
                                  nullptr, &ai.attackSound);
      ai.audioSystem->createSound("Assets/Audio/EnemyAlert.wav", FMOD_DEFAULT,
                                  nullptr, &ai.alertSound);
      ai.audioSystem->createSound("Assets/Audio/RockDeath.wav", FMOD_DEFAULT,
                                  nullptr, &ai.deathSound);
    } else if (type == EnemyType::Water) {
      // Water enemy sounds
      ai.audioSystem->createSound("Assets/Audio/WaterAttack.wav", FMOD_DEFAULT,
                                  nullptr, &ai.attackSound);
      ai.audioSystem->createSound("Assets/Audio/EnemyAlert.wav", FMOD_DEFAULT,
                                  nullptr, &ai.alertSound);
      ai.audioSystem->createSound("Assets/Audio/WaterDeath.wav", FMOD_DEFAULT,
                                  nullptr, &ai.deathSound);
    }
  }

  // Get enemy handle before adding component
  ecs::EntityHandle enemyHandle = enemyEntity.getHandle();

  // Initialize state machine
  InitializeStateMachine(ai, enemyHandle);

  // Add AI component
  enemyEntity.addComponent<EnemyAI>(std::move(ai));

  // Add health component with type-specific max health
  EnemyHealth health;
  health.maxHealth = typeParams.maxHealth;
  health.currentHealth = typeParams.maxHealth;
  health.isAlive = true;
  enemyEntity.addComponent<EnemyHealth>(health);

  // Add attack component with type-specific stats
  EnemyAttack attack;
  attack.attackDamage = typeParams.attackDamage;
  attack.attackCooldown = typeParams.attackCooldown;
  attack.attackTimer = 0.0f;
  attack.canAttack = true;
  enemyEntity.addComponent<EnemyAttack>(attack);

  return enemyEntity;
}

void EnemySystem::InitializeStateMachine(EnemyAI& ai,
                                         ecs::EntityHandle enemyHandle) {
  // Create states with lambdas that capture the enemy handle and AI reference
  State* patrolState = new State([this, enemyHandle](float dt) {
    auto& ecs = scene.getEcs();
    if (!ecs.valid(enemyHandle))
      return;
    if (!ecs.all_of<EnemyAI>(enemyHandle))
      return;

    auto& ai = ecs.get<EnemyAI>(enemyHandle);
    ai.currentStateName = "PATROL";
    PatrolBehavior(enemyHandle, ai, dt);
  });

  State* chaseState = new State([this, enemyHandle](float dt) {
    auto& ecs = scene.getEcs();
    if (!ecs.valid(enemyHandle))
      return;
    if (!ecs.all_of<EnemyAI>(enemyHandle))
      return;

    auto& ai = ecs.get<EnemyAI>(enemyHandle);
    ai.currentStateName = "CHASE";
    ChaseBehavior(enemyHandle, ai, dt);
  });

  State* attackState = new State([this, enemyHandle](float dt) {
    auto& ecs = scene.getEcs();
    if (!ecs.valid(enemyHandle))
      return;
    if (!ecs.all_of<EnemyAI>(enemyHandle))
      return;

    auto& ai = ecs.get<EnemyAI>(enemyHandle);
    ai.currentStateName = "ATTACK";
    AttackBehavior(enemyHandle, ai, dt);
  });

  // Add states to state machine
  ai.stateMachine->AddState(patrolState);
  ai.stateMachine->AddState(chaseState);
  ai.stateMachine->AddState(attackState);

  // Create transitions
  // Patrol -> Chase: Player enters chase range
  ai.stateMachine->AddTransition(
      new StateTransition(patrolState, chaseState, [this, enemyHandle]() {
        auto& ecs = scene.getEcs();
        if (!ecs.valid(enemyHandle) || !ecs.all_of<EnemyAI>(enemyHandle))
          return false;

        auto& ai = ecs.get<EnemyAI>(enemyHandle);

        // Find closest visible player first
        ai.currentTargetPlayer = FindClosestVisiblePlayer(enemyHandle, ai);

        if (!ecs.valid(ai.currentTargetPlayer))
            return false;

		// Then check distance and line of sight
        float dist = GetDistanceToPlayer(enemyHandle, ai);
        bool canSee = CanSeePlayer(enemyHandle, ai);
        
        if (canSee) {
          ai.hasLineOfSight = true;
          ai.lostSightTimer = 0.0f;
        }
        
        return dist < ai.chaseRange && canSee;
      }));

  // Chase -> Patrol: Player leaves chase range OR lost sight for too long
  ai.stateMachine->AddTransition(
      new StateTransition(chaseState, patrolState, [this, enemyHandle]() {
        auto& ecs = scene.getEcs();
        if (!ecs.valid(enemyHandle) || !ecs.all_of<EnemyAI>(enemyHandle))
          return false;

        auto& ai = ecs.get<EnemyAI>(enemyHandle);

        // Make sure we still have a valid target
        if (!ecs.valid(ai.currentTargetPlayer)) {
            ai.currentTargetPlayer = FindClosestVisiblePlayer(enemyHandle, ai);
        }

        if (!ecs.valid(ai.currentTargetPlayer))
            return true; // No more targets, go back to patrol

        float dist = GetDistanceToPlayer(enemyHandle, ai);
        
        // Player escaped too far
        if (dist > ai.chaseRange * 1.5f) {
          ai.lostSightTimer = 0.0f;
          ai.hasLineOfSight = false;
          ai.hasPlayedAlertSound = false;
          ai.currentPath.clear();
          return true;
        }
        
        // Lost sight for too long
        if (!ai.hasLineOfSight && ai.lostSightTimer >= ai.lostSightDelay) {
          ai.lostSightTimer = 0.0f;
          ai.currentPath.clear();
          return true;
        }
        
        return false;
      }));

  // Chase -> Attack: Player enters attack range
  ai.stateMachine->AddTransition(
      new StateTransition(chaseState, attackState, [this, enemyHandle]() {
        auto& ecs = scene.getEcs();
        if (!ecs.valid(enemyHandle) || !ecs.all_of<EnemyAI>(enemyHandle))
          return false;

        const auto& ai = ecs.get<EnemyAI>(enemyHandle);

        if (!ecs.valid(ai.currentTargetPlayer))
            return false;

        float dist = GetDistanceToPlayer(enemyHandle, ai);
        return dist < ai.attackRange;
      }));

  // Attack -> Chase: Player moves out of attack range
  ai.stateMachine->AddTransition(
      new StateTransition(attackState, chaseState, [this, enemyHandle]() {
        auto& ecs = scene.getEcs();
        if (!ecs.valid(enemyHandle) || !ecs.all_of<EnemyAI>(enemyHandle))
          return false;

        const auto& ai = ecs.get<EnemyAI>(enemyHandle);

        if (!ecs.valid(ai.currentTargetPlayer))
            return false;

        float dist = GetDistanceToPlayer(enemyHandle, ai);
        return dist > ai.attackRange * 1.2f && dist < ai.chaseRange;
      }));

  // Attack -> Patrol: Player escapes far away
  ai.stateMachine->AddTransition(
      new StateTransition(attackState, patrolState, [this, enemyHandle]() {
        auto& ecs = scene.getEcs();
        if (!ecs.valid(enemyHandle) || !ecs.all_of<EnemyAI>(enemyHandle))
          return false;

        auto& ai = ecs.get<EnemyAI>(enemyHandle);

        if (!ecs.valid(ai.currentTargetPlayer)) {
            ai.currentTargetPlayer = FindClosestVisiblePlayer(enemyHandle, ai);
            if (!ecs.valid(ai.currentTargetPlayer))
                return true;
        }

        float dist = GetDistanceToPlayer(enemyHandle, ai);
        
        if (dist > ai.chaseRange * 1.5f) {
          ai.lostSightTimer = 0.0f;
          ai.hasLineOfSight = false;
          ai.hasPlayedAlertSound = false;
          ai.currentPath.clear();
          return true;
        }
        
        return false;
      }));
}

void EnemySystem::UpdateEnemies(float dt) {
    auto& ecs = scene.getEcs();
    auto view = ecs.view<EnemyAI>();

    std::vector<ecs::EntityHandle> enemiesToDestroy;

    for (auto entity : view) {
        auto& ai = view.get<EnemyAI>(entity);

        // Check if entity has health component
        if (!ecs.all_of<EnemyHealth>(entity)) {
            continue;
        }

        auto& health = ecs.get<EnemyHealth>(entity);

        // Check if enemy died
        if (!health.isAlive) {
            enemiesToDestroy.push_back(ecs::EntityHandle(entity));
            continue;
        }

        if (ai.stateMachine) {
            ai.stateMachine->Update(dt);
        }
        // Draw debug info for this enemy
        DrawDebugInfo(ecs::EntityHandle(entity), ai);
    }

    // Destroy all dead enemies
    for (const auto& enemyHandle : enemiesToDestroy) {
        if (ecs.valid(enemyHandle)) {
            // Clean up the state machine
            if (ecs.all_of<EnemyAI>(enemyHandle)) {
                auto& ai = ecs.get<EnemyAI>(enemyHandle);
                if (ai.stateMachine) {
                    delete ai.stateMachine;
                    ai.stateMachine = nullptr;
                }
                if (ai.audioSystem && ai.deathSound) {
                  ai.audioSystem->playSound(ai.deathSound, nullptr, false,
                                            nullptr);
                }
            }

            // Destroy the entity
            ecs.destroy(enemyHandle);
            ECS_INFO("Enemy entity destroyed");
        }
    }
};


void EnemySystem::DamageEnemy(ecs::EntityHandle enemyHandle, float damageAmount) {
    auto& ecs = scene.getEcs();

    if (!ecs.valid(enemyHandle) || !ecs.all_of<EnemyHealth>(enemyHandle)) {
        return;
    }

    auto& health = ecs.get<EnemyHealth>(enemyHandle);
    float healthBefore = health.currentHealth;
    health.TakeDamage(damageAmount);

    // Debug output
    NCL_DEBUG("Enemy took {} damage! Health: {:.1f} -> {:.1f}",
        damageAmount, healthBefore, health.currentHealth);

    if (!health.isAlive) {
        NCL_DEBUG("Enemy DEFEATED! Final health: {:.1f}/{:.1f}",
            health.currentHealth, health.maxHealth);
    }
}

bool EnemySystem::IsEnemyAlive(ecs::EntityHandle enemyHandle) const {
    auto& ecs = scene.getEcs();

    if (!ecs.valid(enemyHandle) || !ecs.all_of<EnemyHealth>(enemyHandle)) {
        return false;
    }

    return ecs.get<EnemyHealth>(enemyHandle).isAlive;
}

float EnemySystem::GetEnemyHealth(ecs::EntityHandle enemyHandle) const {
    auto& ecs = scene.getEcs();

    if (!ecs.valid(enemyHandle) || !ecs.all_of<EnemyHealth>(enemyHandle)) {
        return 0.0f;
    }
    return ecs.get<EnemyHealth>(enemyHandle).currentHealth;
}

void EnemySystem::CheckProjectileEnemyCollisions(
    const std::vector<ecs::EntityHandle>& projectiles,
    float projectileDamage) {
    auto& ecs = scene.getEcs();
    const JPH::NarrowPhaseQuery& narrowPhase = physics.GetNarrowPhaseQuery();

    // For each projectile, check collision with all enemies
    for (const auto& projectileHandle : projectiles) {
        if (!ecs.valid(projectileHandle) || !ecs.all_of<JPH::BodyID>(projectileHandle)) {
            continue;
        }

        // Check if projectile has Projectile component
        if (!ecs.all_of<Projectile>(projectileHandle)) {
            continue;
        }

        JPH::BodyID projectileBodyID = ecs.get<JPH::BodyID>(projectileHandle);
        JPH::RVec3 projPos = bodyInterface.GetCenterOfMassPosition(projectileBodyID);

        // Use a small sphere around the projectile for collision detection
        JPH::Ref<JPH::Shape> sphereShape = new JPH::SphereShape(1.5f);

        JPH::AllHitCollisionCollector<JPH::CollideShapeCollector> collector;
        narrowPhase.CollideShape(
            sphereShape,
            JPH::Vec3::sReplicate(1.0f),
            JPH::RMat44::sTranslation(projPos),
            JPH::CollideShapeSettings{},
            JPH::RVec3::sZero(),
            collector
        );

        // Check each collision hit
        if (!collector.mHits.empty()) {
            for (const JPH::CollideShapeResult& hit : collector.mHits) {
                JPH::BodyID hitBodyID = hit.mBodyID2;

                // Find the entity with this BodyID
                auto bodyView = ecs.view<JPH::BodyID>();
                for (auto [e, bodyId] : bodyView.each()) {
                    if (bodyId != hitBodyID)
                        continue;

                    // Check if this is an enemy AI entity
                    if (ecs.all_of<EnemyAI, EnemyHealth>(e)) {
                        auto& health = ecs.get<EnemyHealth>(e);

                        // Only damage if alive
                        if (health.isAlive) {
                            DamageEnemy(ecs::EntityHandle(e), projectileDamage);
                        }
                    }
                    break;
                }
            }
        }
    }
}

void EnemySystem::DrawDebugInfo(ecs::EntityHandle enemyHandle, const EnemyAI& ai) {
    auto& ecs = scene.getEcs();

    if (!ecs.valid(enemyHandle) || !ecs.all_of<components::Transform>(enemyHandle))
        return;

    auto& transform = ecs.get<components::Transform>(enemyHandle);
    Vector3 enemyPos = transform.getLocal().GetPosition();

    // Draw current path
    if (!ai.currentPath.empty()) {
        // Draw line from enemy to first waypoint
        Debug::DrawLine(enemyPos, ai.currentPath[0], Debug::MAGENTA);

        // Draw lines between waypoints
        for (size_t i = 0; i < ai.currentPath.size() - 1; ++i) {
            Debug::DrawLine(ai.currentPath[i], ai.currentPath[i + 1], Debug::MAGENTA);
        }

        // Draw spheres at waypoints
        for (size_t i = 0; i < ai.currentPath.size(); ++i) {
            Vector4 waypointColor = (i == ai.currentPathIndex) ? Debug::YELLOW : Debug::CYAN;

            // Draw a small cross at each waypoint
            Vector3 wp = ai.currentPath[i];
            float size = 0.3f;
            Debug::DrawLine(wp + Vector3(-size, 0, 0), wp + Vector3(size, 0, 0), waypointColor);
            Debug::DrawLine(wp + Vector3(0, -size, 0), wp + Vector3(0, size, 0), waypointColor);
            Debug::DrawLine(wp + Vector3(0, 0, -size), wp + Vector3(0, 0, size), waypointColor);
        }
    }

    // Draw patrol points
    Debug::DrawLine(ai.patrolPointA, ai.patrolPointA + Vector3(0, 2, 0), Debug::GREEN);
    Debug::DrawLine(ai.patrolPointB, ai.patrolPointB + Vector3(0, 2, 0), Debug::GREEN);

    // Draw line to current target
    Debug::DrawLine(enemyPos, ai.currentTarget, Debug::BLUE);

    // Draw chase range
    // (simplified as forward/back/left/right lines)
    float range = ai.chaseRange;
    Debug::DrawLine(enemyPos, enemyPos + Vector3(range, 0, 0), Debug::YELLOW);
    Debug::DrawLine(enemyPos, enemyPos + Vector3(-range, 0, 0), Debug::YELLOW);
    Debug::DrawLine(enemyPos, enemyPos + Vector3(0, 0, range), Debug::YELLOW);
    Debug::DrawLine(enemyPos, enemyPos + Vector3(0, 0, -range), Debug::YELLOW);

    // Draw line to player if we have line of sight
    if (ecs.valid(ai.currentTargetPlayer) && ecs.all_of<components::Transform>(ai.currentTargetPlayer)) {
        auto& playerTransform = ecs.get<components::Transform>(ai.currentTargetPlayer);
        Vector3 playerPos = playerTransform.getLocal().GetPosition();

        Vector4 sightColor = ai.hasLineOfSight ? Debug::RED : Debug::WHITE;
        Debug::DrawLine(enemyPos, playerPos, sightColor);
    }

    // Draw state name above enemy
    Debug::Print(ai.currentStateName +
        (navigationMesh ? " [NAV]" : " [DIRECT]"),
        Vector2(enemyPos.x, enemyPos.y + 3.0f), Debug::WHITE);

    // Draw path info
    if (!ai.currentPath.empty()) {
        std::string pathInfo = "Path: " + std::to_string(ai.currentPathIndex) +
            "/" + std::to_string(ai.currentPath.size());
        Debug::Print(pathInfo, Vector2(enemyPos.x, enemyPos.y + 2.5f), Debug::CYAN);
    }
}

void EnemySystem::PatrolBehavior(ecs::EntityHandle enemyHandle, EnemyAI& ai,
    float dt) {
    auto& ecs = scene.getEcs();

    if (!ecs.valid(enemyHandle))
        return;
    if (!ecs.all_of<components::Transform, JPH::BodyID>(enemyHandle))
        return;

    auto& transform = ecs.get<components::Transform>(enemyHandle);
    Vector3 currentPos = transform.getLocal().GetPosition();

    // Check if new path is needed
    if (ai.currentPath.empty() ||
        NCL::Maths::Vector::LengthSquared(ai.currentTarget - currentPos) < 1.0f) {

        // Reached patrol point or no path, switch target
        ai.movingToA = !ai.movingToA;
        ai.currentTarget = ai.movingToA ? ai.patrolPointA : ai.patrolPointB;

        // Calculate path to new target if using navigation mesh
        if (navigationMesh) {
            bool pathFound = FindPath(currentPos, ai.currentTarget, ai.currentPath);
            ai.currentPathIndex = 0;

            // Debug output
            if (pathFound) {
                NCL_DEBUG("Enemy Patrol: Found path with {} waypoints", ai.currentPath.size());
            }
            else {
                NCL_DEBUG("Enemy Patrol: Failed to find path!");
            }
        }
    }

    // ONLY use navmesh - no fallback
    if (navigationMesh && !ai.currentPath.empty()) {
        FollowPath(enemyHandle, ai, ai.patrolSpeed, dt);
    }
    else {
        // DISABLED FALLBACK - Stop moving if no path
        auto& bodyID = ecs.get<JPH::BodyID>(enemyHandle);
        JPH::Vec3 currentVel = bodyInterface.GetLinearVelocity(bodyID);
        JPH::Vec3 newVel = JPH::Vec3(0, currentVel.GetY(), 0);
        bodyInterface.SetLinearVelocity(bodyID, newVel);

        NCL_DEBUG("Enemy STOPPED - No navmesh path available!");
    }
}

void EnemySystem::ChaseBehavior(ecs::EntityHandle enemyHandle, EnemyAI& ai,
    float dt) {
    auto& ecs = scene.getEcs();

    if (!ecs.valid(enemyHandle) || !ecs.valid(ai.currentTargetPlayer))
        return;
    if (!ecs.all_of<components::Transform, JPH::BodyID>(enemyHandle))
        return;
    if (!ecs.all_of<components::Transform>(ai.currentTargetPlayer))
        return;

    auto& enemyTransform = ecs.get<components::Transform>(enemyHandle);
    auto& playerTransform = ecs.get<components::Transform>(ai.currentTargetPlayer);

    Vector3 enemyPos = enemyTransform.getLocal().GetPosition();
    Vector3 playerPos = playerTransform.getLocal().GetPosition();

    // Check line of sight
    bool canSeeNow = CanSeePlayer(enemyHandle, ai);

    if (canSeeNow) {
        // Can see player, reset timer and update last known position
        ai.hasLineOfSight = true;
        ai.lostSightTimer = 0.0f;
        ai.lastKnownPlayerPosition = playerPos;
        if (!ai.hasPlayedAlertSound) {
          if (ai.audioSystem && ai.alertSound) {
            ai.audioSystem->playSound(ai.alertSound, nullptr, false, nullptr);
          }
          ai.hasPlayedAlertSound = true;
        }
    }
    else {
        // Lost sight, start/increment timer
        ai.hasLineOfSight = false;
        ai.lostSightTimer += dt;
    }

    // Pathfinding - recalculate path periodically
    ai.pathRecalculateTimer += dt;

    Vector3 targetPos = ai.hasLineOfSight ? playerPos : ai.lastKnownPlayerPosition;

    if (navigationMesh &&
        (ai.currentPath.empty() ||
            ai.pathRecalculateTimer >= ai.pathRecalculateInterval)) {

        bool pathFound = FindPath(enemyPos, targetPos, ai.currentPath);
        ai.currentPathIndex = 0;
        ai.pathRecalculateTimer = 0.0f;

        // Debug output
        if (pathFound) {
            NCL_DEBUG("Enemy Chase: Recalculated path with {} waypoints", ai.currentPath.size());
        }
        else {
            NCL_DEBUG("Enemy Chase: Failed to find path to player!");
        }
    }

    // ONLY use navmesh - no fallback
    if (navigationMesh && !ai.currentPath.empty()) {
        FollowPath(enemyHandle, ai, ai.chaseSpeed, dt);
    }
    else {
        // DISABLED FALLBACK - Stop moving if no path
        auto& bodyID = ecs.get<JPH::BodyID>(enemyHandle);
        JPH::Vec3 currentVel = bodyInterface.GetLinearVelocity(bodyID);
        JPH::Vec3 newVel = JPH::Vec3(0, currentVel.GetY(), 0);
        bodyInterface.SetLinearVelocity(bodyID, newVel);

        NCL_DEBUG("Enemy STOPPED - No navmesh path to player!");
    }
}

void EnemySystem::AttackBehavior(ecs::EntityHandle enemyHandle, EnemyAI& ai,
                                 float dt) {
  auto& ecs = scene.getEcs();

  if (!ecs.valid(enemyHandle))
    return;
  if (!ecs.all_of<JPH::BodyID>(enemyHandle))
    return;


  // Clear path when attacking
  ai.currentPath.clear();

  // Get attack component and update cooldown
  auto& attack = ecs.get<EnemyAttack>(enemyHandle);
  attack.UpdateCooldown(dt);

  // Call type-specific attack behavior
  if (ai.type == EnemyType::Rock) {
      RockEnemyAttack(enemyHandle, ai, attack, dt);
  }
  else if (ai.type == EnemyType::Water) {
      WaterEnemyAttack(enemyHandle, ai, attack, dt);
  }
}

bool EnemySystem::FindPath(const Vector3& start, const Vector3& end,
    std::vector<Vector3>& outPath) {
    if (!navigationMesh) {
        return false;
    }

    NavigationPath navPath;
    bool foundPath = navigationMesh->FindPath(start, end, navPath);


    if (foundPath) {
        // Convert NavigationPath to vector of Vector3
        outPath.clear();
        Vector3 waypoint;
        while (navPath.PopWaypoint(waypoint)) {
            outPath.push_back(waypoint);
        }

        std::reverse(outPath.begin(), outPath.end());

        return !outPath.empty();
    }

    return false;
}

void EnemySystem::FollowPath(ecs::EntityHandle enemyHandle, EnemyAI& ai,
    float speed, float dt) {
    auto& ecs = scene.getEcs();

    if (!ecs.valid(enemyHandle))
        return;
    if (!ecs.all_of<components::Transform, JPH::BodyID>(enemyHandle))
        return;
    if (ai.currentPath.empty())
        return;

    auto& transform = ecs.get<components::Transform>(enemyHandle);
    Vector3 currentPos = transform.getLocal().GetPosition();

    // Get current waypoint
    if (ai.currentPathIndex >= static_cast<int>(ai.currentPath.size())) {
        // Reached end of path
        ai.currentPath.clear();
        ai.currentPathIndex = 0;
        return;
    }

    Vector3 targetWaypoint = ai.currentPath[ai.currentPathIndex];
    Vector3 direction = targetWaypoint - currentPos;
    float distanceToWaypoint = NCL::Maths::Vector::Length(direction);

    // Check if we've reached this waypoint
    if (distanceToWaypoint < 1.0f) {
        ai.currentPathIndex++;
         return; // Wait for next frame to start moving to next waypoint
    }

    // Move towards waypoint
    direction = NCL::Maths::Vector::Normalise(direction);

    auto& bodyID = ecs.get<JPH::BodyID>(enemyHandle);
    JPH::Vec3 currentVel = bodyInterface.GetLinearVelocity(bodyID);
    JPH::Vec3 newVel =
        JPH::Vec3(direction.x * speed, currentVel.GetY(), direction.z * speed);
    bodyInterface.SetLinearVelocity(bodyID, newVel);
}

float EnemySystem::GetDistanceToPlayer(const ecs::EntityHandle& enemyHandle,
                                       const EnemyAI& ai) const {
  auto& ecs = scene.getEcs();

  if (!ecs.valid(enemyHandle) || !ecs.valid(ai.currentTargetPlayer))
    return 99999.0f;
  if (!ecs.all_of<components::Transform>(enemyHandle))
    return 99999.0f;
  if (!ecs.all_of<components::Transform>(ai.currentTargetPlayer))
    return 99999.0f;

  auto& enemyTransform = ecs.get<components::Transform>(enemyHandle);
  auto& playerTransform = ecs.get<components::Transform>(ai.currentTargetPlayer);

  Vector3 enemyPos = enemyTransform.getLocal().GetPosition();
  Vector3 playerPos = playerTransform.getLocal().GetPosition();

  return NCL::Maths::Vector::Length(playerPos - enemyPos);
}

bool EnemySystem::CanSeePlayer(const ecs::EntityHandle& enemyHandle,
                               const EnemyAI& ai) const {
  auto& ecs = scene.getEcs();

  // Validate entities and components
  if (!ecs.valid(enemyHandle) || !ecs.valid(ai.currentTargetPlayer))
    return false;
  if (!ecs.all_of<components::Transform>(enemyHandle))
    return false;
  if (!ecs.all_of<components::Transform>(ai.currentTargetPlayer))
    return false;

  // Get positions
  auto& enemyTransform = ecs.get<components::Transform>(enemyHandle);
  auto& playerTransform = ecs.get<components::Transform>(ai.currentTargetPlayer);

  Vector3 enemyPos = enemyTransform.getLocal().GetPosition();
  Vector3 playerPos = playerTransform.getLocal().GetPosition();

  // Calculate direction and distance
  Vector3 directionToPlayer = playerPos - enemyPos;
  float distanceToPlayer = NCL::Maths::Vector::Length(directionToPlayer);

  if (distanceToPlayer < 0.1f) {
    return true; // Player is practically at the same position
  }

  // Normalize direction
  Vector3 rayDirection = NCL::Maths::Vector::Normalise(directionToPlayer);

  // Perform raycast (ignore the enemy's own collider)
  JPH::Vec3 rayOrigin(enemyPos.x, enemyPos.y, enemyPos.z);
  ecs::Entity hitEntity = const_cast<EnemySystem*>(this)->RaycastFind(
      rayOrigin, rayDirection, distanceToPlayer, enemyHandle);

  // If no hit, line of sight is clear
  if (!hitEntity.isValid()) {
    return true;
  }

  // If we hit something, check if it's the target player
  return hitEntity.getHandle() == ai.currentTargetPlayer;
}

ecs::EntityHandle EnemySystem::FindClosestVisiblePlayer(
    const ecs::EntityHandle& enemyHandle, const EnemyAI& ai) const {
    auto& ecs = scene.getEcs();

    if (!ecs.valid(enemyHandle) || !ecs.all_of<components::Transform>(enemyHandle))
        return ecs::EntityHandle();

    auto& enemyTransform = ecs.get<components::Transform>(enemyHandle);
    Vector3 enemyPos = enemyTransform.getLocal().GetPosition();

    ecs::EntityHandle closestPlayer = ecs::EntityHandle();
    float closestDistance = ai.chaseRange;

    // Check all players
    for (const auto& playerHandle : ai.playerHandles) {
        if (!ecs.valid(playerHandle) || !ecs.all_of<components::Transform>(playerHandle))
            continue;

        auto& playerTransform = ecs.get<components::Transform>(playerHandle);
        Vector3 playerPos = playerTransform.getLocal().GetPosition();

        // Calculate direction and distance
        Vector3 directionToPlayer = playerPos - enemyPos;
        float distanceToPlayer = NCL::Maths::Vector::Length(directionToPlayer);

        // Only consider players within chase range
        if (distanceToPlayer >= closestDistance)
            continue;

        if (distanceToPlayer < 0.1f) {
            // Player is practically at the same position
            closestPlayer = playerHandle;
            closestDistance = distanceToPlayer;
            continue;
        }

        // Normalize direction and perform raycast
        Vector3 rayDirection = NCL::Maths::Vector::Normalise(directionToPlayer);
        JPH::Vec3 rayOrigin(enemyPos.x, enemyPos.y, enemyPos.z);
        ecs::Entity hitEntity = const_cast<EnemySystem*>(this)->RaycastFind(
            rayOrigin, rayDirection, distanceToPlayer, enemyHandle);

        // Check if we can see this player
        if (!hitEntity.isValid() || hitEntity.getHandle() == playerHandle) {
            closestPlayer = playerHandle;
            closestDistance = distanceToPlayer;
        }
    }

    return closestPlayer;
}

ecs::Entity
NCL::CSC8503::EnemySystem::RaycastFind(
    const Vec3& rayOrigin, const NCL::Maths::Vector3& dir,
    const float rayLength, const ecs::EntityHandle& ignoreEntity) {

  RayCast ray{rayOrigin, JPH::Vec3(dir.x * rayLength, dir.y * rayLength,
                                   dir.z * rayLength)};
  AllHitCollisionCollector<RayCastBodyCollector> collector;
  physics.GetBroadPhaseQuery().CastRay(ray, collector);

  int numHits = static_cast<int>(collector.mHits.size());
  BroadPhaseCastResult* results = collector.mHits.data();

  if (numHits == 0) {
    return ecs::Entity::null();
  }

  ecs::Ecs& registry = scene.getEcs();

  // Get the BodyID to ignore if valid
  JPH::BodyID ignoreBodyID;
  bool hasIgnoreBody = false;
  if (registry.valid(ignoreEntity) &&
      registry.all_of<JPH::BodyID>(ignoreEntity)) {
    ignoreBodyID = registry.get<JPH::BodyID>(ignoreEntity);
    hasIgnoreBody = true;
  }

  // Find the closest hit that isn't the ignored entity
  const BroadPhaseCastResult* closestHit = nullptr;

  for (int i = 0; i < numHits; ++i) {
    // Skip if this is the entity we want to ignore
    if (hasIgnoreBody && results[i].mBodyID == ignoreBodyID) {
      continue;
    }

    // Update closest hit
    if (closestHit == nullptr || results[i].mFraction < closestHit->mFraction) {
      closestHit = &results[i];
    }
  }

  // If no valid hit found (all hits were ignored entity)
  if (closestHit == nullptr) {
    return ecs::Entity::null();
  }

  JPH::BodyID hitBodyId = closestHit->mBodyID;

  ecs::Entity hitEntity;
  bool found = false;

  auto view = registry.view<JPH::BodyID>();
  for (auto entity : view) {
    if (view.get<JPH::BodyID>(entity) == hitBodyId) {
      hitEntity = ecs::Entity(entity, registry);
      found = true;
      break;
    }
  }

  if (found) {
    return hitEntity;
  }

  return ecs::Entity::null();
}

void EnemySystem::RockEnemyAttack(ecs::EntityHandle enemyHandle, EnemyAI& ai,
                                  EnemyAttack& attack, float dt) {
  auto& ecs = scene.getEcs();

  if (!ecs.valid(enemyHandle) || !ecs.valid(ai.currentTargetPlayer)) {
    return;
  }

  if (!ecs.all_of<JPH::BodyID, components::Transform>(enemyHandle)) {
    return;
  }

  // Update dash duration
  attack.UpdateDash(dt);

  // If already dashing, apply dash velocity
  if (attack.isDashing) {
    auto& bodyID = ecs.get<JPH::BodyID>(enemyHandle);
    JPH::Vec3 currentVel = bodyInterface.GetLinearVelocity(bodyID);
    JPH::Vec3 dashVel =
        JPH::Vec3(attack.dashDirection.x * attack.dashSpeed, currentVel.GetY(),
                  attack.dashDirection.z * attack.dashSpeed);
    bodyInterface.SetLinearVelocity(bodyID, dashVel);

    // Check for collision with player during dash
    auto& enemyTransform = ecs.get<components::Transform>(enemyHandle);
    auto& playerTransform =
        ecs.get<components::Transform>(ai.currentTargetPlayer);

    Vector3 enemyPos = enemyTransform.getLocal().GetPosition();
    Vector3 playerPos = playerTransform.getLocal().GetPosition();
    float distToPlayer = NCL::Maths::Vector::Length(playerPos - enemyPos);

    // If dash hits player, damage them
    if (distToPlayer < 2.0f) { // Hit radius during dash
        ECS_INFO("Rock Enemy DASHES into player! Dealing {} damage",
                 attack.attackDamage);

         // Check if hit Theta, only dies if theta has lockdown mode on
        bool shouldDie = false;
        if (ai.currentTargetPlayer == thetaCharacter->GetEntity().getHandle()) {
            if (thetaCharacter) {
                thetaCharacter->TakeDamage(attack.attackDamage, ElementType::Rock);

                // Check if Theta is locked down
                ThetaCharacter* theta = dynamic_cast<ThetaCharacter*>(thetaCharacter);
                if (theta && theta->IsLockedDown()) {
                  shouldDie = true;
                  ECS_INFO("Rock Enemy hit LOCKED DOWN THETA! Enemy dies!");
                } else {
                  ECS_INFO("Rock Enemy hit THETA! Theta is not locked down, "
                           "enemy survives!");
                }
            }
        } else if (ai.currentTargetPlayer ==
                   zetaCharacter->GetEntity().getHandle()) {
            // Hit Zeta, enemy survives 
            if (zetaCharacter) {
                zetaCharacter->TakeDamage(attack.attackDamage, ElementType::Rock);
            }
            ECS_INFO("Rock Enemy hit ZETA! Enemy survives the dash!");
        }

        // End dash after hitting
        attack.isDashing = false;

        // If hit Theta, kill the enemy
        if (shouldDie) {
            // Mark enemy as dead
            if (ecs.all_of<EnemyHealth>(enemyHandle)) {
                auto& health = ecs.get<EnemyHealth>(enemyHandle);
                health.isAlive = false;
                health.currentHealth = 0.0f;
                ECS_INFO("Rock Enemy defeated by collision with locked down THETA!");
             }
         } else {
              // If hit Zeta or unlocked theta, just reset attack cooldown
              attack.ResetAttack();
         }
      }
      return;
    }

  // Start dash attack if ready
  if (attack.canAttack) {
    float distToPlayer = GetDistanceToPlayer(enemyHandle, ai);
    if (distToPlayer <
        ai.attackRange * 1.5f) { // Trigger dash within attack range
      auto& enemyTransform = ecs.get<components::Transform>(enemyHandle);
      auto& playerTransform =
          ecs.get<components::Transform>(ai.currentTargetPlayer);

      Vector3 enemyPos = enemyTransform.getLocal().GetPosition();
      Vector3 playerPos = playerTransform.getLocal().GetPosition();
      Vector3 dirToPlayer = playerPos - enemyPos;

      // Normalize direction
      float distLen = NCL::Maths::Vector::Length(dirToPlayer);
      if (distLen > 0.1f) {
        dirToPlayer = NCL::Maths::Vector::Normalise(dirToPlayer);
      }

      if (ai.audioSystem && ai.attackSound) {
        ai.audioSystem->playSound(ai.attackSound, nullptr, false, nullptr);
      }

      ECS_INFO("Rock Enemy initiates DASH attack towards player");
      attack.StartDash(dirToPlayer);
    }
  }
}

void EnemySystem::WaterEnemyAttack(ecs::EntityHandle enemyHandle, EnemyAI& ai,
    EnemyAttack& attack, float dt) {
    auto& ecs = scene.getEcs();

    // Water enemy does fast attacks
    if (attack.canAttack && ecs.valid(ai.currentTargetPlayer)) {
        float distToPlayer = GetDistanceToPlayer(enemyHandle, ai);
        if (distToPlayer < ai.attackRange * 1.2f) {
          if (ai.audioSystem && ai.attackSound) {
            ai.audioSystem->playSound(ai.attackSound, nullptr, false, nullptr);
          }
            // Water enemy deals lower damage but more frequently with Water element
            ECS_INFO("Water Enemy ATTACKS! Dealing {} damage", attack.attackDamage);

            // Damage the target player
            if (ai.currentTargetPlayer == zetaCharacter->GetEntity().getHandle()) {
                if (zetaCharacter) {
                    zetaCharacter->TakeDamage(attack.attackDamage, ElementType::Water);
                }
            }
            else if (ai.currentTargetPlayer == thetaCharacter->GetEntity().getHandle()) {
                if (thetaCharacter) {
                    thetaCharacter->TakeDamage(attack.attackDamage, ElementType::Water);
                }
            }

            attack.ResetAttack();
        }
    }
}