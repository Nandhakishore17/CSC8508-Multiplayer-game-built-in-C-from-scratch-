#pragma once

#include "Vector.h"

namespace settings {
  namespace Tutorial {
    // Camera
    constexpr float CameraStartX     = 15.0f;
    constexpr float CameraStartY     = 25.0f;
    constexpr float CameraStartZ     = -20.0f;
    constexpr float CameraStartPitch = 30.0f;
    constexpr float CameraFov        = 60.0f;

    // Floor
    constexpr float FloorPosY   = -2.0f;
    constexpr float FloorScaleX = 200.0f;
    constexpr float FloorScaleY = 2.0f;
    constexpr float FloorScaleZ = 200.0f;
    constexpr float FloorTopY   = FloorPosY + FloorScaleY * 0.5f;
    inline const NCL::Maths::Vector4 FloorColor{0.2f, 0.8f, 0.2f, 1.0f};

    // Cube defaults
    constexpr float CubeMass         = 2.0f;
    constexpr float CubeGravityScale = 1.0f;
    constexpr float CubeFriction     = 5.0f;
    constexpr float CubeRestitution  = 0.4f;

    // Sphere defaults
    constexpr float SphereMass         = 1.0f;
    constexpr float SphereGravityScale = 1.0f;
    constexpr float SphereFriction     = 5.0f;
    constexpr float SphereRestitution  = 1.0f;

    // Player
    constexpr float PlayerMeshSize    = 1.0f;
    constexpr float PlayerMass        = 1.0f;
    constexpr float PlayerGravityScale = 1.0f;
    constexpr float PlayerGroundY     = 1.0f;
    inline const NCL::Maths::Vector4 PlayerColor{0.2f, 0.6f, 1.0f, 1.0f};

    // Enemy
    constexpr float EnemyMeshSize     = 3.0f;
    constexpr float EnemyMass         = 2.0f;
    constexpr float EnemyGravityScale = 1.0f;
    constexpr float EnemyGroundY      = 3.0f;
    inline const NCL::Maths::Vector4 EnemyColor{1.0f, 0.3f, 0.3f, 1.0f};

    // Mixed grid world
    constexpr int   GridRows    = 10;
    constexpr int   GridCols    = 10;
    constexpr int   GridLayers  = 3;
    constexpr float RowSpacing  = 3.5f;
    constexpr float ColSpacing  = 3.5f;
    constexpr float LayerSpacing = 5.0f;
    constexpr float SpawnHeight = 10.0f;
    constexpr float SphereRadius = 1.0f;
    constexpr float CubeDimension = 1.0f;

    // Light
    inline const NCL::Maths::Vector3 LightDirection{0.3f, -1.0f, 0.5f};
    inline const NCL::Maths::Vector3 LightColor{1.0f, 0.95f, 0.85f};
    constexpr float LightIntensity = 1.0f;
  } // namespace Tutorial
} // namespace settings
