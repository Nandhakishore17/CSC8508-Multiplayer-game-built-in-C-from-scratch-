#pragma once

#include "GameTechRendererInterface.h"
#include "PhysicsSystem.h"
#include "Shader.h"
#include "scene.hpp"

#include <ecs/entity.hpp>
#include <vector>

namespace NCL::CSC8503 {
  class TestGame {
  public:
    TestGame(NCL::Scene& scene, GameTechRendererInterface& renderer,
             PhysicsSystem& physics);
    ~TestGame() = default;

    void UpdateGame(float dt);

  private:
    void InitialiseAssets();
    void InitWorld();
    void SpawnRandomObjects();

    void HandlePlayerInput(float dt);
    void UpdatePhysics(float dt);
    void UpdateParticles(float dt);
    void UpdateCamera(float dt);

    NCL::Scene& scene;
    GameTechRendererInterface& renderer;
    PhysicsSystem& physics;

    Mesh cubeMesh{};
    Mesh capsuleMesh{};
    Mesh sphereMesh{};
    SharedShader basicShader = nullptr;

    ecs::Entity playerEntity{};
    ecs::Entity cameraEntity{};

    // Input state
    enum class InputDevice { Keyboard, Gamepad };
    InputDevice activeInput = InputDevice::Keyboard;

    // Particle tracking
    struct ParticleInfo {
      ecs::EntityHandle handle;
      float lifetime;
      float maxLifetime;
      Vector3 velocity;
    };
    std::vector<ParticleInfo> particles;
  };
} // namespace NCL::CSC8503
