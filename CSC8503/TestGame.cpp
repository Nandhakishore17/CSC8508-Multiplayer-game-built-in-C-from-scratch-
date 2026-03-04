#include "TestGame.h"
#include "PlayerCharacter.h"
#include "ZetaCharacter.h"
#include "ThetaCharacter.h"

#include "components/camera.hpp"
#include "components/color.hpp"
#include "components/lights.hpp"
#include "components/player.hpp"
#include "components/transform.hpp"

#include "settings/InputSettings.hpp"
#include "settings/ParticleSettings.hpp"
#include "settings/PhysicsSettings.hpp"
#include "settings/PlayerSettings.hpp"
#include "settings/WorldSettings.hpp"

#include "Debug.h"
#include "Window.h"

#ifdef _WIN32
#include <Xinput.h>
#include <windows.h>
#endif

#include <cmath>
#include <cstdlib>

#include "StateMachine.h"
#include "State.h"
#include "StateTransition.h"

#include <Jolt/Jolt.h>

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyActivationListener.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>

JPH_SUPPRESS_WARNINGS

using namespace JPH;

using namespace JPH::literals;

using namespace NCL;
using namespace CSC8503;

namespace Layers {
  static constexpr ObjectLayer NON_MOVING = 0;
  static constexpr ObjectLayer MOVING = 1;
  static constexpr ObjectLayer NUM_LAYERS = 2;
} // namespace Layers
namespace {
  float RandF(float lo, float hi) {
    return lo + static_cast<float>(rand()) /
                    (static_cast<float>(RAND_MAX / (hi - lo)));
  }

  struct GamepadState {
    float leftX = 0;
    float leftY = 0;
    bool aButton = false;
    bool connected = false;
  };

  GamepadState PollGamepad() {
    GamepadState gp;
#ifdef _WIN32
    XINPUT_STATE state{};
    if (XInputGetState(0, &state) == ERROR_SUCCESS) {
      gp.connected = true;
      float lx = state.Gamepad.sThumbLX / 32767.0f;
      float ly = state.Gamepad.sThumbLY / 32767.0f;
      if (fabsf(lx) < settings::Input::GamepadDeadzone)
        lx = 0;
      if (fabsf(ly) < settings::Input::GamepadDeadzone)
        ly = 0;
      gp.leftX = lx;
      gp.leftY = ly;
      gp.aButton = (state.Gamepad.wButtons & XINPUT_GAMEPAD_A) != 0;
    }
#endif
    return gp;
  }
} // namespace

// iterate ECS entities with a Jolt BodyID
void TestGame::SyncPhysicsToTransforms() {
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

TestGame::TestGame(NCL::Scene& scene, GameTechRendererInterface& inRenderer,
                   PhysicsSystem& inPhysics)
    : scene(scene), renderer(inRenderer), physics(inPhysics) {
  srand(static_cast<unsigned>(time(nullptr)));

  auto& joltBodyInterface = physics.GetBodyInterface();
  // puzzleElements Systems
  doorSystem = std::make_unique<systems::DoorSystem>(scene.getEcs(), dispatcher, joltBodyInterface);
  buttonSystem = std::make_unique<systems::ButtonSystem>(scene.getEcs(), dispatcher);
  platformSystem = std::make_unique<systems::PlatformSystem>(scene.getEcs(), dispatcher,joltBodyInterface);
  pressurePlateSystem = std::make_unique<systems::PressurePlateSystem>(scene.getEcs(), dispatcher,joltBodyInterface,physics);
  generatorSystem = std::make_unique<systems::GeneratorSystem>(scene.getEcs(), dispatcher);

  InitialiseAssets();
}

TestGame::~TestGame() {
  enemySystem.reset();

  ecs::Ecs& registry = scene.getEcs();
  auto view = registry.view<JPH::BodyID>();

  view.each([&](JPH::BodyID& bodyId) {
    bodyInterface->RemoveBody(bodyId);
    bodyInterface->DestroyBody(bodyId);
  });

  UnregisterTypes();

  particles.clear();
}

void TestGame::InitialiseAssets() {
  cubeMesh = renderer.LoadMesh("cube.msh");
  capsuleMesh = renderer.LoadMesh("capsule.msh");
  sphereMesh = renderer.LoadMesh("sphere.msh");
  basicShader = renderer.LoadShader("default.vert.glsl", "default.frag.glsl");
  auto skyboxCubemap = renderer.LoadCubemap(
      "Cubemap/skyrender0004.png", "Cubemap/skyrender0001.png",
      "Cubemap/skyrender0003.png", "Cubemap/skyrender0006.png",
      "Cubemap/skyrender0002.png", "Cubemap/skyrender0005.png");
  skyboxCubemap->label("Skybox cubemap");
  InitWorld();
}

void TestGame::InitWorld() {
  scene.clear();
  particles.clear();
  physics.SetGravity(Vec3(0, settings::Physics::Gravity, 0));

  bodyInterface = &physics.GetBodyInterface();

  // Camera
  cameraEntity = scene.createEntity("Camera");
  auto& camTransform = cameraEntity.addComponent<components::Transform>();
  camTransform.getLocalMut()
      .SetPosition({settings::World::CameraStartX,
                    settings::World::CameraStartY,
                    settings::World::CameraStartZ})
      .SetOrientation(Quaternion::AxisAngleToQuaterion(
          Vector3(1, 0, 0), settings::World::CameraStartPitch));
  auto& camComp = cameraEntity.addComponent<components::PerspectiveCameraZO>(
      components::PerspectiveCamera::Params{
          .fov = settings::World::CameraFov,
          .aspect = Window::GetWindow()->GetScreenAspect(),
      });
  camComp.setSkybox(skybox);

  // Directional light (sun)
  auto lightEntity = scene.createEntity("DirectionalLight");
  lightEntity.addComponent<components::DirectionalLight>(
      components::DirectionalLight{
          .direction = settings::World::LightDirection,
          .color = settings::World::LightColor,
          .intensity = settings::World::LightIntensity,
      });

  // White ground plane
  auto floorEntity = scene.createEntity("Floor");
  auto& floorTransform = floorEntity.addComponent<components::Transform>();
  floorTransform.getLocalMut()
      .SetPosition({0, settings::World::FloorPosY, 0})
      .SetScale({settings::World::FloorScaleX, settings::World::FloorScaleY,
                 settings::World::FloorScaleZ});
  floorEntity.addComponent<Rendering::Mesh>(cubeMesh);
  floorEntity.addComponent<components::Color>(settings::World::FloorColor);

  BoxShapeSettings floorShapeSettings(Vec3(
      settings::World::FloorScaleX * 0.5f, settings::World::FloorScaleY * 0.5f,
      settings::World::FloorScaleZ * 0.5f));
  floorShapeSettings.SetEmbedded();

  ShapeSettings::ShapeResult floorShapeResult = floorShapeSettings.Create();
  ShapeRefC floorShape = floorShapeResult.Get();

  BodyCreationSettings floorSettings(
      floorShape, RVec3(0, settings::World::FloorPosY, 0), Quat::sIdentity(),
      EMotionType::Static, Layers::NON_MOVING);

  Body* floor = bodyInterface->CreateBody(floorSettings);

  bodyInterface->AddBody(floor->GetID(), EActivation::DontActivate);

  floorEntity.addComponent<JPH::BodyID>(floor->GetID());

  // West Walls
  SpawnWall({-settings::World::FloorHalfX, 0, settings::World::FloorHalfZ},
            {-settings::World::FloorHalfX, 0, -settings::World::FloorHalfZ},
            10.0f, 0.5f);
  // East Walls
  SpawnWall({settings::World::FloorHalfX, 0, settings::World::FloorHalfZ},
            {settings::World::FloorHalfX, 0, -settings::World::FloorHalfZ},
            10.0f, 0.5f);
  // South Walls
  SpawnWall({-settings::World::FloorHalfX, 0, -settings::World::FloorHalfZ},
            {settings::World::FloorHalfX, 0, -settings::World::FloorHalfZ},
            10.0f, 0.5f);
  // North Walls
  SpawnWall({-settings::World::FloorHalfX, 0, settings::World::FloorHalfZ},
            {settings::World::FloorHalfX, 0, settings::World::FloorHalfZ},
            10.0f, 0.5f);
  // North Middle Walls
  SpawnWall({0, 0, settings::World::FloorHalfZ}, {0, 0, 2}, 10.0f, 0.5f);
  // South Middle Walls
  SpawnWall({0, 0, -settings::World::FloorHalfZ}, {0, 0, -2}, 10.0f, 0.5f);
  // Player capsule
  playerEntity = scene.createEntity("Player");
  auto& pTransform = playerEntity.addComponent<components::Transform>();
  pTransform.getLocalMut()
      .SetPosition({20, settings::Player::GroundY, -20})
      .SetScale({settings::Player::ScaleX, settings::Player::ScaleY,
                 settings::Player::ScaleZ});
  playerEntity.addComponent<Rendering::Mesh>(capsuleMesh);
  playerEntity.addComponent<components::Color>(settings::Player::Color);
  playerEntity.addComponent<components::PlayerTag>();

  BodyCreationSettings playerSettings(
      new CapsuleShape(0.5f, 1.0f), RVec3(20, settings::Player::GroundY, -20),
      Quat::sIdentity(), EMotionType::Dynamic, Layers::MOVING);

  playerSettings.mOverrideMassProperties =
      EOverrideMassProperties::CalculateInertia;
  playerSettings.mMassPropertiesOverride.mMass = settings::Player::Mass;
  playerSettings.mLinearDamping = settings::Physics::LinearDamping;
  playerSettings.mGravityFactor = settings::Player::GravityScale;
  playerSettings.mAllowedDOFs =
      EAllowedDOFs::TranslationX | EAllowedDOFs::TranslationY |
      EAllowedDOFs::TranslationZ | EAllowedDOFs::RotationY;

  Body* player = bodyInterface->CreateBody(playerSettings);

  bodyInterface->AddBody(player->GetID(), EActivation::Activate);
  playerEntity.addComponent<JPH::BodyID>(player->GetID());

  playerEntity.addComponent<components::ParticleEmitter>(
      components::ParticleEmitter{
          .spawnRate = settings::Particle::SpawnRate,
          .spawnTimer = 0.0f,
          .particleLifetime = settings::Particle::Lifetime,
          .particleSpeed = settings::Particle::Speed,
          .particleSize = settings::Particle::Size,
          .particleColor = settings::Particle::Color,
          .maxParticles = settings::Particle::MaxParticles,
      });
  //ZETA Door
  /*auto ZETAdoor = scene.createEntity("ZETADoor");
  auto& ZETAdoorTransform = ZETAdoor.addComponent<components::Transform>();
  ZETAdoorTransform.getLocalMut().SetPosition({20, 0, 20}).SetScale({1, 2, 0.1f});
  ZETAdoor.addComponent<components::DoorComponent>(components::DoorComponent{
      .state = components::DoorState::Inactive,
      .hasPower = false,   
      .puzzleSolved = false,
      .isExitDoor = true,
      .PlayerIndex = 0,
      .powerSignalID = 1,
      .solveSignalID = -1,

  });
  ZETAdoor.addComponent<Rendering::Mesh>(cubeMesh);
  ZETAdoor.addComponent<components::Color>(NCL::Maths::Vector4(0.1f, 0.8f, 0.1f, 1.0f));
  ZETAdoor.addComponent<Events::NeedsUpdateTag>();

  BoxShapeSettings ZETAdoorShapeSettings(Vec3(1.0f, 1.0f, 0.1f));
  ShapeSettings::ShapeResult ZETAdoorShapeResult = ZETAdoorShapeSettings.Create();
  ShapeRefC ZETAdoorShape = ZETAdoorShapeResult.Get();

  BodyCreationSettings ZETAdoorSettings(ZETAdoorShape, RVec3(20, 1.0f, 20), Quat::sIdentity(),
                                    EMotionType::Static, Layers::NON_MOVING);
  ZETAdoorSettings.mIsSensor = true;

  Body* ZETAdoorBody = bodyInterface->CreateBody(ZETAdoorSettings);
  bodyInterface->AddBody(ZETAdoorBody->GetID(), EActivation::DontActivate);
  ZETAdoor.addComponent<JPH::BodyID>(ZETAdoorBody->GetID());*/
  SpawnDoors("ZETADoor", {20, 0, 20}, {1, 2, 0.1f}, {0, 0, 0}, true, false, 0,
             1, -1, NCL::Maths::Vector4(0.1f, 0.8f, 0.1f, 1.0f));
  //THETA Door
 /* auto THETAdoor = scene.createEntity("THETADoor");
  auto& THETAdoorTransform = THETAdoor.addComponent<components::Transform>();
  THETAdoorTransform.getLocalMut()
      .SetPosition({-20, 0, 20})
      .SetScale({1, 2, 0.1f});
  THETAdoor.addComponent<components::DoorComponent>(components::DoorComponent{
      .state = components::DoorState::Inactive,
      .hasPower = false,
      .puzzleSolved = false,
      .isExitDoor = true,
      .PlayerIndex = 1,
      .powerSignalID = 2,
      .solveSignalID = -1,

  });
  THETAdoor.addComponent<Rendering::Mesh>(cubeMesh);
  THETAdoor.addComponent<components::Color>(
      NCL::Maths::Vector4(0.1f, 0.8f, 0.1f, 1.0f));
  THETAdoor.addComponent<Events::NeedsUpdateTag>();

  BoxShapeSettings THETAdoorShapeSettings(Vec3(1.0f, 1.0f, 0.1f));
  ShapeSettings::ShapeResult THETAdoorShapeResult =
      THETAdoorShapeSettings.Create();
  ShapeRefC THETAdoorShape = THETAdoorShapeResult.Get();

  BodyCreationSettings THETAdoorSettings(THETAdoorShape, RVec3(-20, 1.0f, 20),
                                    Quat::sIdentity(), EMotionType::Static,
                                    Layers::NON_MOVING);
  THETAdoorSettings.mIsSensor = true;

  Body* THETAdoorBody = bodyInterface->CreateBody(THETAdoorSettings);
  bodyInterface->AddBody(THETAdoorBody->GetID(), EActivation::DontActivate);
  THETAdoor.addComponent<JPH::BodyID>(THETAdoorBody->GetID());*/
  SpawnDoors("THETADoor", {-20, 0, 20}, {1, 2, 0.1f}, {0, 0, 0}, true, false, 1,
             2, -1, NCL::Maths::Vector4(0.1f, 0.8f, 0.1f, 1.0f));
  // Mid Door
 /* auto MIDdoor = scene.createEntity("MIDDoor");
  auto& MIDdoorTransform = MIDdoor.addComponent<components::Transform>();
  MIDdoorTransform.getLocalMut()
      .SetPosition({0, 0, 0})
      .SetScale({1, 2, 0.1f});
  MIDdoor.addComponent<components::DoorComponent>(components::DoorComponent{
      .state = components::DoorState::Inactive,
      .hasPower = false,
      .puzzleSolved = false,
      .isExitDoor = false,
      .isrepeatable = false,
      .PlayerIndex = 1,
      .powerSignalID = 0,
      .solveSignalID = -1,
      .requiredSignals = 2,

  });
  MIDdoor.addComponent<Rendering::Mesh>(cubeMesh);
  MIDdoor.addComponent<components::Color>(
      NCL::Maths::Vector4(0.1f, 0.8f, 0.1f, 1.0f));
  MIDdoor.addComponent<Events::NeedsUpdateTag>();

  BoxShapeSettings MIDdoorShapeSettings(Vec3(1.0f, 1.0f, 0.1f));
  ShapeSettings::ShapeResult MIDdoorShapeResult = MIDdoorShapeSettings.Create();
  ShapeRefC MIDdoorShape = MIDdoorShapeResult.Get();

  BodyCreationSettings MIDdoorSettings(MIDdoorShape, RVec3(0, 1.0f, 0),
                                         Quat::sIdentity(), EMotionType::Static,
                                         Layers::NON_MOVING);
  MIDdoorSettings.mIsSensor = true;

  Body* MIDdoorBody = bodyInterface->CreateBody(MIDdoorSettings);
  bodyInterface->AddBody(MIDdoorBody->GetID(), EActivation::DontActivate);
  MIDdoor.addComponent<JPH::BodyID>(MIDdoorBody->GetID());*/
  SpawnDoors("MIDDoor", {0, 0, 0}, {1, 2, 0.1f}, {0, 0, 0}, false, false, 1, 0,
             -1, NCL::Maths::Vector4(0.1f, 0.8f, 0.1f, 1.0f));
  // Test Pressure Plate
  auto pressurePlateEntity = scene.createEntity("PressurePlate");
  auto& pressurePlateTransform = pressurePlateEntity.addComponent<components::Transform>();
  pressurePlateTransform.getLocalMut().SetPosition({5, 0.1f, -10}).SetScale({3, 0.2f, 3});
  pressurePlateEntity.addComponent<components::PressurePlateComponent>(
      components::PressurePlateComponent{
          .state = components::PressurePlateState::Inactive,
          .signalID = 0,
          .weightThreshold = 1.0f,
          .isRepeatable = true,
          .isPressed = false,
      });
  pressurePlateEntity.addComponent<Rendering::Mesh>(cubeMesh);
  pressurePlateEntity.addComponent<components::Color>(NCL::Maths::Vector4(0.1f, 0.1f, 0.8f, 1.0f));
  pressurePlateEntity.addComponent<Events::NeedsUpdateTag>();

  BoxShapeSettings pressurePlateShapeSettings(Vec3(1.5f, 0.1f, 1.5f));
  ShapeSettings::ShapeResult pressurePlateShapeResult = pressurePlateShapeSettings.Create();
  ShapeRefC pressurePlateShape = pressurePlateShapeResult.Get();

  BodyCreationSettings pressurePlateSettings(pressurePlateShape, RVec3(5, 0.1f, -10), Quat::sIdentity(), EMotionType::Static, Layers::NON_MOVING);
  pressurePlateSettings.mIsSensor = true;

  Body* pressurePlateBody = bodyInterface->CreateBody(pressurePlateSettings);
  bodyInterface->AddBody(pressurePlateBody->GetID(), EActivation::DontActivate);
  pressurePlateEntity.addComponent<JPH::BodyID>(pressurePlateBody->GetID());

  // Test Generator
  auto generatorEntity = scene.createEntity("Generator");
  auto& generatorTransform = generatorEntity.addComponent<components::Transform>();
  generatorTransform
      .getLocalMut()
      .SetPosition({-20, 0.5f, 10})
      .SetScale({2.0f, 2.0f, 2.0f});
  generatorEntity.addComponent<components::GeneratorComponent>(
      components::GeneratorComponent{
          .outputSignalID = 0,
          .state = components::GeneratorState::Inactive,
          .interactRange = 2.0f,
          .isPowered = false
      });
  generatorEntity.addComponent<Rendering::Mesh>(cubeMesh);
  generatorEntity.addComponent<components::Color>(NCL::Maths::Vector4(0.8f, 0.8f, 0.1f, 1.0f));
  generatorEntity.addComponent<Events::NeedsUpdateTag>();
  BoxShapeSettings generatorShapeSettings(Vec3(1.0f, 1.0f, 1.0f));
  ShapeSettings::ShapeResult generatorShapeResult =generatorShapeSettings.Create();
  ShapeRefC generatorShape = generatorShapeResult.Get();

  BodyCreationSettings generatorSettings(generatorShape, RVec3(-20, 0.5f, 10),Quat::sIdentity(), EMotionType::Static,Layers::NON_MOVING);
  generatorSettings.mIsSensor = true;

  Body* generatorBody = bodyInterface->CreateBody(generatorSettings);
  bodyInterface->AddBody(generatorBody->GetID(), EActivation::DontActivate);
  generatorEntity.addComponent<JPH::BodyID>(generatorBody->GetID());
  // Build signal maps for puzzle elements
  if (doorSystem)
    doorSystem->BuildSignalMap();
  if (platformSystem)
    platformSystem->BuildSignalMap();

  //SpawnRandomObjects();
  SpawnRandomObjects();
  SpawnEnemies();
}

void TestGame::SpawnDoors(const std::string& doorName,const Vector3& position,
                          const Vector3& scale, const Vector3& rotation,
                          bool isExit, bool isRepeatable, int playerID, int powerID,
                          int signalNums,Vector4 color) {
  auto doorEntity = scene.createEntity(doorName);
  auto& doorTransform = doorEntity.addComponent<components::Transform>();
  doorTransform.getLocalMut().SetPosition(position).SetScale(scale);
  doorEntity.addComponent<components::DoorComponent>(components::DoorComponent{
      .state = components::DoorState::Inactive,
      .hasPower = false,
      .puzzleSolved = false,
      .isExitDoor = isExit,
      .isrepeatable = isRepeatable,
      .PlayerIndex = playerID,
      .powerSignalID = powerID,
      .solveSignalID = signalNums,
  });
  doorEntity.addComponent<Rendering::Mesh>(cubeMesh);
  doorEntity.addComponent<components::Color>(color);
  doorEntity.addComponent<Events::NeedsUpdateTag>();
  BoxShapeSettings doorShapeSettings(Vec3(0.5f * scale.x, 0.5f * scale.y, 0.05f * scale.z));
  ShapeSettings::ShapeResult doorShapeResult = doorShapeSettings.Create();
  ShapeRefC doorShape = doorShapeResult.Get();
  BodyCreationSettings doorSettings(doorShape, RVec3(position.x, position.y + scale.y * 0.5f, position.z),
                                   Quat::sIdentity(), EMotionType::Static, Layers::NON_MOVING);
  doorSettings.mIsSensor = true;
  Body* doorBody = bodyInterface->CreateBody(doorSettings);
  bodyInterface->AddBody(doorBody->GetID(), EActivation::DontActivate);
  doorEntity.addComponent<JPH::BodyID>(doorBody->GetID());
}

void TestGame::SpawnEnemies() {
  // Initialize enemy system
  enemySystem = std::make_unique<EnemySystem>(scene, *bodyInterface);

  constexpr int NUM_ENEMIES = 3;
  constexpr float FLOOR_HALF = settings::World::FloorHalfX * 0.8f;

  for (int i = 0; i < NUM_ENEMIES; ++i) {
    // Random spawn position
    float x = RandF(-FLOOR_HALF, FLOOR_HALF);
    float z = RandF(-FLOOR_HALF, FLOOR_HALF);
    float y = 1.0f;
    Vector3 spawnPos(x, y, z);

    // Random patrol points around spawn
    Vector3 patrolA(x - RandF(5, 10), y, z - RandF(5, 10));
    Vector3 patrolB(x + RandF(5, 10), y, z + RandF(5, 10));

    // Spawn enemy through the system
    auto enemy = enemySystem->SpawnEnemy(spawnPos, patrolA, patrolB,
                                         playerEntity.getHandle());

    // Add mesh
    enemy.addComponent<Rendering::Mesh>(capsuleMesh);

    // Create physics body
    BodyCreationSettings enemySettings(new CapsuleShape(0.4f, 0.75f),
                                       RVec3(x, y, z), Quat::sIdentity(),
                                       EMotionType::Dynamic, Layers::MOVING);

    enemySettings.mOverrideMassProperties =
        EOverrideMassProperties::CalculateInertia;
    enemySettings.mMassPropertiesOverride.mMass = 50.0f;
    enemySettings.mLinearDamping = settings::Physics::LinearDamping;
    enemySettings.mGravityFactor = 1.0f;
    enemySettings.mAllowedDOFs =
        EAllowedDOFs::TranslationX | EAllowedDOFs::TranslationY |
        EAllowedDOFs::TranslationZ | EAllowedDOFs::RotationY;

    Body* enemyBody = bodyInterface->CreateBody(enemySettings);
    bodyInterface->AddBody(enemyBody->GetID(), EActivation::Activate);
    enemy.addComponent<JPH::BodyID>(enemyBody->GetID());
  }

}

void TestGame::SpawnRandomObjects() {
  constexpr float FLOOR_HALF = settings::World::FloorHalfX;
  constexpr int MAX_PLACE_ATTEMPTS = settings::World::MaxPlaceAttempts;

  struct PlacedAABB {
    float x, z, hx, hz;
  };
  std::vector<PlacedAABB> placed;

  auto overlaps = [&](float x, float z, float hx, float hz) {
    for (auto& p : placed) {
      if (fabsf(x - p.x) < (hx + p.hx) && fabsf(z - p.z) < (hz + p.hz))
        return true;
    }
    return false;
  };

  int numCubes = settings::World::SpawnMinCubes +
                 rand() % settings::World::SpawnMaxExtraCubes;
  int numSpheres = settings::World::SpawnMinSpheres +
                   rand() % settings::World::SpawnMaxExtraSpheres;

  for (int i = 0; i < numCubes; ++i) {
    float size =
        RandF(settings::World::CubeSizeMin, settings::World::CubeSizeMax);
    float halfExt = size * 0.5f;
    float limit = FLOOR_HALF - halfExt;
    float groundY = halfExt;

    float x = 0, z = 0;
    bool found = false;
    for (int attempt = 0; attempt < MAX_PLACE_ATTEMPTS; ++attempt) {
      x = RandF(-limit, limit);
      z = RandF(-limit, limit);
      if (!overlaps(x, z, halfExt, halfExt)) {
        found = true;
        break;
      }
    }
    if (!found)
      continue;

    placed.push_back({x, z, halfExt, halfExt});

    auto e = scene.createEntity("Cube_" + std::to_string(i));
    auto& t = e.addComponent<components::Transform>();
    t.getLocalMut().SetPosition({x, groundY, z}).SetScale({size, size, size});
    e.addComponent<Rendering::Mesh>(cubeMesh);
    e.addComponent<components::Color>(NCL::Maths::Vector4{
        RandF(settings::World::ObjectColorMin, settings::World::ObjectColorMax),
        RandF(settings::World::ObjectColorMin, settings::World::ObjectColorMax),
        RandF(settings::World::ObjectColorMin, settings::World::ObjectColorMax),
        1.0f});

    BoxShapeSettings cubeShapeSettings(
        Vec3(size * 0.5f, size * 0.5f, size * 0.5f));
    cubeShapeSettings.SetEmbedded();

    ShapeSettings::ShapeResult cubeShapeResult = cubeShapeSettings.Create();
    ShapeRefC cubeShape = cubeShapeResult.Get();
    BodyCreationSettings cubeSettings(cubeShape, RVec3(x, groundY, z),
                                      Quat::sIdentity(), EMotionType::Dynamic,
                                      Layers::MOVING);

    cubeSettings.mOverrideMassProperties =
        EOverrideMassProperties::CalculateInertia;
    cubeSettings.mMassPropertiesOverride.mMass = size * size * size;
    cubeSettings.mGravityFactor = settings::World::ObjectGravityScale;
    cubeSettings.mFriction = settings::Physics::ObjectFriction;
    cubeSettings.mRestitution = settings::Physics::Restitution;
    cubeSettings.mLinearDamping = settings::Physics::LinearDamping;

    Body* cube = bodyInterface->CreateBody(cubeSettings);

    bodyInterface->AddBody(cube->GetID(), EActivation::Activate);

    e.addComponent<JPH::BodyID>(cube->GetID());
  }

  for (int i = 0; i < numSpheres; ++i) {
    float radius = RandF(settings::World::SphereRadiusMin,
                         settings::World::SphereRadiusMax);
    float limit = FLOOR_HALF - radius;
    float groundY = radius * 2;

    float x = 0, z = 0;
    bool found = false;
    for (int attempt = 0; attempt < MAX_PLACE_ATTEMPTS; ++attempt) {
      x = RandF(-limit, limit);
      z = RandF(-limit, limit);
      if (!overlaps(x, z, radius, radius)) {
        found = true;
        break;
      }
    }
    if (!found)
      continue;

    placed.push_back({x, z, radius, radius});

    auto e = scene.createEntity("Sphere_" + std::to_string(i));
    auto& t = e.addComponent<components::Transform>();
    t.getLocalMut()
        .SetPosition({x, groundY, z})
        .SetScale({radius, radius, radius});
    e.addComponent<Rendering::Mesh>(sphereMesh);
    e.addComponent<components::Color>(NCL::Maths::Vector4{
        RandF(settings::World::ObjectColorMin, settings::World::ObjectColorMax),
        RandF(settings::World::ObjectColorMin, settings::World::ObjectColorMax),
        RandF(settings::World::ObjectColorMin, settings::World::ObjectColorMax),
        1.0f});

    BodyCreationSettings sphereSettings(new SphereShape(radius),
                                        RVec3(x, groundY, z), Quat::sIdentity(),
                                        EMotionType::Dynamic, Layers::MOVING);

    sphereSettings.mOverrideMassProperties =
        EOverrideMassProperties::CalculateInertia;
    sphereSettings.mMassPropertiesOverride.mMass = radius * radius * radius;
    sphereSettings.mRestitution = settings::Physics::Restitution;
    sphereSettings.mGravityFactor = settings::World::ObjectGravityScale;
    sphereSettings.mFriction = settings::Physics::ObjectFriction;
    sphereSettings.mLinearDamping = settings::Physics::LinearDamping;

    Body* sphere = bodyInterface->CreateBody(sphereSettings);

    bodyInterface->AddBody(sphere->GetID(), EActivation::Activate);

    e.addComponent<JPH::BodyID>(sphere->GetID());
  }
}

void TestGame::HandlePlayerInput(float dt) {
  if (!playerEntity.isValid())
    return;

  JPH::BodyID playerBodyID = playerEntity.getComponents<JPH::BodyID>();

  Vec3 vel = bodyInterface->GetLinearVelocity(playerBodyID);

  float moveX = 0;
  float moveZ = 0;
  bool jump = false;

  // Keyboard input
  const Keyboard* kb = Window::GetKeyboard();
  bool kbActive = false;
  if (kb) {
    if (kb->KeyDown(KeyCodes::W)) {
      moveZ += 1.0f;
      kbActive = true;
    }
    if (kb->KeyDown(KeyCodes::S)) {
      moveZ -= 1.0f;
      kbActive = true;
    }
    if (kb->KeyDown(KeyCodes::A)) {
      moveX -= 1.0f;
      kbActive = true;
    }
    if (kb->KeyDown(KeyCodes::D)) {
      moveX += 1.0f;
      kbActive = true;
    }
    if (kb->KeyPressed(KeyCodes::SPACE)) {
      jump = true;
      kbActive = true;
    }
  }

  // Gamepad input (seamless switch)
  auto gp = PollGamepad();
  if (gp.connected) {
    bool gpActive = (fabsf(gp.leftX) > 0 || fabsf(gp.leftY) > 0 || gp.aButton);
    if (gpActive) {
      activeInput = InputDevice::Gamepad;
    }
    if (kbActive) {
      activeInput = InputDevice::Keyboard;
    }
    if (activeInput == InputDevice::Gamepad) {
      moveX = gp.leftX;
      moveZ = gp.leftY;
      if (gp.aButton)
        jump = true;
    }
  } else {
    activeInput = InputDevice::Keyboard;
  }

  // Normalize diagonal movement
  float len = sqrtf(moveX * moveX + moveZ * moveZ);
  if (len > 1.0f) {
    moveX /= len;
    moveZ /= len;
  }

  // Apply movement — set velocity directly (like jump)
  Vec3 currentVel = bodyInterface->GetLinearVelocity(playerBodyID);
  Vec3 newVel = moveX * Vec3::sAxisX() * settings::Player::MoveSpeed +
                Vec3::sAxisY() * currentVel.GetY() +
                moveZ * Vec3::sAxisZ() * settings::Player::MoveSpeed;

  bodyInterface->SetLinearVelocity(playerBodyID, newVel);

  bool grounded = fabsf(currentVel.GetY()) < 0.01f;

  // Jump
  if (jump && grounded) {
    bodyInterface->AddImpulse(playerBodyID,
                              Vec3::sAxisY() * settings::Player::JumpForce);
  }
}

void TestGame::UpdateParticles(float dt) {
  if (!playerEntity.isValid())
    return;
  if (!playerEntity.hasAllComponents<components::ParticleEmitter>())
    return;

  auto& emitter = playerEntity.getComponents<components::ParticleEmitter>();
  auto playerPos = playerEntity.getComponents<components::Transform>()
                       .getLocal()
                       .GetPosition();

  JPH::BodyID playerBodyID = playerEntity.getComponents<JPH::BodyID>();
  Vec3 vel = bodyInterface->GetLinearVelocity(playerBodyID);
  bool moving = (fabsf(vel.GetX()) > settings::Particle::MovingThreshold ||
                 fabsf(vel.GetZ()) > settings::Particle::MovingThreshold);

  // Spawn particles when moving
  if (moving) {
    emitter.spawnTimer += dt;
    float interval = 1.0f / emitter.spawnRate;
    while (emitter.spawnTimer >= interval &&
           static_cast<int>(particles.size()) < emitter.maxParticles) {
      emitter.spawnTimer -= interval;

      auto particle = scene.createEntity("Particle");
      Vector3 spawnPos = playerPos;
      spawnPos.x += RandF(-settings::Particle::SpawnOffsetXZ,
                          settings::Particle::SpawnOffsetXZ);
      spawnPos.y += RandF(settings::Particle::SpawnOffsetYMin,
                          settings::Particle::SpawnOffsetYMax);
      spawnPos.z += RandF(-settings::Particle::SpawnOffsetXZ,
                          settings::Particle::SpawnOffsetXZ);

      auto& particleTransform = particle.addComponent<components::Transform>();
      particleTransform.getLocalMut().SetPosition(spawnPos).SetScale(
          {emitter.particleSize, emitter.particleSize, emitter.particleSize});

      particle.addComponent<Rendering::Mesh>(cubeMesh);

      float alpha = RandF(0.5f, 1.0f);
      particle.addComponent<components::Color>(
          NCL::Maths::Vector4{emitter.particleColor.x, emitter.particleColor.y,
                              emitter.particleColor.z, alpha});

      JPH::BodyCreationSettings particleSettings(
          new BoxShape(Vec3(emitter.particleSize * 0.5f,
                            emitter.particleSize * 0.5f,
                            emitter.particleSize * 0.5f)),
          RVec3(spawnPos.x, spawnPos.y, spawnPos.z), Quat::sIdentity(),
          EMotionType::Dynamic, Layers::MOVING);

      particleSettings.mOverrideMassProperties =
          EOverrideMassProperties::CalculateInertia;
      particleSettings.mMassPropertiesOverride.mMass = 0.01f;
      particleSettings.mGravityFactor = settings::Particle::GravityScale;

      JPH::Body* particleBody = bodyInterface->CreateBody(particleSettings);
      bodyInterface->AddBody(particleBody->GetID(), EActivation::Activate);

      Vector3 pVel{
          RandF(-settings::Particle::VelXZRange,
                settings::Particle::VelXZRange) *
              emitter.particleSpeed,
          RandF(settings::Particle::VelYMin, settings::Particle::VelYMax) *
              emitter.particleSpeed,
          RandF(-settings::Particle::VelXZRange,
                settings::Particle::VelXZRange) *
              emitter.particleSpeed};

      bodyInterface->SetLinearVelocity(particleBody->GetID(),
                                       JPH::Vec3(pVel.x, pVel.y, pVel.z));

      particle.addComponent<JPH::BodyID>(particleBody->GetID());

      particles.push_back(ParticleInfo{
          .handle = particle.getHandle(),
          .bodyID = particleBody->GetID(),
          .lifetime = 0.0f,
          .maxLifetime = emitter.particleLifetime,
      });
    }
  } else {
    emitter.spawnTimer = 0;
  }

  // Update existing particles
  auto& ecs = scene.getEcs();
  for (int i = static_cast<int>(particles.size()) - 1; i >= 0; --i) {
    auto& p = particles[i];
    p.lifetime += dt;

    if (p.lifetime >= p.maxLifetime || !ecs.valid(p.handle)) {
      if (ecs.valid(p.handle)) {
        ecs.destroy(p.handle);
      }
      particles.erase(particles.begin() + i);
      continue;
    }

    auto& t = ecs.get<components::Transform>(p.handle);
    auto pos = t.getLocal().GetPosition();

    float lifeRatio = p.lifetime / p.maxLifetime;
    float scale = settings::Particle::Size *
                  (1.0f - lifeRatio * settings::Particle::ShrinkFactor);
    t.getLocalMut().SetPosition(pos).SetScale({scale, scale, scale});

    if (ecs.all_of<components::Color>(p.handle)) {
      auto& col = ecs.get<components::Color>(p.handle);
      col.color.w = (1.0f - lifeRatio);
    }
  }
}

void TestGame::UpdateCamera(float dt) {
  if (!playerEntity.isValid() || !cameraEntity.isValid())
    return;

  auto playerPos = playerEntity.getComponents<components::Transform>()
                       .getLocal()
                       .GetPosition();

  Vector3 camOffset{settings::World::CameraOffsetX,
                    settings::World::CameraOffsetY,
                    settings::World::CameraOffsetZ};
  Vector3 targetCamPos = playerPos + camOffset;

  auto& camTransform = cameraEntity.getComponents<components::Transform>();
  auto currentPos = camTransform.getLocal().GetPosition();

  float smoothSpeed = settings::World::CameraSmoothSpeed * dt;
  Vector3 newPos{
      currentPos.x + (targetCamPos.x - currentPos.x) * smoothSpeed,
      currentPos.y + (targetCamPos.y - currentPos.y) * smoothSpeed,
      currentPos.z + (targetCamPos.z - currentPos.z) * smoothSpeed,
  };

  camTransform.getLocalMut().SetPosition(newPos).SetOrientation(
      Quaternion::AxisAngleToQuaterion(Vector3(1, 0, 0),
                                       settings::World::CameraFollowPitch));
}

void TestGame::UpdateGame(float dt) {
  HandlePlayerInput(dt);
  UpdateParticles(dt);
  if (enemySystem) {
    enemySystem->UpdateEnemies(dt);
  }
  UpdateCamera(dt);


  Debug::DrawLine(Vector3(0, 0, 0), Vector3(0, 20, 0), Debug::RED);
  //Puzzle Systems
  if (buttonSystem) {
    buttonSystem->Update(dt);
  }
  if (generatorSystem) {
    generatorSystem->Update(dt);
  }
  if (pressurePlateSystem) {
    pressurePlateSystem->Update(dt);
  }
  if (platformSystem) {
    platformSystem->Update(dt);
  }
  if (doorSystem) {
    doorSystem->Update(dt);
  }

  // HUD
  const char* inputStr =
      (activeInput == InputDevice::Gamepad) ? "Gamepad" : "Keyboard";
  Debug::Print(std::string("Input: ") + inputStr, Vector2(5, 5), Debug::WHITE);
  Debug::Print("WASD: Move | Space: Jump | Gamepad: LStick+A", Vector2(5, 10),
               Debug::WHITE);

  if (playerEntity.isValid()) {
    auto pos = playerEntity.getComponents<components::Transform>()
                   .getLocal()
                   .GetPosition();
    char buf[128];
    snprintf(buf, sizeof(buf), "Player: %.1f, %.1f, %.1f", pos.x, pos.y, pos.z);
    Debug::Print(buf, Vector2(5, 15), Debug::YELLOW);
  }

  constexpr float fixedTimestep = 1.0f / 60.0f;

  const int cCollisionSteps = 1;
  static float accumulator = 0.0f;
  accumulator += dt;

  while (accumulator >= fixedTimestep) {
    physics.Update(dt, cCollisionSteps, &tempAllocator, &jobSystem);
    accumulator -= fixedTimestep;
  }

  SyncPhysicsToTransforms();
}
// == Spawn Wall ===============================================================

void TestGame::SpawnWall(const Vector3& startPos, const Vector3& endPos,
                         float height, float thickness) {
  Vector3 wallDir = endPos - startPos;
  float wallLength = Maths::Vector::Length(wallDir);
  wallDir /= wallLength;

  Vector3 wallCenter = startPos + wallDir * (wallLength * 0.5f);

  Vector3 defaultAxis = {1, 0, 0};
  float dot = Maths::Vector::Dot(defaultAxis, wallDir);
  dot = std::clamp(dot, -1.0f, 1.0f);

  Vector3 axis = Maths::Vector::Cross(defaultAxis, wallDir);

  Quaternion orientation;

  if (Maths::Vector::Length(axis) < 0.001f) {
    orientation = (dot > 0.0f)
                      ? Quaternion()
                      : Quaternion::AxisAngleToQuaterion({0, 1, 0}, 180.0f);
  } else {
    axis = Maths::Vector::Normalise(axis);
    float angleRad = std::acos(dot);
    float angleDeg = angleRad * (180.0f / PI);
    orientation = Quaternion::AxisAngleToQuaterion(axis, angleDeg);
  }

  auto e = scene.createEntity("Wall");
  auto& t = e.addComponent<components::Transform>();
  t.getLocalMut()
      .SetPosition(wallCenter)
      .SetOrientation(orientation)
      .SetScale({wallLength, height, thickness});
  e.addComponent<Rendering::Mesh>(cubeMesh);
  e.addComponent<components::Color>(Vector4(0.75f, 0.55f, 0.55f, 1.0f));

  BoxShapeSettings wallShapeSettings(
      Vec3(wallLength * 0.5f, height * 0.5f, thickness * 0.5f));
  wallShapeSettings.SetEmbedded();
  ShapeSettings::ShapeResult wallShapeResult = wallShapeSettings.Create();

  JPH::Quat jphRot(orientation.x, orientation.y, orientation.z, orientation.w);

  BodyCreationSettings wallSettings(
      wallShapeResult.Get(), RVec3(wallCenter.x, wallCenter.y, wallCenter.z),
      jphRot, EMotionType::Static, Layers::NON_MOVING);

  Body* wall = bodyInterface->CreateBody(wallSettings);

  bodyInterface->AddBody(wall->GetID(), EActivation::DontActivate);

  e.addComponent<JPH::BodyID>(wall->GetID());
}

// Levels Initialization
void TestGame::InitLevel_1() {
  scene.clear();
  particles.clear();
  physics.SetGravity(Vec3(0, settings::Physics::Gravity, 0));

  bodyInterface = &physics.GetBodyInterface();

  // Camera
  cameraEntity = scene.createEntity("Camera");
  auto& camTransform = cameraEntity.addComponent<components::Transform>();
  camTransform.getLocalMut()
      .SetPosition({settings::World::CameraStartX,
                    settings::World::CameraStartY,
                    settings::World::CameraStartZ})
      .SetOrientation(Quaternion::AxisAngleToQuaterion(
          Vector3(1, 0, 0), settings::World::CameraStartPitch));
  auto& camComp = cameraEntity.addComponent<components::PerspectiveCameraZO>(
      components::PerspectiveCamera::Params{
          .fov = settings::World::CameraFov,
          .aspect = Window::GetWindow()->GetScreenAspect(),
      });
  camComp.setSkybox(skybox);

  // Directional light (sun)
  auto lightEntity = scene.createEntity("DirectionalLight");
  lightEntity.addComponent<components::DirectionalLight>(
      components::DirectionalLight{
          .direction = settings::World::LightDirection,
          .color = settings::World::LightColor,
          .intensity = settings::World::LightIntensity,
      });

  // White ground plane
  auto floorEntity = scene.createEntity("Floor");
  auto& floorTransform = floorEntity.addComponent<components::Transform>();
  floorTransform.getLocalMut()
      .SetPosition({0, settings::World::FloorPosY, 0})
      .SetScale({settings::World::FloorScaleX, settings::World::FloorScaleY,
                 settings::World::FloorScaleZ});
  floorEntity.addComponent<Rendering::Mesh>(cubeMesh);
  floorEntity.addComponent<components::Color>(settings::World::FloorColor);

  BoxShapeSettings floorShapeSettings(Vec3(
      settings::World::FloorScaleX * 0.5f, settings::World::FloorScaleY * 0.5f,
      settings::World::FloorScaleZ * 0.5f));
  floorShapeSettings.SetEmbedded();

  ShapeSettings::ShapeResult floorShapeResult = floorShapeSettings.Create();
  ShapeRefC floorShape = floorShapeResult.Get();

  BodyCreationSettings floorSettings(
      floorShape, RVec3(0, settings::World::FloorPosY, 0), Quat::sIdentity(),
      EMotionType::Static, Layers::NON_MOVING);

  Body* floor = bodyInterface->CreateBody(floorSettings);

  bodyInterface->AddBody(floor->GetID(), EActivation::DontActivate);

  floorEntity.addComponent<JPH::BodyID>(floor->GetID());

  // West Walls
  SpawnWall({-settings::World::FloorHalfX, 0, settings::World::FloorHalfZ},
            {-settings::World::FloorHalfX, 0, -settings::World::FloorHalfZ},
            10.0f, 0.5f);
  // East Walls
  SpawnWall({settings::World::FloorHalfX, 0, settings::World::FloorHalfZ},
            {settings::World::FloorHalfX, 0, -settings::World::FloorHalfZ},
            10.0f, 0.5f);
  // South Walls
  SpawnWall({-settings::World::FloorHalfX, 0, -settings::World::FloorHalfZ},
            {settings::World::FloorHalfX, 0, -settings::World::FloorHalfZ},
            10.0f, 0.5f);
  // North Walls
  SpawnWall({-settings::World::FloorHalfX, 0, settings::World::FloorHalfZ},
            {settings::World::FloorHalfX, 0, settings::World::FloorHalfZ},
            10.0f, 0.5f);
  // North Middle Walls
  SpawnWall({0, 0, settings::World::FloorHalfZ}, {0, 0, 2}, 10.0f, 0.5f);
  // South Middle Walls
  SpawnWall({0, 0, -settings::World::FloorHalfZ}, {0, 0, -2}, 10.0f, 0.5f);
  // Player capsule
  playerEntity = scene.createEntity("Player");
  auto& pTransform = playerEntity.addComponent<components::Transform>();
  pTransform.getLocalMut()
      .SetPosition({20, settings::Player::GroundY, -20})
      .SetScale({settings::Player::ScaleX, settings::Player::ScaleY,
                 settings::Player::ScaleZ});
  playerEntity.addComponent<Rendering::Mesh>(capsuleMesh);
  playerEntity.addComponent<components::Color>(settings::Player::Color);
  playerEntity.addComponent<components::PlayerTag>();

  BodyCreationSettings playerSettings(
      new CapsuleShape(0.5f, 1.0f), RVec3(20, settings::Player::GroundY, -20),
      Quat::sIdentity(), EMotionType::Dynamic, Layers::MOVING);

  playerSettings.mOverrideMassProperties =
      EOverrideMassProperties::CalculateInertia;
  playerSettings.mMassPropertiesOverride.mMass = settings::Player::Mass;
  playerSettings.mLinearDamping = settings::Physics::LinearDamping;
  playerSettings.mGravityFactor = settings::Player::GravityScale;
  playerSettings.mAllowedDOFs =
      EAllowedDOFs::TranslationX | EAllowedDOFs::TranslationY |
      EAllowedDOFs::TranslationZ | EAllowedDOFs::RotationY;

  Body* player = bodyInterface->CreateBody(playerSettings);

  bodyInterface->AddBody(player->GetID(), EActivation::Activate);
  playerEntity.addComponent<JPH::BodyID>(player->GetID());

  playerEntity.addComponent<components::ParticleEmitter>(
      components::ParticleEmitter{
          .spawnRate = settings::Particle::SpawnRate,
          .spawnTimer = 0.0f,
          .particleLifetime = settings::Particle::Lifetime,
          .particleSpeed = settings::Particle::Speed,
          .particleSize = settings::Particle::Size,
          .particleColor = settings::Particle::Color,
          .maxParticles = settings::Particle::MaxParticles,
      });
  // ZETA Door
  auto ZETAdoor = scene.createEntity("ZETADoor");
  auto& ZETAdoorTransform = ZETAdoor.addComponent<components::Transform>();
  ZETAdoorTransform.getLocalMut()
      .SetPosition({20, 0, 20})
      .SetScale({1, 2, 0.1f});
  ZETAdoor.addComponent<components::DoorComponent>(components::DoorComponent{
      .state = components::DoorState::Inactive,
      .hasPower = false,
      .puzzleSolved = false,
      .isExitDoor = true,
      .PlayerIndex = 0,
      .powerSignalID = 1,
      .solveSignalID = -1,

  });
  ZETAdoor.addComponent<Rendering::Mesh>(cubeMesh);
  ZETAdoor.addComponent<components::Color>(
      NCL::Maths::Vector4(0.1f, 0.8f, 0.1f, 1.0f));
  ZETAdoor.addComponent<Events::NeedsUpdateTag>();

  BoxShapeSettings ZETAdoorShapeSettings(Vec3(1.0f, 1.0f, 0.1f));
  ShapeSettings::ShapeResult ZETAdoorShapeResult =
      ZETAdoorShapeSettings.Create();
  ShapeRefC ZETAdoorShape = ZETAdoorShapeResult.Get();

  BodyCreationSettings ZETAdoorSettings(ZETAdoorShape, RVec3(20, 1.0f, 20),
                                        Quat::sIdentity(), EMotionType::Static,
                                        Layers::NON_MOVING);
  ZETAdoorSettings.mIsSensor = true;

  Body* ZETAdoorBody = bodyInterface->CreateBody(ZETAdoorSettings);
  bodyInterface->AddBody(ZETAdoorBody->GetID(), EActivation::DontActivate);
  ZETAdoor.addComponent<JPH::BodyID>(ZETAdoorBody->GetID());
  // THETA Door
  auto THETAdoor = scene.createEntity("THETADoor");
  auto& THETAdoorTransform = THETAdoor.addComponent<components::Transform>();
  THETAdoorTransform.getLocalMut()
      .SetPosition({-20, 0, 20})
      .SetScale({1, 2, 0.1f});
  THETAdoor.addComponent<components::DoorComponent>(components::DoorComponent{
      .state = components::DoorState::Inactive,
      .hasPower = false,
      .puzzleSolved = false,
      .isExitDoor = true,
      .PlayerIndex = 1,
      .powerSignalID = 2,
      .solveSignalID = -1,

  });
  THETAdoor.addComponent<Rendering::Mesh>(cubeMesh);
  THETAdoor.addComponent<components::Color>(
      NCL::Maths::Vector4(0.1f, 0.8f, 0.1f, 1.0f));
  THETAdoor.addComponent<Events::NeedsUpdateTag>();

  BoxShapeSettings THETAdoorShapeSettings(Vec3(1.0f, 1.0f, 0.1f));
  ShapeSettings::ShapeResult THETAdoorShapeResult =
      THETAdoorShapeSettings.Create();
  ShapeRefC THETAdoorShape = THETAdoorShapeResult.Get();

  BodyCreationSettings THETAdoorSettings(THETAdoorShape, RVec3(-20, 1.0f, 20),
                                         Quat::sIdentity(), EMotionType::Static,
                                         Layers::NON_MOVING);
  THETAdoorSettings.mIsSensor = true;

  Body* THETAdoorBody = bodyInterface->CreateBody(THETAdoorSettings);
  bodyInterface->AddBody(THETAdoorBody->GetID(), EActivation::DontActivate);
  THETAdoor.addComponent<JPH::BodyID>(THETAdoorBody->GetID());

  // Mid Door
  auto MIDdoor = scene.createEntity("MIDDoor");
  auto& MIDdoorTransform = MIDdoor.addComponent<components::Transform>();
  MIDdoorTransform.getLocalMut().SetPosition({0, 0, 0}).SetScale({1, 2, 0.1f});
  MIDdoor.addComponent<components::DoorComponent>(components::DoorComponent{
      .state = components::DoorState::Inactive,
      .hasPower = false,
      .puzzleSolved = false,
      .isExitDoor = false,
      .isrepeatable = false,
      .PlayerIndex = 1,
      .powerSignalID = 0,
      .solveSignalID = -1,
      .requiredSignals = 2,

  });
  MIDdoor.addComponent<Rendering::Mesh>(cubeMesh);
  MIDdoor.addComponent<components::Color>(
      NCL::Maths::Vector4(0.1f, 0.8f, 0.1f, 1.0f));
  MIDdoor.addComponent<Events::NeedsUpdateTag>();

  BoxShapeSettings MIDdoorShapeSettings(Vec3(1.0f, 1.0f, 0.1f));
  ShapeSettings::ShapeResult MIDdoorShapeResult = MIDdoorShapeSettings.Create();
  ShapeRefC MIDdoorShape = MIDdoorShapeResult.Get();

  BodyCreationSettings MIDdoorSettings(MIDdoorShape, RVec3(0, 1.0f, 0),
                                       Quat::sIdentity(), EMotionType::Static,
                                       Layers::NON_MOVING);
  MIDdoorSettings.mIsSensor = true;

  Body* MIDdoorBody = bodyInterface->CreateBody(MIDdoorSettings);
  bodyInterface->AddBody(MIDdoorBody->GetID(), EActivation::DontActivate);
  MIDdoor.addComponent<JPH::BodyID>(MIDdoorBody->GetID());

  // Test Pressure Plate
  auto pressurePlateEntity = scene.createEntity("PressurePlate");
  auto& pressurePlateTransform =
      pressurePlateEntity.addComponent<components::Transform>();
  pressurePlateTransform.getLocalMut()
      .SetPosition({5, 0.1f, -10})
      .SetScale({3, 0.2f, 3});
  pressurePlateEntity.addComponent<components::PressurePlateComponent>(
      components::PressurePlateComponent{
          .state = components::PressurePlateState::Inactive,
          .signalID = 0,
          .weightThreshold = 1.0f,
          .isRepeatable = true,
          .isPressed = false,
      });
  pressurePlateEntity.addComponent<Rendering::Mesh>(cubeMesh);
  pressurePlateEntity.addComponent<components::Color>(
      NCL::Maths::Vector4(0.1f, 0.1f, 0.8f, 1.0f));
  pressurePlateEntity.addComponent<Events::NeedsUpdateTag>();

  BoxShapeSettings pressurePlateShapeSettings(Vec3(1.5f, 0.1f, 1.5f));
  ShapeSettings::ShapeResult pressurePlateShapeResult =
      pressurePlateShapeSettings.Create();
  ShapeRefC pressurePlateShape = pressurePlateShapeResult.Get();

  BodyCreationSettings pressurePlateSettings(
      pressurePlateShape, RVec3(5, 0.1f, -10), Quat::sIdentity(),
      EMotionType::Static, Layers::NON_MOVING);
  pressurePlateSettings.mIsSensor = true;

  Body* pressurePlateBody = bodyInterface->CreateBody(pressurePlateSettings);
  bodyInterface->AddBody(pressurePlateBody->GetID(), EActivation::DontActivate);
  pressurePlateEntity.addComponent<JPH::BodyID>(pressurePlateBody->GetID());

  // Test Generator
  auto generatorEntity = scene.createEntity("Generator");
  auto& generatorTransform =
      generatorEntity.addComponent<components::Transform>();
  generatorTransform.getLocalMut()
      .SetPosition({-20, 0.5f, 10})
      .SetScale({2.0f, 2.0f, 2.0f});
  generatorEntity.addComponent<components::GeneratorComponent>(
      components::GeneratorComponent{.outputSignalID = 0,
                                     .state =
                                         components::GeneratorState::Inactive,
                                     .interactRange = 2.0f,
                                     .isPowered = false});
  generatorEntity.addComponent<Rendering::Mesh>(cubeMesh);
  generatorEntity.addComponent<components::Color>(
      NCL::Maths::Vector4(0.8f, 0.8f, 0.1f, 1.0f));
  generatorEntity.addComponent<Events::NeedsUpdateTag>();
  BoxShapeSettings generatorShapeSettings(Vec3(1.0f, 1.0f, 1.0f));
  ShapeSettings::ShapeResult generatorShapeResult =
      generatorShapeSettings.Create();
  ShapeRefC generatorShape = generatorShapeResult.Get();

  BodyCreationSettings generatorSettings(generatorShape, RVec3(-20, 0.5f, 10),
                                         Quat::sIdentity(), EMotionType::Static,
                                         Layers::NON_MOVING);
  generatorSettings.mIsSensor = true;

  Body* generatorBody = bodyInterface->CreateBody(generatorSettings);
  bodyInterface->AddBody(generatorBody->GetID(), EActivation::DontActivate);
  generatorEntity.addComponent<JPH::BodyID>(generatorBody->GetID());
  // Build signal maps for puzzle elements
  if (doorSystem)
    doorSystem->BuildSignalMap();
  if (platformSystem)
    platformSystem->BuildSignalMap();

  // SpawnRandomObjects();
  SpawnRandomObjects();
  SpawnEnemies();
}