#pragma once
#include "MeshAnimation.h"

#include "GameTechRendererInterface.h"
#include "Shader.h"
#include "scene.hpp"

#include <Vector.h>
#include "Mesh.h"
#include "Texture.h"
#include "Controller.h"

#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyActivationListener.h>

JPH_SUPPRESS_WARNINGS

using namespace JPH;

using namespace JPH::literals;

using namespace std;

namespace NCL {
  namespace Rendering {
    class Mesh;
    class Texture;
    class Shader;
  } 
  using SharedTexture = std::shared_ptr<Rendering::Texture>;
  using SharedShader = std::shared_ptr<Rendering::Shader>;
}


namespace NCL::CSC8503 {
  class Mesh;
  class Texture;
  class Shader;
  class MeshAnimation;
  struct LoadedGLTFScene;

  class TutorialGame {
  public:
    TutorialGame(NCL::Scene& scene, GameTechRendererInterface& renderer,
                 JPH::PhysicsSystem& physics);
    ~TutorialGame() = default;

    virtual void UpdateGame(float dt);

  protected:
    void InitialiseAssets();

    void UpdateKeys();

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
    void InitMixedGridWorld(int numRows, int numCols, float rowSpacing,
                            float colSpacing);
    void InitCubeGridWorld(int numRows, int numCols, float rowSpacing,
                           float colSpacing, const Maths::Vector3& cubeDims);

    void InitDefaultFloor();

    ecs::Entity AddFloorToWorld(std::string name, const Vector3& position);
    ecs::Entity AddSphereToWorld(std::string name, const Vector3& position,
                                 float radius, float inverseMass = 10.0f);
    ecs::Entity AddCubeToWorld(std::string name, const Maths::Vector3& position,
                               Maths::Vector3 dimensions, float inverseMass = 10.0f);

    ecs::Entity AddPlayerToWorld(std::string name, const Maths::Vector3& position);
    ecs::Entity AddEnemyToWorld(std::string name, const Maths::Vector3& position);

    GameTechRendererInterface& renderer;
    JPH::PhysicsSystem& physics;

    NCL::Scene& scene;

    Controller* controller;

    bool useGravity;
    bool inSelectionMode;

    float forceMagnitude;

    Rendering::Mesh* capsuleMesh;
    Rendering::Mesh* cubeMesh;
    Rendering::Mesh* sphereMesh;

    SharedTexture basicTex;
    SharedShader basicShader;

    // Coursework Meshes
    NCL::Rendering::LoadedGLTFScene* charMesh;
    Rendering::Mesh* enemyMesh;

    MeshAnimation* enemyAnim = nullptr;

  private:
    JPH::TempAllocatorImpl tempAllocator{10 * 1024 * 1024};

    JPH::JobSystemThreadPool job_system{JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, static_cast<JPH::uint>(std::thread::hardware_concurrency() - 1)};
  };
} // namespace NCL::CSC8503
