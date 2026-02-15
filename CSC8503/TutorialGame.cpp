#include "TutorialGame.h"
#include "GameWorld.h"
#include "PhysicsObject.h"
#include "RenderObject.h"
#include "TextureLoader.h"

#include "components/camera.hpp"
#include "components/color.hpp"
#include "components/lights.hpp"
#include "components/player.hpp"
#include "components/transform.hpp"

#include "settings/PhysicsSettings.hpp"
#include "settings/TutorialSettings.hpp"

#include "OrientationConstraint.h"
#include "PositionConstraint.h"
#include "StateGameObject.h"
#include "Window.h"

#include <cmath>

#ifdef _PS5
#include "PS5Window.h"
#endif

using namespace NCL;
using namespace CSC8503;

TutorialGame::TutorialGame(NCL::Scene& scene,
                           GameTechRendererInterface& inRenderer,
                           PhysicsSystem& inPhysics)
    : scene(scene), renderer(inRenderer), physics(inPhysics) {
  forceMagnitude = 10.0f;
  useGravity = true;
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
  cubeMesh = renderer.LoadMesh("cube.msh");
  sphereMesh = renderer.LoadMesh("sphere.msh");

  charMesh = renderer.LoadGltf("CesiumMan/CesiumMan.gltf");
  enemyMesh = renderer.LoadMesh("Role_T.msh");

  capsuleMesh = renderer.LoadMesh("capsule.msh");

  basicTex = renderer.LoadTexture("checkerboard.png");
  basicShader = renderer.LoadShader("default.vert.glsl", "default.frag.glsl");

  enemyAnim = new MeshAnimation("Role_T.anm");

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

  UpdatePhysics(dt);
}

void TutorialGame::UpdatePhysics(float dt) {
  auto view = scene.view<components::Transform, components::Velocity,
                         components::SimplePhysics>();

  for (auto [eId, transform, vel, phys] : view.each()) {
    // Gravity (always applied; ground clamp prevents falling through)
    vel.linear.y += settings::Physics::Gravity * phys.gravityScale * dt;

    // Air damping
    float damping = powf(phys.linearDamping, dt);
    vel.linear.x *= damping;
    vel.linear.z *= damping;

    // Ground friction
    if (phys.grounded && phys.friction > 0.0f) {
      float frictionFactor = 1.0f - phys.friction * dt;
      if (frictionFactor < 0.0f) frictionFactor = 0.0f;
      vel.linear.x *= frictionFactor;
      vel.linear.z *= frictionFactor;
    }

    // Integrate position
    auto pos = transform.getLocal().GetPosition();
    pos.x += vel.linear.x * dt;
    pos.y += vel.linear.y * dt;
    pos.z += vel.linear.z * dt;

    // Ground collision (only when within floor X/Z bounds)
    bool overFloor = (fabsf(pos.x) <= phys.groundHalfExtentX) &&
                     (fabsf(pos.z) <= phys.groundHalfExtentZ);
    if (overFloor && pos.y <= phys.groundY) {
      pos.y = phys.groundY;
      vel.linear.y = 0;
      phys.grounded = true;
    } else {
      phys.grounded = false;
    }

    transform.getLocalMut().SetPosition(pos);
  }
}

void TutorialGame::UpdateKeys() {
  if (Window::GetKeyboard()->KeyPressed(KeyCodes::F1)) {
    InitWorld(); // We can reset the simulation at any time with F1
  }

  if (Window::GetKeyboard()->KeyPressed(KeyCodes::G)) {
    useGravity = !useGravity; // Toggle gravity!
    physics.UseGravity(useGravity);
  }
}

void TutorialGame::InitWorld() {
  scene.clear();
  physics.Clear();

  // Camera
  auto cameraEntity = scene.createEntity("Camera");
  auto& camTransform = cameraEntity.addComponent<components::Transform>();
  camTransform.getLocalMut()
      .SetPosition({settings::Tutorial::CameraStartX,
                    settings::Tutorial::CameraStartY,
                    settings::Tutorial::CameraStartZ})
      .SetOrientation(Quaternion::AxisAngleToQuaterion(
          Vector3(1, 0, 0), settings::Tutorial::CameraStartPitch));
  cameraEntity.addComponent<components::PerspectiveCameraZO>(
      components::PerspectiveCamera::PerspectiveParams{
          .fov = settings::Tutorial::CameraFov,
          .aspect = Window::GetWindow()->GetScreenAspect(),
      });

  // Directional light
  auto lightEntity = scene.createEntity("DirectionalLight");
  lightEntity.addComponent<components::DirectionalLight>(
      components::DirectionalLight{
          .direction = settings::Tutorial::LightDirection,
          .color = settings::Tutorial::LightColor,
          .intensity = settings::Tutorial::LightIntensity,
      });

  InitMixedGridWorld(settings::Tutorial::GridRows,
                     settings::Tutorial::GridCols,
                     settings::Tutorial::RowSpacing,
                     settings::Tutorial::ColSpacing);

  InitDefaultFloor();
}

/*

A single function to add a large immoveable cube to the bottom of our world

*/
ecs::Entity TutorialGame::AddFloorToWorld(std::string name,
                                           const Vector3& position) {
  auto entity = scene.createEntity(name);

  Vector3 floorSize = Vector3(settings::Tutorial::FloorScaleX,
                              settings::Tutorial::FloorScaleY,
                              settings::Tutorial::FloorScaleZ);

  auto& transform = entity.addComponent<components::Transform>();
  transform.getLocalMut().SetPosition(position).SetScale(floorSize);

  entity.addComponent<Rendering::Mesh>(cubeMesh);

  // Floor is static: no Velocity/SimplePhysics, just a collider
  entity.addComponent<components::BoxCollider>(components::BoxCollider{
      .halfSize = floorSize * 0.5f,
  });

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

  float mass = (inverseMass > 0.0f) ? (1.0f / inverseMass)
                                     : settings::Tutorial::SphereMass;
  entity.addComponent<components::Velocity>();
  entity.addComponent<components::SimplePhysics>(components::SimplePhysics{
      .mass = mass,
      .gravityScale = settings::Tutorial::SphereGravityScale,
      .linearDamping = settings::Physics::LinearDamping,
      .friction = settings::Tutorial::SphereFriction,
      .groundY = settings::Tutorial::FloorTopY + radius,
      .groundHalfExtentX = settings::Tutorial::FloorScaleX * 0.5f,
      .groundHalfExtentZ = settings::Tutorial::FloorScaleZ * 0.5f,
      .grounded = false,
  });
  entity.addComponent<components::BoxCollider>(components::BoxCollider{
      .halfSize = {radius, radius, radius},
  });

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

  float mass = (inverseMass > 0.0f) ? (1.0f / inverseMass)
                                     : settings::Tutorial::CubeMass;
  Vector3 halfSize = dimensions * 0.5f;
  entity.addComponent<components::Velocity>();
  entity.addComponent<components::SimplePhysics>(components::SimplePhysics{
      .mass = mass,
      .gravityScale = settings::Tutorial::CubeGravityScale,
      .linearDamping = settings::Physics::LinearDamping,
      .friction = settings::Tutorial::CubeFriction,
      .groundY = settings::Tutorial::FloorTopY + halfSize.y,
      .groundHalfExtentX = settings::Tutorial::FloorScaleX * 0.5f,
      .groundHalfExtentZ = settings::Tutorial::FloorScaleZ * 0.5f,
      .grounded = false,
  });
  entity.addComponent<components::BoxCollider>(components::BoxCollider{
      .halfSize = halfSize,
  });

  return entity;
}

ecs::Entity TutorialGame::AddPlayerToWorld(std::string name,
                                            const Vector3& position) {
  float meshSize = settings::Tutorial::PlayerMeshSize;

  auto entity = scene.createEntity(name);

  auto& transform = entity.addComponent<components::Transform>();
  transform.getLocalMut().SetPosition(position).SetScale(
      {meshSize, meshSize, meshSize});

  entity.addComponent<Rendering::Mesh>(capsuleMesh);
  entity.addComponent<components::Color>(settings::Tutorial::PlayerColor);
  entity.addComponent<components::PlayerTag>();
  entity.addComponent<components::Velocity>();
  entity.addComponent<components::SimplePhysics>(components::SimplePhysics{
      .mass = settings::Tutorial::PlayerMass,
      .gravityScale = settings::Tutorial::PlayerGravityScale,
      .linearDamping = settings::Physics::LinearDamping,
      .groundY = settings::Tutorial::FloorTopY + settings::Tutorial::PlayerGroundY,
      .groundHalfExtentX = settings::Tutorial::FloorScaleX * 0.5f,
      .groundHalfExtentZ = settings::Tutorial::FloorScaleZ * 0.5f,
      .grounded = true,
  });
  entity.addComponent<components::BoxCollider>(components::BoxCollider{
      .halfSize = {meshSize * 0.5f, meshSize, meshSize * 0.5f},
  });

  return entity;
}

ecs::Entity TutorialGame::AddEnemyToWorld(std::string name,
                                           const Vector3& position) {
  float meshSize = settings::Tutorial::EnemyMeshSize;

  auto entity = scene.createEntity(name);

  auto& transform = entity.addComponent<components::Transform>();
  transform.getLocalMut().SetPosition(position).SetScale(
      {meshSize, meshSize, meshSize});

  entity.addComponent<Rendering::Mesh>(enemyMesh);
  entity.addComponent<components::Color>(settings::Tutorial::EnemyColor);
  entity.addComponent<components::Velocity>();
  entity.addComponent<components::SimplePhysics>(components::SimplePhysics{
      .mass = settings::Tutorial::EnemyMass,
      .gravityScale = settings::Tutorial::EnemyGravityScale,
      .linearDamping = settings::Physics::LinearDamping,
      .groundY = settings::Tutorial::FloorTopY + settings::Tutorial::EnemyGroundY,
      .groundHalfExtentX = settings::Tutorial::FloorScaleX * 0.5f,
      .groundHalfExtentZ = settings::Tutorial::FloorScaleZ * 0.5f,
      .grounded = false,
  });
  entity.addComponent<components::BoxCollider>(components::BoxCollider{
      .halfSize = {meshSize * 0.5f, meshSize * 0.5f, meshSize * 0.5f},
  });

  return entity;
}

void TutorialGame::InitDefaultFloor() {
  auto e = AddFloorToWorld("Floor", Vector3(0, settings::Tutorial::FloorPosY, 0));
  e.addComponent<components::Color>(settings::Tutorial::FloorColor);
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
  float sphereRadius = settings::Tutorial::SphereRadius;
  float cubeDim = settings::Tutorial::CubeDimension;
  Vector3 cubeDims = Vector3(cubeDim, cubeDim, cubeDim);

  for (int x = 0; x < numCols; ++x) {
    for (int z = 0; z < numRows; ++z) {
      Vector3 position = Vector3(x * colSpacing,
                                 settings::Tutorial::SpawnHeight,
                                 z * rowSpacing);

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
