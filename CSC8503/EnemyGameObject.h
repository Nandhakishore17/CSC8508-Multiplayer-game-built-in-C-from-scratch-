#pragma once
#include "GameObject.h"
#include "StateMachine.h"

namespace NCL::CSC8503 {
  class EnemyGameObject : public GameObject {
  public:
    EnemyGameObject(GameObject* player, const Vector3& patrolA,
                    const Vector3& patrolB);
    ~EnemyGameObject();

    virtual void Update(float dt) override;

  protected:
    void InitializeStateMachine();

    // state functions
    void Patrol(float dt);
    void Chase(float dt);
    void Attack(float dt);

    // helpers
    bool CanSeePlayer() const;
    float GetDistanceToPlayer() const;

    StateMachine* stateMachine;
    GameObject* targetPlayer;

    Vector3 patrolPointA;
    Vector3 patrolPointB;
    Vector3 currentTarget;
    float patrolSpeed = 5.0f;
    float attackRange = 3.0f;
    float chaseRange = 15.0f;
    float chaseSpeed = 10.0f;
    bool movingToA = true;
  };
}
