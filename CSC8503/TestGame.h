#pragma once

#include "EnemyGameObject.h"
#include "GameTechRendererInterface.h"
#include "MainMenu.h"
#include "NavigationMesh.h"
#include "Shader.h"
#include "ZetaComponents.h"
#include "scene.hpp"

#include <ecs/entity.hpp>
#include <map> // added for remote player health storage
#include <memory>
#include <vector>

// puzzleelements
#include "Components/ButtonComponent.h"
#include "Components/CableComponent.h"
#include "Components/DoorComponent.h"
#include "Components/GeneratorComponent.h"
#include "Components/KeyComponent.h"
#include "Components/PlatformComponent.h"
#include "Components/PoolsComponent.h"
#include "Components/PressurePlateComponent.h"
#include "Events/PuzzleEvents.h"
#include "Systems/ButtonSystem.h"
#include "Systems/CableSystem.h"
#include "Systems/DoorSystem.h"
#include "Systems/GeneratorSystem.h"
#include "Systems/KeySystem.h"
#include "Systems/PlatformSystem.h"
#include "Systems/PoolsSystem.h"
#include "Systems/PressurePlateSystem.h"
#include "components/networkObj.hpp"

#ifdef JPH_PLATFORM_BLUE
#include "Jolt/Core/PlatformBlue.h"
#endif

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

#include "GameClient.h"
#include "GameServer.h"
#include "NetworkSync.h"

namespace NCL::CSC8503 {

  struct Sanctum {
    NCL::Rendering::Mesh roleT;
    NCL::Rendering::Mesh chair;
    NCL::Rendering::Mesh straight;
    NCL::Rendering::Mesh straightEndL;
    NCL::Rendering::Mesh straightEndR;
    NCL::Rendering::Mesh cornerInBoth;
    NCL::Rendering::Mesh cornerInL;
    NCL::Rendering::Mesh cornerInLOutR;
    NCL::Rendering::Mesh cornerInLOutREnd;
    NCL::Rendering::Mesh cornerInR;
    NCL::Rendering::Mesh cornerInROutL;
    NCL::Rendering::Mesh cornerInROutLEnd;
    NCL::Rendering::Material roleTMat;
    NCL::Rendering::Material chairMat;
    NCL::Rendering::Material wallMat;
    components::Animation roleTAnim;
  };

  class ThetaCharacter;
  class ZetaCharacter;

  struct EnemySpawnConfig {
    Vector3 spawnPosition;
    Vector3 patrolPointA;
    Vector3 patrolPointB;
    EnemyType enemyType;
  };

  class TestGame {
  public:
    TestGame(NCL::Scene& scene, GameTechRendererInterface& renderer,
             JPH::PhysicsSystem& physics, JPH::TempAllocatorImpl& tempAllocator,
             JPH::JobSystemThreadPool& jobSystem, MainMenu& ref,
             GameState state = GameState::TestLevel1);
    ~TestGame();

    void UpdateGame(float dt);

    bool IsNetworkValid() const { return networkValid; }

    bool HasServerShutdown() const {
      return netcode && netcode->HasServerShutdown();
    }

    void ReturnNotifications(std::vector<Notification>& notifications) {
      if (netcode)
        netcode->ReturnNotifications(notifications);
    }

    void ResetLevel();

    GameState GetNextStateRequest() const {
      if (nextStateRequest == GameState::TestLevel1 ||
          nextStateRequest == GameState::TestLevel2 ||
          nextStateRequest == GameState::TestLevel3) {
        return GameState::Playing;
      }
      return nextStateRequest;
    }

  private:
    void InitialiseAssets();
    void InitWorld();
    // Object spawning
    void SpawnRandomObjects();
    void SpawnWall(const Vector3& startPos, const Vector3& endPos, float height,
                   float thickness);
    void SpawnEnemies(const std::vector<EnemySpawnConfig>& enemyConfigs);
    void SpawnDoors(const std::string& doorName, const Vector3& position,
                    const Vector3& scale, const Vector3& rotation, bool isExit,
                    bool isRepeatable, int playerID,
                    const std::vector<int>& powerIDs, int signalNums,
                    Vector4 color);
    void SpawnGenerators(const std::string& generatorName,
                         const Vector3& position, const Vector3& scale,
                         const Vector3& rotation, int outputID, Vector4 color);
    void SpawnPressurePlates(const std::string pressurePlateName,
                             const Vector3& position, const Vector3& scale,
                             const Vector3& rotation, float weightThreshold,
                             bool isRepeatable, int outputSignalID,
                             Vector4 color);
    void SpawnCables(const std::string& cableName, const Vector3& startPos,
                     const Vector3& endPos, int cableID, int powerSignalID,
                     float interactRange, bool isActive, Vector4 color);
    void SpawnPools(const std::string& poolName, const Vector3& position,
                    const Vector3& scale, float damagePerSecond,
                    std::vector<int> powerIDs, int requiredSignals,
                    bool isActive, Vector4 color);
    void SpawnPlatforms(const std::string& platformName,
                        const Vector3& position, const Vector3& scale,
                        const Vector3& rotation, bool isFixedTrack, float speed,
                        std::vector<Vector3> waypoints, bool loop,
                        bool pingpong, bool forward, bool hasPower,
                        std::vector<int> powerIDs, int signalNums,
                        Vector4 color);
    void SpawnKeys(const std::vector<Vector3>& positions);
    void SpawnButtons(const std::string& buttonName, const Vector3& position,
                      const Vector3& scale, const Vector3& rotation,
                      bool isRepeatable, int outputSignalID, Vector4 color);
    void SpawnCube(const std::string& name, const Vector3& position,
                   const Vector3& scale, const Vector3& rotation,
                   const Vector4& color, bool isStatic);

    // Levels initialisation
    void InitLevel_1();
    void InitLevel_2();
    void InitLevel_3();
    void OnLevelComplete(const Events::LevelCompleteEvent& e);

    void HandleCharacterSwitch();
    // void HandlePlayerInput(float dt);
    void UpdateParticles(float dt);
    void UpdateCamera(float dt);
    void DrawNavigationMesh();

    InputTracker GatherInputs();

    bool pendingLevelSwitch = false;
    GameState pendingLevel = GameState::TestLevel1;

    void QueueLevelSwitch(GameState nextLevel);
    void ApplyPendingLevelSwitch();

    NCL::Scene& scene;
    GameTechRendererInterface& renderer;
    JPH::PhysicsSystem& physics;
    JPH::TempAllocatorImpl& tempAllocator;
    GameState currentState = GameState::TestLevel1;
    GameState nextStateRequest = GameState::Playing;

    MainMenu& menu;

    bool isLoading = false;

    JPH::JobSystemThreadPool& jobSystem;

    JPH::BodyInterface* bodyInterface;

    NCL::Rendering::Mesh cubeMesh{};
    NCL::Rendering::Mesh capsuleMesh{};
    NCL::Rendering::Mesh sphereMesh{};
    NCL::Rendering::SharedShader basicShader = nullptr;
    NCL::Rendering::SharedTexture skybox = nullptr;
    
    Sanctum sanctum;

    ecs::Entity cameraEntity{};

    std::unique_ptr<ZetaCharacter> zeta;
    std::unique_ptr<ThetaCharacter> theta;
    PlayerCharacter* activeCharacter = nullptr;

    ecs::Entity zetaEntity{};
    ecs::Entity thetaEntity{};

    std::map<int, std::pair<float, float>> remotePlayerHealth;

    bool tabKeyWasDown = false;
    float damageCooldown = 0.0f;

    float accumulator = 0.0f;

    std::shared_ptr<NetCodeSession> netcode = nullptr;
    NetworkRole mode;
    CharacterChoice characterChoice = CharacterChoice::None;
    std::string playerName;
    bool networkValid;

    // puzzleElements System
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
    // Exit state tracking
    bool zetaExited = false;
    bool thetaExited = false;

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

    // Nav mesh
    std::unique_ptr<NavigationMesh> navMesh;
    static constexpr bool SHOW_NAV_MESH_DEBUG = false;
  };
} // namespace NCL::CSC8503
