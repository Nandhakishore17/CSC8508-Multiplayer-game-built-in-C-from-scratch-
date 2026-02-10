#include "TutorialGame.h"
#include "GameWorld.h"
#include "PhysicsObject.h"
#include "RenderObject.h"
#include "TextureLoader.h"

#include "components/camera.hpp"
#include "components/transform.hpp"

#include "OrientationConstraint.h"
#include "PositionConstraint.h"
#include "StateGameObject.h"
#include "Window.h"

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

#include "GLTFLoader.h"
#include "MeshAnimation.h"

#ifdef _PS5
#include "PS5Window.h"
#endif

JPH_SUPPRESS_WARNINGS

using namespace JPH;    

using namespace JPH::literals;

using namespace std;

using namespace NCL;
using namespace CSC8503;

TutorialGame::TutorialGame(NCL::Scene& scene,
                           GameTechRendererInterface& inRenderer,
                           JPH::PhysicsSystem& inPhysics)
    : scene(scene), renderer(inRenderer), physics(inPhysics) {
  forceMagnitude = 10.0f;
  useGravity = false;
  inSelectionMode = false;

  InitialiseAssets();

#ifdef _PS5
  NCL::PS5::PS5Window* w = (NCL::PS5::PS5Window*)Window::GetWindow();

  world.GetMainCamera().SetController(*w->GetController());
#endif
}

/*

Each of the little demo scenarios used in the game uses the same 2 meshes,
and the same texture and shader. There's no need to ever load in anything else
for this module, even in the coursework, but you can add it if you like!

*/
void TutorialGame::InitialiseAssets() {
  cubeMesh = new Rendering::Mesh(renderer.LoadMesh("cube.msh"));
  sphereMesh = new Rendering::Mesh(renderer.LoadMesh("sphere.msh"));

  auto loadedScene = new NCL::Rendering::LoadedGLTFScene(renderer.LoadGltf("CesiumMan/CesiumMan.gltf"));
  charMesh = loadedScene;
  enemyMesh = new Rendering::Mesh(renderer.LoadMesh("Role_T.msh"));

  capsuleMesh = new Rendering::Mesh(renderer.LoadMesh("capsule.msh"));

  basicTex = renderer.LoadTexture("checkerboard.png");
  basicShader = renderer.LoadShader("scene.vert", "scene.frag");

  enemyAnim = new NCL::Rendering::MeshAnimation("Role_T.anm");

  InitWorld();
}

void TutorialGame::UpdateGame(float dt) {
  UpdateKeys();

  if (useGravity) {
    Debug::Print("(G)ravity on", Vector2(5, 95), Debug::RED);
  } else {
    Debug::Print("(G)ravity off", Vector2(5, 95), Debug::RED);
  }

  Debug::DrawLine(Vector3(), Vector3(100, 0, 0), Vector4(1, 0, 0, 1));
  Debug::DrawLine(Vector3(), Vector3(0, 100, 0), Vector4(0, 1, 0, 1));
  Debug::DrawLine(Vector3(), Vector3(0, 0, 100), Vector4(0, 0, 1, 1));

  const int cCollisionSteps = 1;

  physics.Update(dt, cCollisionSteps, &tempAllocator, &job_system);
}

void TutorialGame::UpdateKeys() {
  if (Window::GetKeyboard()->KeyPressed(KeyCodes::F1)) {
    InitWorld(); // We can reset the simulation at any time with F1
  }

  if (Window::GetKeyboard()->KeyPressed(KeyCodes::G)) {
    useGravity = !useGravity; // Toggle gravity!
    if (useGravity) {
      physics.SetGravity({0, -9.81f, 0});
    } else {
      physics.SetGravity({0, 0, 0});
    }
  }
}

void TutorialGame::InitWorld() {
  scene.clear();

  auto cameraEntity = scene.createEntity("Camera");
  auto& camTransform = cameraEntity.addComponent<components::Transform>();
  camTransform.getLocalMut().SetPosition({0, 0, -5});
  auto& camComp = cameraEntity.addComponent<components::PerspectiveCameraZO>(
      components::PerspectiveCamera::PerspectiveParams{
          .fov = 90.f,
          .aspect = Window::GetWindow()->GetScreenAspect(),
      });

  InitMixedGridWorld(10, 10, 3.5f, 3.5f);

  InitDefaultFloor();
}

/*

A single function to add a large immoveable cube to the bottom of our world

*/
ecs::Entity TutorialGame::AddFloorToWorld(std::string name,
                                          const Vector3& position) {
  auto entity = scene.createEntity(name);

  Vector3 floorSize = Vector3(200, 2, 200);

  auto& transform = entity.addComponent<components::Transform>();
  transform.getLocalMut().SetPosition(position).SetScale(floorSize);

  entity.addComponent<Rendering::Mesh>(cubeMesh);

  // TODO: Add material
  // TODO: Physics and bounding volume

  return entity;
}

/*

Builds a game object that uses a sphere mesh for its graphics, and a bounding
sphere for its rigid body representation. This and the cube function will let
you build a lot of 'simple' physics worlds. You'll probably need another
function for the creation of OBB cubes too.

*/
ecs::Entity TutorialGame::AddSphereToWorld(std::string name,
                                           const Vector3& position,
                                           float radius, float inverseMass) {
  auto entity = scene.createEntity(name);

  auto& transform = entity.addComponent<components::Transform>();
  transform.getLocalMut().SetPosition(position).SetScale(
      {radius, radius, radius});

  entity.addComponent<Rendering::Mesh>(sphereMesh);

  // TODO: Add material
  // TODO: Physics and bounding volume
  return entity;
}

ecs::Entity TutorialGame::AddCubeToWorld(std::string name,
                                         const Vector3& position,
                                         Vector3 dimensions,
                                         float inverseMass) {
  auto entity = scene.createEntity(name);

  auto& transform = entity.addComponent<components::Transform>();
  transform.getLocalMut().SetPosition(position).SetScale(dimensions);

  entity.addComponent<Rendering::Mesh>(cubeMesh);

  // TODO: Add material
  // TODO: Physics and bounding volume
  return entity;
}

ecs::Entity TutorialGame::AddPlayerToWorld(std::string name,
                                           const Vector3& position) {
  float meshSize = 1.0f;
  float inverseMass = 0.5f;

  auto entity = scene.createEntity(name);

  auto& transform = entity.addComponent<components::Transform>();
  transform.getLocalMut().SetPosition(position).SetScale(
      {meshSize, meshSize, meshSize});

  // TODO: Need function to load a GLTF scene into the ECS

  // TODO: Add material
  // TODO: Physics and bounding volume
  return entity;
}

ecs::Entity TutorialGame::AddEnemyToWorld(std::string name,
                                          const Vector3& position) {
  float meshSize = 3.0f;
  float inverseMass = 0.5f;

  auto entity = scene.createEntity(name);

  auto& transform = entity.addComponent<components::Transform>();
  transform.getLocalMut().SetPosition(position).SetScale(
      {meshSize, meshSize, meshSize});

  entity.addComponent<Rendering::Mesh>(enemyMesh);

  // TODO: Add material
  // TODO: Physics and bounding volume
  return entity;
}

void TutorialGame::InitDefaultFloor() {
  AddFloorToWorld("Floor", Vector3(0, -20, 0));
}

void TutorialGame::InitGameExamples() {
  AddPlayerToWorld("Player", Vector3(0, 5, 0));
  AddEnemyToWorld("Enemy", Vector3(5, 5, 0));
}

void TutorialGame::InitSphereGridWorld(int numRows, int numCols,
                                       float rowSpacing, float colSpacing,
                                       float radius) {
  for (int x = 0; x < numCols; ++x) {
    for (int z = 0; z < numRows; ++z) {
      Vector3 position = Vector3(x * colSpacing, 10.0f, z * rowSpacing);
      AddSphereToWorld("Sphere", position, radius, 1.0f);
    }
  }
  AddFloorToWorld("Floor", Vector3(0, -2, 0));
}

void TutorialGame::InitMixedGridWorld(int numRows, int numCols,
                                      float rowSpacing, float colSpacing) {
  float sphereRadius = 1.0f;
  Vector3 cubeDims = Vector3(1, 1, 1);

  for (int x = 0; x < numCols; ++x) {
    for (int z = 0; z < numRows; ++z) {
      Vector3 position = Vector3(x * colSpacing, 10.0f, z * rowSpacing);

      if (rand() % 2) {
        AddCubeToWorld("Cube", position, cubeDims);
      } else {
        AddSphereToWorld("Sphere", position, sphereRadius);
      }
    }
  }
}

void TutorialGame::InitCubeGridWorld(int numRows, int numCols, float rowSpacing,
                                     float colSpacing,
                                     const Vector3& cubeDims) {
  for (int x = 1; x < numCols + 1; ++x) {
    for (int z = 1; z < numRows + 1; ++z) {
      Vector3 position = Vector3(x * colSpacing, 10.0f, z * rowSpacing);
      AddCubeToWorld("Cube", position, cubeDims, 1.0f);
    }
  }
}
