#pragma once
#include "MeshAnimation.h"

#include "GameTechRendererInterface.h"
#include "Shader.h"
#include "scene.hpp"

#include "Controller.h"
#include "Mesh.h"
#include "Texture.h"
#include <Vector.h>

#include <Jolt/Jolt.h>

#ifdef JPH_PLATFORM_BLUE
#include "Jolt/Core/PlatformBlue.h" 
#endif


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

JPH_SUPPRESS_WARNINGS

using namespace JPH;

using namespace JPH::literals;

using namespace std;

class MyContactListener;

namespace NCL::CSC8503 {
    class TutorialGame {
    public:
      TutorialGame(NCL::Scene& scene, GameTechRendererInterface& renderer,
                   JPH::PhysicsSystem& physics);
      virtual ~TutorialGame();

      virtual void UpdateGame(float dt);

    protected:
      void InitialiseAssets();

      void UpdateKeys();

      void SyncPhysicsToTransforms(float fixedTimestep);

      void InitWorld();

      /*
      These are some of the world/object creation functions I created when
      testing the functionality in the module. Feel free to mess around with
      them to see different objects being created in different test scenarios
      (constraints, collision types, and so on).
      */
      void InitGameExamples();

      void InitSphereGridWorld(int numRows, int numCols, float rowSpacing,
                               float colSpacing, float radius);
      void InitMixedGridWorld(int numRows, int numCols, int numLayers,
                              float rowSpacing, float colSpacing,
                              float layerSpacing);

      void InitCubeGridWorld(int numRows, int numCols, float rowSpacing,
                             float colSpacing, const Maths::Vector3& cubeDims);

      void InitDefaultFloor();

      void InitFixedConstraint(int numBodies,
                               const Maths::Vector3& startPosition);

      void InitHingeConstraint(int numBodies,
                             const Maths::Vector3& startPosition, float MinAngle, float MaxAngle);

    NCL::Maths::Vector3 Unproject(const NCL::Maths::Vector3& screenPos, ecs::Entity& camEntity);

    ecs::Entity RaycastFind(const Vec3& rayOrigin, const NCL::Maths::Vector3& dir,
                              const float rayLength = 1000.0f);

      ecs::Entity AddFloorToWorld(std::string name,
                                  const NCL::Maths::Vector3& position);
      ecs::Entity AddSphereToWorld(std::string name,
                                   const NCL::Maths::Vector3& position,
                                   float radius, float inverseMass = 10.0f,
                                   bool isStatic = false);
    ecs::Entity AddCubeToWorld(std::string name, const Maths::Vector3& position,
                                 Maths::Vector3 dimensions,
                               float inverseMass = 10.0f, bool isStatic = false);

      ecs::Entity AddPlayerToWorld(std::string name,
                                   const Maths::Vector3& position);
      ecs::Entity AddEnemyToWorld(std::string name,
                                  const Maths::Vector3& position);

      GameTechRendererInterface& renderer;
      JPH::PhysicsSystem& physics;

      NCL::Scene& scene;

      Controller* controller;

      bool useGravity;
      bool inSelectionMode;
      bool slowMotion;

      float forceMagnitude;
      float interpolationAlpha;

      NCL::Rendering::Mesh capsuleMesh{};
      NCL::Rendering::Mesh cubeMesh{};
      NCL::Rendering::Mesh sphereMesh{};

      NCL::Rendering::SharedTexture basicTex = nullptr;
      NCL::Rendering::SharedShader basicShader = nullptr;
      NCL::Rendering::SharedTexture skybox = nullptr;

      // Coursework Meshes
      NCL::Rendering::LoadedGLTFScene charMesh{};
      NCL::Rendering::Mesh enemyMesh{};

      NCL::Rendering::MeshAnimation* enemyAnim = nullptr;

    private:
      JPH::TempAllocatorImpl tempAllocator{10 * 1024 * 1024};

      JPH::JobSystemThreadPool jobSystem{
          JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers,
          static_cast<int>(std::thread::hardware_concurrency() - 1)};

      JPH::BodyInterface* bodyInterface;

      MyContactListener* contactListener;
    };
} // namespace NCL::CSC8503
