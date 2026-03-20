#pragma once

#include "Mesh.h"
#include "PlayerCharacter.h"

#include "fmod.hpp"

namespace NCL::CSC8503 {

  class ThetaCharacter : public PlayerCharacter {
  public:
    ThetaCharacter(NCL::Scene& scene, JPH::PhysicsSystem& physics,
                   JPH::BodyInterface& bodyInterface,
                   std::function<void(ecs::Entity&)> entityInitFunc,
                   const Vector2& position);

    // ── PlayerCharacter interface ──────────────────────────────────
    void HandleInput(float dt) override;
    void ApplyNetworkInput(float moveX, float moveZ, bool jump, bool actionF,
                           bool actionQ) override;

    void Update(float dt) override;
    void TakeDamage(float amount, ElementType type) override;
    void DrawHUD(float& yOffset) override;
    const char* GetName() const override { return "Theta"; }

    // ── Theta-specific ─────────────────────────────────────────────
    bool IsLockedDown() const { return isLockedDown; }
    bool IsCharged();
    void CheckPressurePlates();

  private:
    void PerformGroundSlam();
    void OnLand() override;

    bool isLockedDown = false;
    bool lockdownKeyWasDown = false;
    bool slamKeyWasDown = false;
    bool slamActivated = false; // true only after pressing F in air
    float prevYVelocity = 0.0f;

    FMOD::Channel* lockdownChannel = nullptr;
    FMOD::Channel* groundSlamChannel = nullptr;
    FMOD::Channel* landChannel = nullptr;

    FMOD::Sound* lockdownSound = nullptr;
    FMOD::Sound* lockdownSoundReversed = nullptr;
    FMOD::Sound* groundSlamSound = nullptr;
    FMOD::Sound* landSound = nullptr;
  };

} // namespace NCL::CSC8503
