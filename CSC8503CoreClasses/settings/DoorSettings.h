#pragma once
#include "Vector.h"

namespace settings {
  namespace Door {
    // Visual
    constexpr float ScaleX = 1.0f;
    constexpr float ScaleY = 1.0f;
    constexpr float ScaleZ = 1.0f;
    inline const NCL::Maths::Vector4 Color{0.2f, 0.6f, 1.0f, 1.0f};//same color as player

    // Collider
    constexpr float ColliderHalfX = 0.5f;
    constexpr float ColliderHalfY = 1.0f;
    constexpr float ColliderHalfZ = 0.5f;
  } // namespace Door
} // namespace settings
