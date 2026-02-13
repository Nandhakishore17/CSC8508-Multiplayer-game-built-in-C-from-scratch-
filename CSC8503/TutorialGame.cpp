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
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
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

// Layer that objects can be in, determines which other objects it can collide
// with Typically you at least want to have 1 layer for moving bodies and 1
// layer for static bodies, but you can have more layers if you want. E.g. you
// could have a layer for high detail collision (which is not used by the
// physics simulation but only if you do collision testing).
namespace Layers {
  static constexpr ObjectLayer NON_MOVING = 0;
  static constexpr ObjectLayer MOVING = 1;
  static constexpr ObjectLayer NUM_LAYERS = 2;
}; // namespace Layers

class MyContactListener : public ContactListener {
public:
  // See: ContactListener
  virtual ValidateResult
  OnContactValidate(const Body& inBody1, const Body& inBody2,
                    RVec3Arg inBaseOffset,
                    const CollideShapeResult& inCollisionResult) override {
    cout << "Contact validate callback" << endl;

    // Allows you to ignore a contact before it is created (using layers to not
    // make objects collide is cheaper!)
    return ValidateResult::AcceptAllContactsForThisBodyPair;
  }

  virtual void OnContactAdded(const Body& inBody1, const Body& inBody2,
                              const ContactManifold& inManifold,
                              ContactSettings& ioSettings) override {
    cout << "A contact was added" << endl;
  }

  virtual void OnContactPersisted(const Body& inBody1, const Body& inBody2,
                                  const ContactManifold& inManifold,
                                  ContactSettings& ioSettings) override {
    cout << "A contact was persisted" << endl;
  }

  virtual void OnContactRemoved(const SubShapeIDPair& inSubShapePair) override {
    cout << "A contact was removed" << endl;
  }
};

TutorialGame::TutorialGame(NCL::Scene& scene,
                           GameTechRendererInterface& inRenderer,
                           JPH::PhysicsSystem& inPhysics)
    : scene(scene), renderer(inRenderer), physics(inPhysics), bodyInterface(&inPhysics.GetBodyInterface()) {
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
  cubeMesh = renderer.LoadMesh("cube.msh");
  sphereMesh = renderer.LoadMesh("sphere.msh");

  charMesh = renderer.LoadGltf("CesiumMan/CesiumMan.gltf");
  enemyMesh = renderer.LoadMesh("Role_T.msh");

  capsuleMesh = renderer.LoadMesh("capsule.msh");

  basicTex = renderer.LoadTexture("checkerboard.png");
  basicShader = renderer.LoadShader("scene.vert", "scene.frag");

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

  const int cCollisionSteps = 1;

  physics.Update(dt, cCollisionSteps, &tempAllocator, &jobSystem);

  SyncPhysicsToTransforms();
}

// iterate ECS entities with a Jolt BodyID
void TutorialGame::SyncPhysicsToTransforms() {
  ecs::Ecs& registry = scene.getEcs();

  auto view = registry.view<JPH::BodyID, components::Transform>();

  view.each([&](JPH::BodyID& bodyId, components::Transform& compTransform) {
    JPH::BodyLockRead lock(physics.GetBodyLockInterface(), bodyId);
    if (!lock.Succeeded()) {
      return;
    }

    const JPH::Body& body = lock.GetBody();

    JPH::Vec3 jPos = body.GetPosition();
    JPH::Quat jRot = body.GetRotation();

    compTransform.getLocalMut()
        .SetPosition({jPos.GetX(), jPos.GetY(), jPos.GetZ()})
        .SetOrientation(NCL::Maths::Quaternion(jRot.GetX(), jRot.GetY(),
                                               jRot.GetZ(), jRot.GetW()));
  });
}

void TutorialGame::UpdateKeys() {
  if (Window::GetKeyboard()->KeyPressed(KeyCodes::F1)) {
    InitWorld(); // We can reset the simulation at any time with F1
  }

  if (Window::GetKeyboard()->KeyPressed(KeyCodes::G)) {
    useGravity = !useGravity; // Toggle gravity!
    if (useGravity) {
      physics.SetGravity({0, -9.81f, 0});
      std::printf("[TutorialGame] Gravity enabled\n");
    } else {
      physics.SetGravity({0, 0, 0});
      std::printf("[TutorialGame] Gravity disabled\n");
    }
  }
}

void TutorialGame::InitWorld() {
  scene.clear();

  contactListener = new MyContactListener();

  physics.SetContactListener(contactListener);

  bodyInterface = &physics.GetBodyInterface();

  physics.SetGravity({0.0f, -9.81f, 0.0f});
  useGravity = false;

  auto cameraEntity = scene.createEntity("Camera");
  auto& camTransform = cameraEntity.addComponent<components::Transform>();
  camTransform.getLocalMut().SetPosition({15, -19, -40});
  auto& camComp = cameraEntity.addComponent<components::PerspectiveCameraZO>(
      components::PerspectiveCamera::PerspectiveParams{
          .fov = 90.f,
          .aspect = Window::GetWindow()->GetScreenAspect(),
      });

  InitMixedGridWorld(10, 10, 2, 3.5f, 3.5f, 3.5f, Vector3(0.0f, 50.0f, -15.0f));

  InitDefaultFloor();

  physics.OptimizeBroadPhase();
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

  BoxShapeSettings floorShapeSettings(Vec3(floorSize.x *0.5f, floorSize.y *0.5f, floorSize.z *0.5f));
  floorShapeSettings.SetEmbedded();

  ShapeSettings::ShapeResult floorShapeResult = floorShapeSettings.Create();
  ShapeRefC floorShape = floorShapeResult.Get();

  BodyCreationSettings floorSettings(floorShape, RVec3(position.x, position.y, position.z),Quat::sIdentity(), EMotionType::Static, Layers::NON_MOVING);

  Body* floor = bodyInterface->CreateBody(floorSettings);

  bodyInterface->AddBody(floor->GetID(), EActivation::DontActivate);

  entity.addComponent<JPH::BodyID>(floor->GetID());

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

  BodyCreationSettings sphereSettings(
      new SphereShape(radius), RVec3(position.x, position.y, position.z),
      Quat::sIdentity(), EMotionType::Dynamic, Layers::MOVING);

  sphereSettings.mOverrideMassProperties =
      EOverrideMassProperties::CalculateInertia;
  sphereSettings.mMassPropertiesOverride.mMass = 1.0f / inverseMass;

  //bounciness
  sphereSettings.mRestitution = 0.75f;

  Body* sphere = bodyInterface->CreateBody(sphereSettings);

  bodyInterface->AddBody(sphere->GetID(), EActivation::Activate);

  entity.addComponent<JPH::BodyID>(sphere->GetID());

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

  BoxShapeSettings cubeShapeSettings(Vec3(dimensions.x * 0.5f, dimensions.y * 0.5f, dimensions.z * 0.5f));
  cubeShapeSettings.SetEmbedded();

  ShapeSettings::ShapeResult cubeShapeResult = cubeShapeSettings.Create();
  ShapeRefC cubeShape = cubeShapeResult.Get();
  BodyCreationSettings cubeSettings(
      cubeShape, RVec3(position.x, position.y, position.z), Quat::sIdentity(),
      EMotionType::Dynamic, Layers::MOVING);

  cubeSettings.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
  cubeSettings.mMassPropertiesOverride.mMass = 1.0f / inverseMass;

  Body* cube = bodyInterface->CreateBody(cubeSettings);

  bodyInterface->AddBody(cube->GetID(), EActivation::Activate);

  entity.addComponent<JPH::BodyID>(cube->GetID());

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

  BodyCreationSettings playerSettings(
      new CapsuleShape(0.5f, 1.0f), RVec3(position.x, position.y, position.z),
      Quat::sIdentity(), EMotionType::Dynamic, Layers::MOVING);
  
  playerSettings.mOverrideMassProperties =
      EOverrideMassProperties::CalculateInertia;
  playerSettings.mMassPropertiesOverride.mMass = 1.0f / inverseMass;

  Body* player = bodyInterface->CreateBody(playerSettings);
  
  bodyInterface->AddBody(player->GetID(), EActivation::Activate);
  entity.addComponent<JPH::BodyID>(player->GetID());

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

  BodyCreationSettings enemySettings(
      new CapsuleShape(0.5f, 1.0f), RVec3(position.x, position.y, position.z),
      Quat::sIdentity(), EMotionType::Dynamic, Layers::MOVING);

  enemySettings.mOverrideMassProperties =
      EOverrideMassProperties::CalculateInertia;
  enemySettings.mMassPropertiesOverride.mMass = 1.0f / inverseMass;

  Body* enemy = bodyInterface->CreateBody(enemySettings);

  bodyInterface->AddBody(enemy->GetID(), EActivation::Activate);

  entity.addComponent<JPH::BodyID>(enemy->GetID());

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

void TutorialGame::InitMixedGridWorld(int numRows, int numCols, int numLayers,
                                      float rowSpacing, float colSpacing, float layerSpacing,
                                      const Vector3& origin) {
  float sphereRadius = 1.0f;
  Vector3 cubeDims = Vector3(1, 1, 1);

  // Center the grid about origin.x / origin.z
  float startX = origin.x - (numCols - 1) * colSpacing * 0.5f;
  float startZ = origin.z - (numRows - 1) * rowSpacing * 0.5f;

  for (int y = 0; y < numLayers; ++y) {
    for (int x = 0; x < numCols; ++x) {
      for (int z = 0; z < numRows; ++z) {
        // Use startX/startZ and origin.y so the grid is placed at the requested
        // origin
        Vector3 position =
            Vector3(startX + x * colSpacing, origin.y + y * layerSpacing, startZ + z * rowSpacing);

        if (rand() % 2) {
          AddCubeToWorld("Cube", position, cubeDims);
        } else {
          AddSphereToWorld("Sphere", position, sphereRadius);
        }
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
