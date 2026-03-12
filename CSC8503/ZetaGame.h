#pragma once

#include "GameTechRendererInterface.h"
#include "Shader.h"
#include "ZetaComponents.h"
#include "scene.hpp"

#include <ecs/entity.hpp>
#include <memory>
#include <vector>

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

#include "NetworkSync.h"
#include "MainMenu.h"

namespace NCL::CSC8503 {
    class PlayerCharacter;
    class ZetaCharacter;
    class ThetaCharacter;

  class ZetaGame {
  public:
    ZetaGame(NCL::Scene& scene, GameTechRendererInterface& renderer,
             JPH::PhysicsSystem& physics, MainMenu& menuRef);
    ~ZetaGame();

      void UpdateGame(float dt);

    bool IsNetworkValid() const { return networkValid; }

    bool HasServerShutdown() const {
        return netcode && netcode->HasServerShutdown();
    }

    void ReturnNotifications(std::vector<Notification>& notifications) { if (netcode) netcode->ReturnNotifications(notifications); }

  private:
    void InitialiseAssets();
    void InitWorld();
    void InitWalls();

      void SpawnRandomObjects();
      void SpawnGenerators();
      void SpawnWaterEnemies();
      void SpawnRockEnemies();
      void SpawnCableNodes();
      void SpawnPressurePlates(std::vector<Vector2> spawns);
    void SpawnWall(const Vector3& startPos, const Vector3& endPos, float height, float thickness);

      void HandleCharacterSwitch();
      void CheckEnemyCollisions();
      void UpdateCamera(float dt);
      void DrawHUD();

    InputTracker GatherInputs();

    NCL::Scene& scene;
    GameTechRendererInterface& renderer;
    JPH::PhysicsSystem& physics;
    MainMenu& menu;

    JPH::TempAllocatorImpl tempAllocator{10 * 1024 * 1024};

      JPH::JobSystemThreadPool jobSystem{
          JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers,
          static_cast<int>(std::thread::hardware_concurrency() - 1)};

      JPH::BodyInterface* bodyInterface = nullptr;

      NCL::Rendering::Mesh cubeMesh{};
      NCL::Rendering::Mesh capsuleMesh{};
      NCL::Rendering::Mesh sphereMesh{};
      NCL::Rendering::SharedShader basicShader = nullptr;

      std::unique_ptr<ZetaCharacter> zeta;
      std::unique_ptr<ThetaCharacter> theta;
      PlayerCharacter* activeCharacter = nullptr;

      ecs::Entity cameraEntity{};

    bool tabKeyWasDown = false;
    float damageCooldown = 0.0f;

    NetCodeSession* netcode = nullptr;
    NetworkRole mode;
    CharacterChoice characterChoice = CharacterChoice::None;
    std::string playerName;
    bool networkValid = true;

	float accumulator = 0.0f;
  };

} // namespace NCL::CSC8503
