#pragma once

#include "Vector.h"

namespace settings {
  namespace Zeta {
    // Movement
    constexpr float MoveSpeed = 10.0f;
    constexpr float JumpImpulse = 12.0f;
    constexpr float GroundY = 0.5f;
    constexpr float Mass = 1.0f;
    constexpr float GravityScale = 1.0f;

    // Double-jump
    constexpr int MaxJumps = 2;
    constexpr float GroundedVelThreshold = 0.05f;

    // Visual
    constexpr float ScaleX = 1.0f;
    constexpr float ScaleY = 1.0f;
    constexpr float ScaleZ = 1.0f;
    inline const NCL::Maths::Vector4 Color{0.1f, 0.8f, 1.0f,
                                           1.0f}; // electric blue

    // Zap projectile
    constexpr float ProjectileSpeed = 40.0f;
    constexpr float ProjectileLifetime = 3.0f;
    constexpr float ProjectileRadius = 0.2f;
    inline const NCL::Maths::Vector4 ProjectileColor{0.3f, 0.9f, 1.0f, 1.0f};
    constexpr float ProjectileDamage = 80.0f;

    // Health / Rock vulnerability
    constexpr float MaxHealth = 100.0f;
    constexpr float RockDamageMulti = 2.0f;

    // Cable teleport
    constexpr float CableTriggerDist = 2.0f; // overlap radius for cable nodes

    // Generator visual
    inline const NCL::Maths::Vector4 GeneratorOffColor{0.4f, 0.4f, 0.4f, 1.0f};
    inline const NCL::Maths::Vector4 GeneratorOnColor{1.0f, 0.9f, 0.2f, 1.0f};

    // Water enemy
    inline const NCL::Maths::Vector4 WaterEnemyColor{0.1f, 0.3f, 0.8f, 1.0f};

    // Cable node
    inline const NCL::Maths::Vector4 CableNodeColor{0.9f, 0.7f, 0.1f, 1.0f};
  } // namespace Zeta

  namespace Theta {
    // Movement — half of Zeta's speed
    constexpr float MoveSpeed = Zeta::MoveSpeed * 0.5f;
    constexpr float JumpImpulse = 80.0f;
    constexpr float GroundY = 1.0f;
    constexpr float Mass = 10.0f; // heavy
    constexpr float GravityScale = 1.2f;

    // Visual — larger than Zeta
    constexpr float ScaleX = 1.5f;
    constexpr float ScaleY = 1.5f;
    constexpr float ScaleZ = 1.5f;
    inline const NCL::Maths::Vector4 Color{0.7f, 0.4f, 0.1f,
                                           1.0f}; // iron/brown

    // Collider — bigger capsule (half-height, radius)
    constexpr float CapsuleHalfHeight = .5f;
    constexpr float CapsuleRadius = 0.5f;

    // Health
    constexpr float MaxHealth = 200.0f;

    // Ground Slam
    constexpr float SlamImpulse = 50.0f; // downward force
    constexpr float SlamRadius = 6.0f;   // sphere overlap radius
    constexpr float SlamForce = 20.0f;   // outward force on hit objects
    constexpr float GroundedVelThreshold = 0.05f;

    // Lockdown
    constexpr float LockedDownMass = 1000.0f; // effectively immovable

    // Pressure plate
    constexpr float PressurePlateRequiredMass = 10.0f;
    inline const NCL::Maths::Vector4 PlateOffColor{0.5f, 0.5f, 0.3f, 1.0f};
    inline const NCL::Maths::Vector4 PlateOnColor{0.2f, 1.0f, 0.3f, 1.0f};
    constexpr float PlateSize = 2.0f;
    constexpr float PlateHeight = 0.2f;
  } // namespace Theta
} // namespace settings
