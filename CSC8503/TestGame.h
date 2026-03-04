#pragma once

#include "GameTechRendererInterface.h"
#include "Shader.h"
#include "scene.hpp"
#include "EnemyGameObject.h"

#include <ecs/entity.hpp>
#include <vector>
#include <memory>

//puzzleelements
#include "../PuzzleElements/Components/DoorComponent.h"
#include "../PuzzleElements/Events/PuzzleEvents.h"
#include "../PuzzleElements/Systems/DoorSystem.h"
#include "../PuzzleElements/Components/ButtonComponent.h"
#include "../PuzzleElements/Systems/ButtonSystem.h"
#include "../PuzzleElements/Components/PlatformComponent.h"
#include "../PuzzleElements/Systems/PlatformSystem.h"
#include "../PuzzleElements/Components/PressurePlateComponent.h"
#include "../PuzzleElements/Systems/PressurePlateSystem.h"
#include "../PuzzleElements/Components/KeyComponent.h"
#include "../PuzzleElements/Systems/KeySystem.h"
#include "../PuzzleElements/Components/PoolsComponent.h"
#include "../PuzzleElements/Systems/PoolsSystem.h"
#include "../PuzzleElements/Components/GeneratorComponent.h"
#include "../PuzzleElements/Systems/GeneratorSystem.h"
#include "../PuzzleElements/Components/CableComponent.h"
#include "../PuzzleElements/Systems/CableSystem.h"

#include <Jolt/Jolt.h>

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyActivationListener.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>

namespace NCL::CSC8503 {
  class TestGame {
  public:
    TestGame(NCL::Scene& scene, GameTechRendererInterface& renderer,
             JPH::PhysicsSystem& physics);
    ~TestGame();

    void UpdateGame(float dt);

  private:
    void InitialiseAssets();
    void InitWorld();
    // Object spawning
    void SpawnRandomObjects();
    void SpawnWall(const Vector3& startPos, const Vector3& endPos, float height,float thickness);
    void SpawnEnemies();
    void SpawnDoors(const std::string& doorName,
                    const Vector3& position, const Vector3& scale,const Vector3& rotation, 
                    bool isExit, bool isRepeatable,
                    int playerID, int powerID, int signalNums, Vector4 color);
    void SpawnGenerators(const std::string& generatorName,
                         const Vector3& position, const Vector3& scale,const Vector3& rotation,
                         int outputID,Vector4 color);
    void SpawnPressurePlates(const std::string pressurePlateName,
                             const Vector3& position, const Vector3& scale,const Vector3& rotation,
                             float weightThreshold, bool isRepeatable,
                             int outputSignalID,Vector4 color);
    void SpawnCableNodes();
    void SpawnPools(const std::vector<Vector3>& positions);
    void SpawnPlatforms(const std::vector<Vector3>& positions);
    void SpawnKeys(const std::vector<Vector3>& positions);
    void SpawnButtons(const std::vector<Vector3>& positions);
    // Levels initialisation
    void InitLevel_1();
    void InitLevel_2();
    void InitLevel_3();

    void HandlePlayerInput(float dt);
    void UpdateParticles(float dt);
    void UpdateCamera(float dt);

    void SyncPhysicsToTransforms();

    NCL::Scene& scene;
    GameTechRendererInterface& renderer;
    JPH::PhysicsSystem& physics;
    JPH::TempAllocatorImpl tempAllocator{10 * 1024 * 1024};

    JPH::JobSystemThreadPool jobSystem{
        JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers,
        static_cast<int>(std::thread::hardware_concurrency() - 1)};

    JPH::BodyInterface* bodyInterface;

    NCL::Rendering::Mesh cubeMesh{};
    NCL::Rendering::Mesh capsuleMesh{};
    NCL::Rendering::Mesh sphereMesh{};
    NCL::Rendering::SharedShader basicShader = nullptr;
    NCL::Rendering::SharedTexture skybox = nullptr;

    ecs::Entity playerEntity{};
    ecs::Entity cameraEntity{};


    //puzzleElements System
    entt::dispatcher dispatcher;
    std::unique_ptr<systems::DoorSystem> doorSystem;
    std::unique_ptr<systems::ButtonSystem> buttonSystem;
    std::unique_ptr<systems::PlatformSystem> platformSystem;
    std::unique_ptr<systems::PressurePlateSystem> pressurePlateSystem;
    std::unique_ptr<systems::KeySystem> keySystem;
    std::unique_ptr<systems::PoolsSystem> poolsSystem;
    std::unique_ptr<systems::GeneratorSystem> generatorSystem;
    std::unique_ptr<systems::CableSystem> cableSystem;
    // Enemy system
    std::unique_ptr<EnemySystem> enemySystem;

    // Input state
    enum class InputDevice { Keyboard, Gamepad };
    InputDevice activeInput = InputDevice::Keyboard;

    // Particle tracking
    struct ParticleInfo {
      ecs::EntityHandle handle;
      JPH::BodyID bodyID;
      float lifetime;
      float maxLifetime;
    };
    std::vector<ParticleInfo> particles;
  };
} // namespace NCL::CSC8503
