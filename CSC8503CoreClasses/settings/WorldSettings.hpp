#pragma once

#include "Vector.h"

namespace settings {
  namespace World {
    // Floor
    constexpr float FloorPosY       = -0.5f;
    constexpr float FloorScaleX     = 50.0f;
    constexpr float FloorScaleY     = 1.0f;
    constexpr float FloorScaleZ     = 50.0f;
    constexpr float FloorHalfX      = 25.0f;
    constexpr float FloorHalfY      = 0.5f;
    constexpr float FloorHalfZ      = 25.0f;
    inline const NCL::Maths::Vector4 FloorColor{0.55f, 0.55f, 0.55f, 1.0f};

    // Camera
    constexpr float CameraStartX     = 0.0f;
    constexpr float CameraStartY     = 20.0f;
    constexpr float CameraStartZ     = -40.0f;
    constexpr float CameraStartPitch = 25.0f;
    constexpr float CameraFov        = 60.0f;
    constexpr float CameraOffsetX    = 0.0f;
    constexpr float CameraOffsetY    = 15.0f;
    constexpr float CameraOffsetZ    = -25.0f;
    constexpr float CameraSmoothSpeed = 5.0f;
    constexpr float CameraFollowPitch = 30.0f;

    // Directional light
    inline const NCL::Maths::Vector3 LightDirection{0.3f, -1.0f, 0.5f};
    inline const NCL::Maths::Vector3 LightColor{1.0f, 0.95f, 0.85f};
    constexpr float LightIntensity = 1.0f;

    // Object spawning
    constexpr int   SpawnMinCubes      = 5;
    constexpr int   SpawnMaxExtraCubes = 11;   // numCubes = Min + rand() % MaxExtra
    constexpr int   SpawnMinSpheres    = 5;
    constexpr int   SpawnMaxExtraSpheres = 11;
    constexpr int   MaxPlaceAttempts   = 50;
    constexpr float CubeSizeMin        = 0.5f;
    constexpr float CubeSizeMax        = 2.0f;
    constexpr float SphereRadiusMin    = 0.4f;
    constexpr float SphereRadiusMax    = 1.5f;
    constexpr float ObjectGravityScale = 1.0f;
    constexpr float ObjectColorMin     = 0.3f;
    constexpr float ObjectColorMax     = 1.0f;
  } // namespace World
} // namespace settings
