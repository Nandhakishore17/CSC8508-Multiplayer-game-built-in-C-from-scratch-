#pragma once

#include "Vector.h"

namespace components {

  struct PlayerTag {
    uint8_t playerIndex = 0;
  };

  struct Velocity {
    NCL::Maths::Vector3 linear{0, 0, 0};
    NCL::Maths::Vector3 angular{0, 0, 0};
  };

  struct SimplePhysics {
    float mass = 1.0f;
    float gravityScale = 1.0f;
    float linearDamping = 0.9f;
    float friction = 0.0f;
    float groundY = 0.0f;
    float groundHalfExtentX = 1e6f;
    float groundHalfExtentZ = 1e6f;
    bool grounded = false;
  };

  struct ParticleEmitter {
    float spawnRate = 10.0f;
    float spawnTimer = 0.0f;
    float particleLifetime = 1.0f;
    float particleSpeed = 3.0f;
    float particleSize = 0.15f;
    NCL::Maths::Vector4 particleColor{0.3f, 0.6f, 1.0f, 1.0f};
    int maxParticles = 30;
  };

  struct Particle {
    float lifetime = 0.0f;
    float maxLifetime = 1.0f;
    NCL::Maths::Vector3 velocity{0, 0, 0};
  };

  struct BoxCollider {
    NCL::Maths::Vector3 halfSize{0.5f, 0.5f, 0.5f};
  };

} // namespace components
