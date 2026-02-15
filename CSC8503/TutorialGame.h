#pragma once

#include "PhysicsSystem.h"

#include "MeshAnimation.h"

#include "GameTechRendererInterface.h"
#include "Shader.h"
#include "scene.hpp"

namespace NCL::CSC8503 {
  class TutorialGame {
  public:
    TutorialGame(NCL::Scene& scene, GameTechRendererInterface& renderer,
                 PhysicsSystem& physics);
    ~TutorialGame() = default;

    virtual void UpdateGame(float dt);

  protected:
    void InitialiseAssets();

    void UpdateKeys();
    void UpdatePhysics(float dt);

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
                           float colSpacing, const Vector3& cubeDims);

    void InitDefaultFloor();

    ecs::Entity AddFloorToWorld(std::string name, const Vector3& position);
    ecs::Entity AddSphereToWorld(std::string name, const Vector3& position,
                                 float radius, float inverseMass = 10.0f);
    ecs::Entity AddCubeToWorld(std::string name, const Vector3& position,
                               Vector3 dimensions, float inverseMass = 10.0f);

    ecs::Entity AddPlayerToWorld(std::string name, const Vector3& position);
    ecs::Entity AddEnemyToWorld(std::string name, const Vector3& position);

    GameTechRendererInterface& renderer;
    PhysicsSystem& physics;

    NCL::Scene& scene;

    Controller* controller;

    bool useGravity;
    bool inSelectionMode;

    float forceMagnitude;

    Mesh capsuleMesh{};
    Mesh cubeMesh{};
    Mesh sphereMesh{};

    SharedTexture basicTex = nullptr;
    SharedShader basicShader = nullptr;

    // Coursework Meshes
    LoadedGLTFScene charMesh{};
    Mesh enemyMesh{};

    MeshAnimation* enemyAnim = nullptr;
  };
} // namespace NCL::CSC8503
