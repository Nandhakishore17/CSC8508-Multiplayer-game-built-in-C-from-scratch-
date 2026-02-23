#pragma once

#include "Vector.h"

namespace settings {
  namespace Particle {
    constexpr float SpawnRate        = 15.0f;
    constexpr float Lifetime         = 0.8f;
    constexpr float Speed            = 4.0f;
    constexpr float Size             = 0.12f;
    constexpr int   MaxParticles     = 40;
    inline const NCL::Maths::Vector4 Color{0.3f, 0.7f, 1.0f, 1.0f};

    // Spawn offset ranges
    constexpr float SpawnOffsetXZ    = 0.3f;
    constexpr float SpawnOffsetYMin  = -0.2f;
    constexpr float SpawnOffsetYMax  = 0.4f;

    // Velocity randomization
    constexpr float VelXZRange       = 1.0f;
    constexpr float VelYMin          = 1.0f;
    constexpr float VelYMax          = 3.0f;

    // Physics
    constexpr float GravityScale     = 0.3f;
    constexpr float ShrinkFactor     = 0.7f;
    constexpr float MovingThreshold  = 0.5f;
  } // namespace Particle
} // namespace settings
