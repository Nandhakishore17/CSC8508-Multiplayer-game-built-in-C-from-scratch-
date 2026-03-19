#pragma once

#include "ZetaComponents.h"
#include "scene.hpp"

#include <ecs/entity.hpp>
#include <string>
#include <vector>

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include "fmod.hpp"

namespace NCL {
  class Keyboard;
  namespace Rendering {
    struct Mesh;
  }
} // namespace NCL

namespace NCL::CSC8503 {

  /// Base class for all player characters.
  /// Handles shared logic: entity ownership, health, WASD movement,
  /// single jump, ground detection, and damage intake.
  class PlayerCharacter {
  public:
    PlayerCharacter(NCL::Scene& scene, JPH::PhysicsSystem& physics,
                    JPH::BodyInterface& bodyInterface);
    virtual ~PlayerCharacter() = default;

    // ── Core interface ─────────────────────────────────────────────
    virtual void HandleInput(float dt) = 0;
    virtual void ApplyNetworkInput(float moveX, float moveZ, bool jump, bool actionF, bool actionQ);

    virtual void Update(float dt);
    virtual void TakeDamage(float amount, ElementType type);
    virtual void DrawHUD(float& yOffset) = 0;
    virtual const char* GetName() const = 0;

    // ── Accessors ──────────────────────────────────────────────────
    ecs::Entity& GetEntity() { return entity; }
    const ecs::Entity& GetEntity() const { return entity; }
    bool IsValid() const { return entity.isValid(); }

    float GetHealth() const { return health; }
    float GetMaxHealth() const { return maxHealth; }
    float GetMass() const { return mass; }
    bool IsGrounded() const { return grounded; }

  protected:
    // ── Shared helpers (called by derived classes) ──────────────────
    struct MovementInput {
      float moveX = 0;
      float moveZ = 0;
      bool jumpPressed = false;
    };
    MovementInput ReadWASD() const;
    void ApplyMovement(float moveX, float moveZ, float speed);
    void UpdateGroundDetection();
    void PerformJump(float impulse);
    virtual void OnLand() {}

    // ── Shared state ───────────────────────────────────────────────
    NCL::Scene& scene;
    JPH::PhysicsSystem& physics;
    JPH::BodyInterface& bodyInterface;

    ecs::Entity entity{};
    JPH::BodyID bodyID{};

    float health = 100.0f;
    float maxHealth = 100.0f;
    float mass = 1.0f;
    float moveSpeed = 18.0f;
    float jumpImpulse = 12.0f;
    float capsuleHalfExtent = 1.5f; // half-height + radius for ground ray

    bool grounded = false;
    bool jumpKeyWasDown = false;
	bool wasGroundedLastFrame = false;
    bool initialGroundCheckDone = false;

    FMOD::System* audioSystem;

    std::vector<FMOD::Sound*> painSounds;

    FMOD::Sound* pain1Sound;
    FMOD::Sound* pain2Sound;
    FMOD::Sound* pain3Sound;

    FMOD::Channel* hurtChannel = nullptr;
  };

} // namespace NCL::CSC8503
