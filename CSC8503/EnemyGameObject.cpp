#include "EnemyGameObject.h"

#include "State.h"
#include "StateTransition.h"
#include "PhysicsObject.h"
#include <Jolt/Physics/Body/Body.h>

using namespace NCL;
using namespace CSC8503;

EnemyGameObject::EnemyGameObject(GameObject* player, const Vector3& patrolA,
                                 const Vector3& patrolB)
    : GameObject("Enemy"), targetPlayer(player), patrolPointA(patrolA),
      patrolPointB(patrolB) {

  currentTarget = patrolPointA;
  stateMachine = new StateMachine();
  InitializeStateMachine();
}

EnemyGameObject::~EnemyGameObject() {
    delete stateMachine;
}

void EnemyGameObject::InitializeStateMachine() {
    // create states
    State* patrolState = new State([this](float dt) { Patrol(dt); });
    State* chaseState = new State([this](float dt) { Chase(dt); });
    State* attackState = new State([this](float dt) { Attack(dt); });

    // add states to state machine
    stateMachine->AddState(patrolState);
    stateMachine->AddState(chaseState);
    stateMachine->AddState(attackState);

    // create transitions

    // patrol -> chase transtion: player enters chase range

    // chase -> patrol transition: player leaves chase range

    // chase -> attack transition: player enters attack range

    // attack -> chase transition: player leaves attack range

    // attack -> patrol transition: player escapes chase range (e.g. player runs away while being attacked)

}
