#pragma once

#include "Vector.h"

namespace settings {
  namespace Player {
    // Movement
    constexpr float MoveSpeed    = 18.0f;
    constexpr float JumpForce    = 12.0f;
    constexpr float GroundY      = 1.0f;
    constexpr float Mass         = 1.0f;
    constexpr float GravityScale = 1.0f;

    // Visual
    constexpr float ScaleX = 1.0f;
    constexpr float ScaleY = 1.0f;
    constexpr float ScaleZ = 1.0f;
    inline const NCL::Maths::Vector4 Color{0.2f, 0.6f, 1.0f, 1.0f};

    // Collider (capsule mesh: X/Z half = 0.5, Y half = 1.0)
    constexpr float ColliderHalfX = 0.5f;
    constexpr float ColliderHalfY = 1.0f;
    constexpr float ColliderHalfZ = 0.5f;
  } // namespace Player
} // namespace settings
