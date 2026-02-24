#include "EnemyGameObject.h"
#include "State.h"
#include "StateTransition.h"
#include "components/color.hpp"
#include "components/transform.hpp"

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/Body.h>

using namespace NCL;
using namespace CSC8503;

EnemySystem::EnemySystem(NCL::Scene& scene, JPH::BodyInterface& bodyInterface)
    : scene(scene), bodyInterface(bodyInterface) {}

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

  // Add visual components (assuming you have mesh loading in TestGame)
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

        const auto& ai = ecs.get<EnemyAI>(enemyHandle);
        float dist = GetDistanceToPlayer(enemyHandle, ai);
        return dist < ai.chaseRange && CanSeePlayer(enemyHandle, ai);
      }));

  // Chase -> Patrol: Player leaves chase range
  ai.stateMachine->AddTransition(
      new StateTransition(chaseState, patrolState, [this, enemyHandle]() {
        auto& ecs = scene.getEcs();
        if (!ecs.valid(enemyHandle) || !ecs.all_of<EnemyAI>(enemyHandle))
          return false;

        const auto& ai = ecs.get<EnemyAI>(enemyHandle);
        float dist = GetDistanceToPlayer(enemyHandle, ai);
        return dist > ai.chaseRange * 1.5f;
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

        const auto& ai = ecs.get<EnemyAI>(enemyHandle);
        float dist = GetDistanceToPlayer(enemyHandle, ai);
        return dist > ai.chaseRange * 1.5f;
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

  Vector3 direction = playerPos - enemyPos;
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
  // Basic line-of-sight check
  // TODO: Implement raycasting for proper line-of-sight
  return true;
}