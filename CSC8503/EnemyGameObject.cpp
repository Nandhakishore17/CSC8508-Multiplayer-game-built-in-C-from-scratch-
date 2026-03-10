#include "EnemyGameObject.h"
#include "State.h"
#include "StateTransition.h"
#include "components/color.hpp"
#include "components/transform.hpp"

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseQuery.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/CastResult.h>

using namespace NCL;
using namespace CSC8503;
using namespace JPH;

EnemySystem::EnemySystem(NCL::Scene& scene, JPH::BodyInterface& bodyInterface,
                         JPH::PhysicsSystem& inPhysics)
    : scene(scene), bodyInterface(bodyInterface), physics(inPhysics) {}

EnemySystem::~EnemySystem() {
  // Clean up all state machines
  auto& ecs = scene.getEcs();
  auto view = ecs.view<EnemyAI>();

  for (auto entity : view) {
    auto& ai = view.get<EnemyAI>(entity);
    if (ai.stateMachine) {
      delete ai.stateMachine;
      ai.stateMachine = nullptr;
    }
  }
}

ecs::Entity EnemySystem::SpawnEnemy(const Vector3& position,
                                    const Vector3& patrolA,
                                    const Vector3& patrolB,
                                    ecs::EntityHandle playerHandle) {
  auto& ecs = scene.getEcs();

  // Create enemy entity
  auto enemyEntity = scene.createEntity("Enemy");

  // Add transform component
  auto& transform = enemyEntity.addComponent<components::Transform>();
  transform.getLocalMut().SetPosition(position).SetScale({0.8f, 1.5f, 0.8f});

  // Add visual components
  enemyEntity.addComponent<components::Color>(
      NCL::Maths::Vector4{1.0f, 0.2f, 0.2f, 1.0f}); // Red color


  // Create and initialize AI component
  EnemyAI ai;
  ai.playerHandle = playerHandle;
  ai.patrolPointA = patrolA;
  ai.patrolPointB = patrolB;
  ai.currentTarget = patrolA;
  ai.stateMachine = new StateMachine();

  // Get enemy handle before adding component
  ecs::EntityHandle enemyHandle = enemyEntity.getHandle();

  // Initialize state machine
  InitializeStateMachine(ai, enemyHandle);

  // Add AI component
  enemyEntity.addComponent<EnemyAI>(std::move(ai));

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
    PatrolBehavior(enemyHandle, ai, dt);
  });

  State* chaseState = new State([this, enemyHandle](float dt) {
    auto& ecs = scene.getEcs();
    if (!ecs.valid(enemyHandle))
      return;
    if (!ecs.all_of<EnemyAI>(enemyHandle))
      return;

    auto& ai = ecs.get<EnemyAI>(enemyHandle);
    ChaseBehavior(enemyHandle, ai, dt);
  });

  State* attackState = new State([this, enemyHandle](float dt) {
    auto& ecs = scene.getEcs();
    if (!ecs.valid(enemyHandle))
      return;
    if (!ecs.all_of<EnemyAI>(enemyHandle))
      return;

    auto& ai = ecs.get<EnemyAI>(enemyHandle);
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
        float dist = GetDistanceToPlayer(enemyHandle, ai);
        
        // Player escaped too far
        if (dist > ai.chaseRange * 1.5f) {
          ai.lostSightTimer = 0.0f;
          ai.hasLineOfSight = false;
          return true;
        }
        
        // Lost sight for too long
        if (!ai.hasLineOfSight && ai.lostSightTimer >= ai.lostSightDelay) {
          ai.lostSightTimer = 0.0f;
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
        float dist = GetDistanceToPlayer(enemyHandle, ai);
        
        if (dist > ai.chaseRange * 1.5f) {
          ai.lostSightTimer = 0.0f;
          ai.hasLineOfSight = false;
          return true;
        }
        
        return false;
      }));
}

void EnemySystem::UpdateEnemies(float dt) {
  auto& ecs = scene.getEcs();
  auto view = ecs.view<EnemyAI>();

  for (auto entity : view) {
    auto& ai = view.get<EnemyAI>(entity);
    if (ai.stateMachine) {
      ai.stateMachine->Update(dt);
    }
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

  Vector3 direction = ai.currentTarget - currentPos;
  float distance = NCL::Maths::Vector::LengthSquared(direction);

  if (distance < 1.0f) {
    // Reached patrol point, switch target
    ai.movingToA = !ai.movingToA;
    ai.currentTarget = ai.movingToA ? ai.patrolPointA : ai.patrolPointB;
  } else {
    // Move towards patrol point
    direction = NCL::Maths::Vector::Normalise(direction);

    auto& bodyID = ecs.get<JPH::BodyID>(enemyHandle);
    JPH::Vec3 currentVel = bodyInterface.GetLinearVelocity(bodyID);
    JPH::Vec3 newVel =
        JPH::Vec3(direction.x * ai.patrolSpeed, currentVel.GetY(),
                  direction.z * ai.patrolSpeed);
    bodyInterface.SetLinearVelocity(bodyID, newVel);
  }
}

void EnemySystem::ChaseBehavior(ecs::EntityHandle enemyHandle, EnemyAI& ai,
                                float dt) {
  auto& ecs = scene.getEcs();

  if (!ecs.valid(enemyHandle) || !ecs.valid(ai.playerHandle))
    return;
  if (!ecs.all_of<components::Transform, JPH::BodyID>(enemyHandle))
    return;
  if (!ecs.all_of<components::Transform>(ai.playerHandle))
    return;

  auto& enemyTransform = ecs.get<components::Transform>(enemyHandle);
  auto& playerTransform = ecs.get<components::Transform>(ai.playerHandle);

  Vector3 enemyPos = enemyTransform.getLocal().GetPosition();
  Vector3 playerPos = playerTransform.getLocal().GetPosition();

  // Check line of sight
  bool canSeeNow = CanSeePlayer(enemyHandle, ai);
  
  if (canSeeNow) {
    // Can see player, reset timer and update last known position
    ai.hasLineOfSight = true;
    ai.lostSightTimer = 0.0f;
    ai.lastKnownPlayerPosition = playerPos;
  } else {
    // Lost sight, start/increment timer
    ai.hasLineOfSight = false;
    ai.lostSightTimer += dt;
  }

  // Chase towards current or last known position
  Vector3 targetPos = ai.hasLineOfSight ? playerPos : ai.lastKnownPlayerPosition;
  Vector3 direction = targetPos - enemyPos;
  direction = NCL::Maths::Vector::Normalise(direction);

  auto& bodyID = ecs.get<JPH::BodyID>(enemyHandle);
  JPH::Vec3 currentVel = bodyInterface.GetLinearVelocity(bodyID);
  JPH::Vec3 newVel = JPH::Vec3(direction.x * ai.chaseSpeed, currentVel.GetY(),
                               direction.z * ai.chaseSpeed);
  bodyInterface.SetLinearVelocity(bodyID, newVel);
}

void EnemySystem::AttackBehavior(ecs::EntityHandle enemyHandle, EnemyAI& ai,
                                 float dt) {
  auto& ecs = scene.getEcs();

  if (!ecs.valid(enemyHandle))
    return;
  if (!ecs.all_of<JPH::BodyID>(enemyHandle))
    return;

  // Stop moving
  auto& bodyID = ecs.get<JPH::BodyID>(enemyHandle);
  JPH::Vec3 currentVel = bodyInterface.GetLinearVelocity(bodyID);
  JPH::Vec3 newVel = JPH::Vec3(0, currentVel.GetY(), 0);
  bodyInterface.SetLinearVelocity(bodyID, newVel);

  // TODO: Implement attack logic
  // - Play attack animation
  // - Deal damage to player
  // - Attack cooldown
}

float EnemySystem::GetDistanceToPlayer(const ecs::EntityHandle& enemyHandle,
                                       const EnemyAI& ai) const {
  auto& ecs = scene.getEcs();

  if (!ecs.valid(enemyHandle) || !ecs.valid(ai.playerHandle))
    return 99999.0f;
  if (!ecs.all_of<components::Transform>(enemyHandle))
    return 99999.0f;
  if (!ecs.all_of<components::Transform>(ai.playerHandle))
    return 99999.0f;

  auto& enemyTransform = ecs.get<components::Transform>(enemyHandle);
  auto& playerTransform = ecs.get<components::Transform>(ai.playerHandle);

  Vector3 enemyPos = enemyTransform.getLocal().GetPosition();
  Vector3 playerPos = playerTransform.getLocal().GetPosition();

  return NCL::Maths::Vector::Length(playerPos - enemyPos);
}

bool EnemySystem::CanSeePlayer(const ecs::EntityHandle& enemyHandle,
                               const EnemyAI& ai) const {
  auto& ecs = scene.getEcs();

  // Validate entities and components
  if (!ecs.valid(enemyHandle) || !ecs.valid(ai.playerHandle))
    return false;
  if (!ecs.all_of<components::Transform>(enemyHandle))
    return false;
  if (!ecs.all_of<components::Transform>(ai.playerHandle))
    return false;

  // Get positions
  auto& enemyTransform = ecs.get<components::Transform>(enemyHandle);
  auto& playerTransform = ecs.get<components::Transform>(ai.playerHandle);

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

  // If we hit something, check if it's the player
  return hitEntity.getHandle() == ai.playerHandle;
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