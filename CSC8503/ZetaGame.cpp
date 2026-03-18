#include "ZetaGame.h"
#include "PlayerCharacter.h"
#include "ScoreHUD.h"
#include "ThetaCharacter.h"
#include "ZetaCharacter.h"

#include "components/camera.hpp"
#include "components/color.hpp"
#include "components/lights.hpp"
#include "components/player.hpp"
#include "components/transform.hpp"
#include "components/networkObj.hpp"

#include "settings/InputSettings.hpp"
#include "settings/ParticleSettings.hpp"
#include "settings/PhysicsSettings.hpp"
#include "settings/PlayerSettings.hpp"
#include "settings/WorldSettings.hpp"
#include "settings/ZetaSettings.hpp"

#include "Debug.h"
#include "Window.h"

#include <cmath>
#include <cstdlib>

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
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>

#include "PhysicsSetup.h"

JPH_SUPPRESS_WARNINGS

using namespace JPH;
using namespace JPH::literals;
using namespace components;
using namespace NCL;
using namespace CSC8503;

namespace {
float RandF(float lo, float hi) {
  return lo + static_cast<float>(rand()) /
                  (static_cast<float>(RAND_MAX / (hi - lo)));
}
} // namespace

// == Construction / Destruction ===============================================

ZetaGame::ZetaGame(NCL::Scene &scene, GameTechRendererInterface &inRenderer,
                   PhysicsSystem &inPhysics, MainMenu &menuRef)
    : scene(scene), renderer(inRenderer), physics(inPhysics), menu(menuRef) {
  srand(static_cast<unsigned>(time(nullptr)));
  this->mode = menuRef.GetNetworkRole(); // Initialize mode from
  this->characterChoice = menuRef.GetCharacterChoice();
  this->playerName = menuRef.GetPlayerName();
  const char* characterName = (characterChoice == CharacterChoice::Theta)
                                  ? "Theta"
                                  : "Zeta";
  ScoreHUD::Reset();
  ScoreHUD::SetPlayerInfo(playerName, characterName);
  ScoreHUD::BeginLevel("Adventure");
  InitialiseAssets();

    if (mode == NetworkRole::Host) {
        netcode = new NetCodeSession(scene,true,inPhysics);
        netcode->SetPlayerCharacters(zeta.get(), theta.get());
        zeta->SetNetcode(netcode);
        netcode->SetPort(menu.GetHostPort());
        netcode->SetupNetworking();
    }
    else if (mode == NetworkRole::Client) {
        netcode = new NetCodeSession(scene, false, inPhysics);

    netcode->SetPort(menu.GetHostPort());
    netcode->SetHostIP(menu.GetHostIP());

        netcode->SetSpawnCallback([this, &scene](const SpawnPacket& sp) {
            auto& registry = scene.getEcs();
            auto view = registry.view<components::NetworkObj>();
            for (auto enttEntity : view) {
                auto& netObj = registry.get<components::NetworkObj>(enttEntity);
                if (netObj.networkID == sp.networkID) {
                    ecs::Entity entity(enttEntity, registry);
                    if (!entity.hasAllComponents<Rendering::Mesh>()) {
                        switch (sp.meshType) {
                            case MeshType::Sphere:
                                entity.addComponent<Rendering::Mesh>(sphereMesh);
                                break;
                            case MeshType::Capsule:
                                entity.addComponent<Rendering::Mesh>(capsuleMesh);
                                break;
                            case MeshType::Theta:
                                entity.addComponent<Rendering::Mesh>(capsuleMesh);
                                break;
                            case MeshType::Zeta:
                                entity.addComponent<Rendering::Mesh>(capsuleMesh);
                                break;
                            case MeshType::Cube:
                                entity.addComponent<Rendering::Mesh>(cubeMesh);
                                break;
                        }
                    }
                    break;
                }
            }
        });

        netcode->SetEntityCreatedCallback([this, &scene](ecs::Entity& entity, const EntityData& data) {
            std::string entityName(data.entityName, data.nameLength);

            switch (data.meshType) {
                case MeshType::Sphere:
                    entity.addComponent<Rendering::Mesh>(sphereMesh);
                    break;
                case MeshType::Capsule:
                    entity.addComponent<Rendering::Mesh>(capsuleMesh);
                    break;
                case MeshType::Theta:
                    entity.addComponent<Rendering::Mesh>(capsuleMesh); // TODO: replace with theta's mesh
                    break;
                case MeshType::Zeta:
                    entity.addComponent<Rendering::Mesh>(capsuleMesh); // TODO: replace with zeta's mesh
                    break;
                case MeshType::Cube:
                    entity.addComponent<Rendering::Mesh>(cubeMesh);
                    break;
            }

      JPH::EMotionType motionType =
          data.isStatic ? JPH::EMotionType::Static : JPH::EMotionType::Dynamic;
      JPH::ObjectLayer layer = data.isStatic ? 0 : 1;

            JPH::Ref<JPH::Shape> shape;
            if (data.meshType == MeshType::Sphere) {
                float radius = data.scale.x;
                shape = new JPH::SphereShape(radius);
            }
            else if (data.meshType == MeshType::Capsule || data.meshType == MeshType::Zeta || data.meshType == MeshType::Theta) {
                shape = new JPH::CapsuleShape(0.5f, 1.0f);
            }
            else if (data.meshType == MeshType::Cube){
                shape = new JPH::BoxShape(JPH::Vec3(data.scale.x * 0.5f, data.scale.y * 0.5f, data.scale.z * 0.5f));
            }
            else {
                shape = new JPH::BoxShape(JPH::Vec3(0.5f, 0.5f, 0.5f));
            }

      JPH::Quat jRot(data.orientation.x, data.orientation.y, data.orientation.z,
                     data.orientation.w);

      JPH::BodyCreationSettings bodySettings(
          shape, JPH::RVec3(data.position.x, data.position.y, data.position.z),
          jRot, motionType, layer);

      if (!data.isStatic) {
        bodySettings.mOverrideMassProperties =
            JPH::EOverrideMassProperties::CalculateInertia;
        bodySettings.mMassPropertiesOverride.mMass = 1.0f;
      }

      JPH::Body *body = bodyInterface->CreateBody(bodySettings);

      if (body) {
        JPH::EActivation activation = data.isStatic
                                          ? JPH::EActivation::DontActivate
                                          : JPH::EActivation::Activate;
        bodyInterface->AddBody(body->GetID(), activation);
        entity.addComponent<JPH::BodyID>(body->GetID());
      }

      if (entityName.find("PressurePlate") != std::string::npos) {
        entity.addComponent<PressurePlate>(PressurePlate{
            .requiredMass = settings::Theta::PressurePlateRequiredMass,
            .isActivated = false});
      } else if (entityName.find("Generator") != std::string::npos) {
        entity.addComponent<Generator>(Generator{.isOn = false});
      } else if (entityName.find("WaterEnemy") != std::string::npos) {
        entity.addComponent<EnemyTag>(EnemyTag{
            .element = ElementType::Water, .health = 50.0f, .alive = true});
      } else if (entityName.find("RockEnemy") != std::string::npos) {
        entity.addComponent<EnemyTag>(EnemyTag{
            .element = ElementType::Rock, .health = 80.0f, .alive = true});
      } else if (entityName == "Zeta") {
        entity.addComponent<components::PointLight>(settings::Zeta::Color,
                                                    10.0f, 10.0f);
      }
    });

    networkValid = netcode->SetupNetworking();
    if (!networkValid) {
      std::cout
          << "ZetaGame: Failed to connect to server. Cannot start game.\n";
      return;
    } else if (mode == NetworkRole::Client) {
      netcode = new NetCodeSession(scene, false, inPhysics);

      netcode->SetPort(menu.GetHostPort());
      netcode->SetHostIP(menu.GetHostIP());

      netcode->SetEntityCreatedCallback([this](ecs::Entity &entity,
                                               const EntityData &data) {
        std::string entityName(data.entityName, data.nameLength);

        switch (data.meshType) {
        case MeshType::Sphere:
          entity.addComponent<Rendering::Mesh>(sphereMesh);
          break;
        case MeshType::Capsule:
          entity.addComponent<Rendering::Mesh>(capsuleMesh);
          break;
        default:
          entity.addComponent<Rendering::Mesh>(cubeMesh);
          break;
        }

        JPH::EMotionType motionType = data.isStatic ? JPH::EMotionType::Static
                                                    : JPH::EMotionType::Dynamic;
        JPH::ObjectLayer layer = data.isStatic ? 0 : 1;

        JPH::Ref<JPH::Shape> shape;
        if (data.meshType == MeshType::Sphere) {
          float radius = data.scale.x;
          shape = new JPH::SphereShape(radius);
        } else if (data.meshType == MeshType::Capsule) {
          shape = new JPH::CapsuleShape(0.5f, 1.0f);
        } else if (data.meshType == MeshType::Cube) {
          shape = new JPH::BoxShape(JPH::Vec3(
              data.scale.x * 0.5f, data.scale.y * 0.5f, data.scale.z * 0.5f));
        } else {
          shape = new JPH::BoxShape(JPH::Vec3(0.5f, 0.5f, 0.5f));
        }

        JPH::Quat jRot(data.orientation.x, data.orientation.y,
                       data.orientation.z, data.orientation.w);

        JPH::BodyCreationSettings bodySettings(
            shape,
            JPH::RVec3(data.position.x, data.position.y, data.position.z), jRot,
            motionType, layer);

        if (!data.isStatic) {
          bodySettings.mOverrideMassProperties =
              JPH::EOverrideMassProperties::CalculateInertia;
          bodySettings.mMassPropertiesOverride.mMass = 1.0f;
        }

        JPH::Body *body = bodyInterface->CreateBody(bodySettings);

        if (body) {
          JPH::EActivation activation = data.isStatic
                                            ? JPH::EActivation::DontActivate
                                            : JPH::EActivation::Activate;
          bodyInterface->AddBody(body->GetID(), activation);
          entity.addComponent<JPH::BodyID>(body->GetID());
        }

        if (entityName.find("PressurePlate") != std::string::npos) {
          entity.addComponent<PressurePlate>(PressurePlate{
              .requiredMass = settings::Theta::PressurePlateRequiredMass,
              .isActivated = false});
        } else if (entityName.find("Generator") != std::string::npos) {
          entity.addComponent<Generator>(Generator{.isOn = false});
        } else if (entityName.find("WaterEnemy") != std::string::npos) {
          entity.addComponent<EnemyTag>(EnemyTag{
              .element = ElementType::Water, .health = 50.0f, .alive = true});
        } else if (entityName.find("RockEnemy") != std::string::npos) {
          entity.addComponent<EnemyTag>(EnemyTag{
              .element = ElementType::Rock, .health = 80.0f, .alive = true});
        } else if (entityName == "Zeta") {
          entity.addComponent<components::PointLight>(settings::Zeta::Color,
                                                      10.0f, 10.0f);
        }
      });

        networkValid = netcode->SetupNetworking();
        if (!networkValid) {
            NET_DEBUG("ZetaGame: Failed to connect to server. Cannot start game.\n");
            return; 
        }
    }
    renderer.setCubeMesh(cubeMesh).setSphereMesh(sphereMesh);
  }
}

ZetaGame::~ZetaGame() {
  zeta.reset();
  theta.reset();
  activeCharacter = nullptr;

  if (netcode) {
    netcode->CloseNetworking();
    delete netcode;
    netcode = nullptr;
  }
  UnregisterTypes();
}

// == Asset loading
// ============================================================

void ZetaGame::InitialiseAssets() {
  cubeMesh = renderer.LoadMesh("cube.msh");
  capsuleMesh = renderer.LoadMesh("capsule.msh");
  sphereMesh = renderer.LoadMesh("sphere.msh");
  renderer.setSphereMesh(sphereMesh);
  basicShader = renderer.LoadShader("default.vert.glsl", "default.frag.glsl");

  skybox = renderer.LoadCubemap(
      "Cubemap/skyrender0004.png", "Cubemap/skyrender0001.png",
      "Cubemap/skyrender0003.png", "Cubemap/skyrender0006.png",
      "Cubemap/skyrender0002.png", "Cubemap/skyrender0005.png");
  if (skybox) {
      skybox->label("Skybox cubemap");
  }
  
  InitWorld();
}

// == World init
// ===============================================================

void ZetaGame::InitWorld() {
  scene.clear();
  physics.SetGravity(Vec3(0, settings::Physics::Gravity, 0));
  bodyInterface = &physics.GetBodyInterface();

  int nextNetworkID = 0; // <-- network ID counter

  // Camera
  cameraEntity = scene.createEntity("Camera");
  auto &camTransform = cameraEntity.addComponent<components::Transform>();
  camTransform.getLocalMut()
      .SetPosition({settings::World::CameraStartX,
                    settings::World::CameraStartY,
                    settings::World::CameraStartZ})
      .SetOrientation(Quaternion::AxisAngleToQuaterion(
          Vector3(1, 0, 0), settings::World::CameraStartPitch));
  cameraEntity.addComponent<components::PerspectiveCameraZO>(
      components::PerspectiveCamera::Params{
          .fov = settings::World::CameraFov,
          .aspect = Window::GetWindow()->GetScreenAspect(),
      });

  // Light
  auto lightEntity = scene.createEntity("DirectionalLight");
  lightEntity.addComponent<components::DirectionalLight>(
      components::DirectionalLight{
          .direction = settings::World::LightDirection,
          .color = settings::World::LightColor,
          .intensity = settings::World::LightIntensity,
      });

  // Floor
  auto floorEntity = scene.createEntity("Floor");
  auto &floorTransform = floorEntity.addComponent<components::Transform>();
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
  BodyCreationSettings floorSettings(
      floorShapeResult.Get(), RVec3(0, settings::World::FloorPosY, 0),
      Quat::sIdentity(), EMotionType::Static, NCL::Physics::Layers::NON_MOVING);
  Body *floor = bodyInterface->CreateBody(floorSettings);
  bodyInterface->AddBody(floor->GetID(), EActivation::DontActivate);
  floorEntity.addComponent<JPH::BodyID>(floor->GetID());

  if (mode != NetworkRole::Client) {
      zeta = std::make_unique<ZetaCharacter>(scene, physics, *bodyInterface, capsuleMesh, sphereMesh, Vector2{-12.5f, -10.0f});
      zeta->GetEntity().getComponents<components::NetworkObj>().networkID = nextNetworkID++;

      theta = std::make_unique<ThetaCharacter>(scene, physics, *bodyInterface, capsuleMesh, Vector2{12.5f, -5.0f});
      theta->GetEntity().getComponents<components::NetworkObj>().networkID = nextNetworkID++;
      
      if (characterChoice == CharacterChoice::Theta) {
          activeCharacter = theta.get();
      }
      else {
          activeCharacter = zeta.get();
      }
  }
  else {
      theta = std::make_unique<ThetaCharacter>(scene, physics, *bodyInterface, capsuleMesh, Vector2{12.5f, -5.0f});
      activeCharacter = theta.get();
  }

  // World objects
  if (mode != NetworkRole::Client) {
    SpawnRandomObjects();
    SpawnGenerators();
    SpawnWaterEnemies();
    SpawnRockEnemies();
    SpawnPressurePlates({{12.5f, -15.0f}});

    // Assign network IDs to all remaining networked entities that don't have
    // one
    auto &ecs = scene.getEcs();
    auto netView = ecs.view<components::NetworkObj>();
    for (auto enttEntity : netView) {
      auto &netObj = ecs.get<components::NetworkObj>(enttEntity);
      if (netObj.networkID == -1) {
        netObj.networkID = nextNetworkID++;
      }
    }
  }
  SpawnCableNodes();

  InitWalls();
}

// == Wall Init
// ================================================================

void ZetaGame::InitWalls() {
  // West
  SpawnWall({-settings::World::FloorHalfX, 0, settings::World::FloorHalfZ},
            {-settings::World::FloorHalfX, 0, -settings::World::FloorHalfZ},
            10.0f, 1.0f);
  // East
  SpawnWall({settings::World::FloorHalfX, 0, settings::World::FloorHalfZ},
            {settings::World::FloorHalfX, 0, -settings::World::FloorHalfZ},
            10.0f, 1.0f);
  // South
  SpawnWall({-settings::World::FloorHalfX, 0, -settings::World::FloorHalfZ},
            {settings::World::FloorHalfX, 0, -settings::World::FloorHalfZ},
            10.0f, 1.0f);
  // North
  SpawnWall({-settings::World::FloorHalfX, 0, settings::World::FloorHalfZ},
            {settings::World::FloorHalfX, 0, settings::World::FloorHalfZ},
            10.0f, 1.0f);
  // Dividing wall
  SpawnWall({0, 0, settings::World::FloorHalfZ},
            {0, 0, -settings::World::FloorHalfZ}, 10.0f, 1.0f);
}

// == Spawn Wall
// ===============================================================

void ZetaGame::SpawnWall(const Vector3 &startPos, const Vector3 &endPos,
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
  auto &t = e.addComponent<components::Transform>();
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
      jphRot, EMotionType::Static, NCL::Physics::Layers::NON_MOVING);

  Body *wall = bodyInterface->CreateBody(wallSettings);

  bodyInterface->AddBody(wall->GetID(), EActivation::DontActivate);

  e.addComponent<JPH::BodyID>(wall->GetID());
}

// == Random cubes & spheres
// ===================================================

void ZetaGame::SpawnRandomObjects() {
  constexpr float FLOOR_HALF = settings::World::FloorHalfX;
  constexpr int MAX_PLACE_ATTEMPTS = settings::World::MaxPlaceAttempts;

  struct PlacedAABB {
    float x, z, hx, hz;
  };
  std::vector<PlacedAABB> placed;
  auto overlaps = [&](float x, float z, float hx, float hz) {
    for (auto &p : placed)
      if (fabsf(x - p.x) < (hx + p.hx) && fabsf(z - p.z) < (hz + p.hz))
        return true;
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
    auto &t = e.addComponent<components::Transform>();
    t.getLocalMut().SetPosition({x, groundY, z}).SetScale({size, size, size});
    e.addComponent<Rendering::Mesh>(cubeMesh);
    e.addComponent<components::Color>(NCL::Maths::Vector4{
        RandF(settings::World::ObjectColorMin, settings::World::ObjectColorMax),
        RandF(settings::World::ObjectColorMin, settings::World::ObjectColorMax),
        RandF(settings::World::ObjectColorMin, settings::World::ObjectColorMax),
        1.0f});
    e.addComponent<components::NetworkObj>();
    e.getComponents<components::NetworkObj>().mesh = MeshType::Cube;

    BoxShapeSettings css(Vec3(size * 0.5f, size * 0.5f, size * 0.5f));
    css.SetEmbedded();
    auto csr = css.Create();
    BodyCreationSettings cs(csr.Get(), RVec3(x, groundY, z), Quat::sIdentity(),
                            EMotionType::Dynamic, NCL::Physics::Layers::MOVING);
    cs.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
    cs.mMassPropertiesOverride.mMass = size * size * size;
    cs.mGravityFactor = settings::World::ObjectGravityScale;
    cs.mFriction = settings::Physics::ObjectFriction;
    cs.mRestitution = settings::Physics::Restitution;
    cs.mLinearDamping = settings::Physics::LinearDamping;
    Body *cube = bodyInterface->CreateBody(cs);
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
    auto &t = e.addComponent<components::Transform>();
    t.getLocalMut()
        .SetPosition({x, groundY, z})
        .SetScale({radius, radius, radius});
    e.addComponent<Rendering::Mesh>(sphereMesh);
    e.addComponent<components::Color>(NCL::Maths::Vector4{
        RandF(settings::World::ObjectColorMin, settings::World::ObjectColorMax),
        RandF(settings::World::ObjectColorMin, settings::World::ObjectColorMax),
        RandF(settings::World::ObjectColorMin, settings::World::ObjectColorMax),
        1.0f});
    e.addComponent<components::NetworkObj>();
    e.getComponents<components::NetworkObj>().mesh = MeshType::Sphere;

    JPH::Ref<JPH::Shape> shape = new SphereShape(radius);

    BodyCreationSettings ss(shape, RVec3(x, groundY, z), Quat::sIdentity(),
                            EMotionType::Dynamic, NCL::Physics::Layers::MOVING);
    ss.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
    ss.mMassPropertiesOverride.mMass = radius * radius * radius;
    ss.mRestitution = settings::Physics::Restitution;
    ss.mGravityFactor = settings::World::ObjectGravityScale;
    ss.mFriction = settings::Physics::ObjectFriction;
    ss.mLinearDamping = settings::Physics::LinearDamping;
    Body *sphere = bodyInterface->CreateBody(ss);
    bodyInterface->AddBody(sphere->GetID(), EActivation::Activate);
    e.addComponent<JPH::BodyID>(sphere->GetID());
  }
}

// == Spawn generators
// =========================================================

void ZetaGame::SpawnGenerators() {
  struct GenSpawn {
    float x;
    float z;
  };
  GenSpawn spawns[] = {{10.0f, 10.0f}, {-10.0f, -10.0f}};
  for (int i = 0; i < 2; ++i) {
    auto e = scene.createEntity("Generator_" + std::to_string(i));
    auto &t = e.addComponent<components::Transform>();
    float size = 1.5f;
    t.getLocalMut()
        .SetPosition({spawns[i].x, size * 0.5f, spawns[i].z})
        .SetScale({size, size, size});
    e.addComponent<Rendering::Mesh>(cubeMesh);
    e.addComponent<components::Color>(settings::Zeta::GeneratorOffColor);
    e.addComponent<Generator>(Generator{.isOn = false});
    BoxShapeSettings ss(Vec3(size * 0.5f, size * 0.5f, size * 0.5f));
    ss.SetEmbedded();
    auto sr = ss.Create();
    BodyCreationSettings bs(sr.Get(),
                            RVec3(spawns[i].x, size * 0.5f, spawns[i].z),
                            Quat::sIdentity(), EMotionType::Static,
                            NCL::Physics::Layers::NON_MOVING);
    Body *body = bodyInterface->CreateBody(bs);
    bodyInterface->AddBody(body->GetID(), EActivation::DontActivate);
    e.addComponent<JPH::BodyID>(body->GetID());
    e.addComponent<components::NetworkObj>();
    e.getComponents<components::NetworkObj>().mesh = MeshType::Cube;
  }
}

// == Spawn water enemies
// ======================================================

void ZetaGame::SpawnWaterEnemies() {
  struct ES {
    float x;
    float z;
  };
  ES spawns[] = {{8.0f, -5.0f}, {-8.0f, 5.0f}};
  for (int i = 0; i < 2; ++i) {
    auto e = scene.createEntity("WaterEnemy_" + std::to_string(i));
    auto &t = e.addComponent<components::Transform>();
    float r = 0.8f;
    t.getLocalMut()
        .SetPosition({spawns[i].x, r, spawns[i].z})
        .SetScale({r, r, r});
    e.addComponent<Rendering::Mesh>(sphereMesh);
    e.addComponent<components::Color>(settings::Zeta::WaterEnemyColor);
    e.addComponent<EnemyTag>(EnemyTag{
        .element = ElementType::Water, .health = 50.0f, .alive = true});

    JPH::Ref<JPH::Shape> shape = new SphereShape(r);

    BodyCreationSettings bs(shape, RVec3(spawns[i].x, r, spawns[i].z),
                            Quat::sIdentity(), EMotionType::Static,
                            NCL::Physics::Layers::NON_MOVING);
    Body *body = bodyInterface->CreateBody(bs);
    bodyInterface->AddBody(body->GetID(), EActivation::DontActivate);
    e.addComponent<JPH::BodyID>(body->GetID());
    e.addComponent<components::NetworkObj>();
    e.getComponents<components::NetworkObj>().mesh = MeshType::Sphere;
  }
}

// == Spawn rock enemies
// =======================================================

void ZetaGame::SpawnRockEnemies() {
  struct ES {
    float x;
    float z;
  };
  ES spawns[] = {{5.0f, 8.0f}, {-5.0f, -8.0f}};
  for (int i = 0; i < 2; ++i) {
    auto e = scene.createEntity("RockEnemy_" + std::to_string(i));
    auto &t = e.addComponent<components::Transform>();
    float r = 0.8f;
    t.getLocalMut()
        .SetPosition({spawns[i].x, r, spawns[i].z})
        .SetScale({r, r, r});
    e.addComponent<Rendering::Mesh>(sphereMesh);
    e.addComponent<components::Color>(
        NCL::Maths::Vector4{0.6f, 0.4f, 0.2f, 1.0f});
    e.addComponent<EnemyTag>(
        EnemyTag{.element = ElementType::Rock, .health = 80.0f, .alive = true});

    JPH::Ref<JPH::Shape> shape = new SphereShape(r);

    BodyCreationSettings bs(shape, RVec3(spawns[i].x, r, spawns[i].z),
                            Quat::sIdentity(), EMotionType::Static,
                            NCL::Physics::Layers::NON_MOVING);
    Body *body = bodyInterface->CreateBody(bs);
    bodyInterface->AddBody(body->GetID(), EActivation::DontActivate);
    e.addComponent<JPH::BodyID>(body->GetID());
    e.addComponent<components::NetworkObj>();
    e.getComponents<components::NetworkObj>().mesh = MeshType::Sphere;
  }
}

// == Spawn cable nodes
// ========================================================

void ZetaGame::SpawnCableNodes() {
  float nodeSize = 0.6f;
  NCL::Maths::Vector3 posA{15.0f, nodeSize * 0.5f, 0.0f};
  NCL::Maths::Vector3 posB{-15.0f, nodeSize * 0.5f, 0.0f};
  auto nodeA = scene.createEntity("CableNode_A");
  auto &tA = nodeA.addComponent<components::Transform>();
  tA.getLocalMut().SetPosition(posA).SetScale({nodeSize, nodeSize, nodeSize});
  nodeA.addComponent<Rendering::Mesh>(cubeMesh);
  nodeA.addComponent<components::Color>(settings::Zeta::CableNodeColor);
  auto nodeB = scene.createEntity("CableNode_B");
  auto &tB = nodeB.addComponent<components::Transform>();
  tB.getLocalMut().SetPosition(posB).SetScale({nodeSize, nodeSize, nodeSize});
  nodeB.addComponent<Rendering::Mesh>(cubeMesh);
  nodeB.addComponent<components::Color>(settings::Zeta::CableNodeColor);
  nodeA.addComponent<CableNode>(CableNode{.linkedNode = nodeB.getHandle()});
  nodeB.addComponent<CableNode>(CableNode{.linkedNode = nodeA.getHandle()});
}

// == Spawn pressure plates
// ====================================================

void ZetaGame::SpawnPressurePlates(vector<Vector2> spawns) {
  for (int i = 0; i < spawns.size(); ++i) {
    auto e = scene.createEntity("PressurePlate_" + std::to_string(i));
    auto &t = e.addComponent<components::Transform>();
    float s = settings::Theta::PlateSize;
    float h = settings::Theta::PlateHeight;
    t.getLocalMut()
        .SetPosition({spawns[i].x, h * 0.5f, spawns[i].y})
        .SetScale({s, h, s});
    e.addComponent<Rendering::Mesh>(cubeMesh);
    e.addComponent<components::Color>(settings::Theta::PlateOffColor);
    e.addComponent<PressurePlate>(PressurePlate{
        .requiredMass = settings::Theta::PressurePlateRequiredMass,
        .isActivated = false});
    BoxShapeSettings ss(Vec3(s * 0.5f, h * 0.5f, s * 0.5f));
    ss.SetEmbedded();
    auto sr = ss.Create();
    BodyCreationSettings bs(sr.Get(), RVec3(spawns[i].x, h * 0.5f, spawns[i].y),
                            Quat::sIdentity(), EMotionType::Static,
                            NCL::Physics::Layers::NON_MOVING);
    Body *body = bodyInterface->CreateBody(bs);
    bodyInterface->AddBody(body->GetID(), EActivation::DontActivate);
    e.addComponent<JPH::BodyID>(body->GetID());
    e.addComponent<components::NetworkObj>();
    e.getComponents<components::NetworkObj>().mesh = MeshType::Cube;
  }
}

// == Character switching (Tab)
// ================================================

void ZetaGame::HandleCharacterSwitch() {
  if (mode == NetworkRole::None) {
    const Keyboard *kb = Window::GetKeyboard();
    if (!kb)
      return;
    bool tabDown = kb->KeyDown(KeyCodes::TAB);
    if (tabDown && !tabKeyWasDown) {
      activeCharacter = (activeCharacter == zeta.get())
                            ? static_cast<PlayerCharacter *>(theta.get())
                            : static_cast<PlayerCharacter *>(zeta.get());
    }
    tabKeyWasDown = tabDown;
  }
}

// == Enemy contact damage
// =====================================================

void ZetaGame::CheckEnemyCollisions() {
  if (!activeCharacter || !activeCharacter->IsValid() || damageCooldown > 0.0f)
    return;

  auto playerPos = activeCharacter->GetEntity()
                       .getComponents<components::Transform>()
                       .getLocal()
                       .GetPosition();

  auto &ecs = scene.getEcs();
  auto enemyView = ecs.view<EnemyTag, components::Transform>();
  for (auto [entity, enemy, enemyT] : enemyView.each()) {
    if (!enemy.alive)
      continue;
    auto enemyPos = enemyT.getLocal().GetPosition();
    float dx = playerPos.x - enemyPos.x;
    float dy = playerPos.y - enemyPos.y;
    float dz = playerPos.z - enemyPos.z;
    float dist = sqrtf(dx * dx + dy * dy + dz * dz);
    if (dist < 2.0f) {
      activeCharacter->TakeDamage(10.0f, enemy.element);
      damageCooldown = 1.0f;
      break;
    }
  }
}

// == Camera
// ===================================================================

void ZetaGame::UpdateCamera(float dt) {
  if (!cameraEntity.isValid() || !activeCharacter ||
      !activeCharacter->IsValid())
    return;

  auto targetPos = activeCharacter->GetEntity()
                       .getComponents<components::Transform>()
                       .getLocal()
                       .GetPosition();

  Vector3 camOffset{settings::World::CameraOffsetX,
                    settings::World::CameraOffsetY,
                    settings::World::CameraOffsetZ};
  Vector3 targetCamPos = targetPos + camOffset;

  auto &camTransform = cameraEntity.getComponents<components::Transform>();
  auto currentPos = camTransform.getLocal().GetPosition();
  float smoothSpeed = settings::World::CameraSmoothSpeed * dt;
  Vector3 newPos{currentPos.x + (targetCamPos.x - currentPos.x) * smoothSpeed,
                 currentPos.y + (targetCamPos.y - currentPos.y) * smoothSpeed,
                 currentPos.z + (targetCamPos.z - currentPos.z) * smoothSpeed};
  camTransform.getLocalMut().SetPosition(newPos).SetOrientation(
      Quaternion::AxisAngleToQuaterion(Vector3(1, 0, 0),
                                       settings::World::CameraFollowPitch));
}

// == HUD
// ======================================================================

void ZetaGame::DrawHUD() {
  bool isZeta = (activeCharacter == zeta.get());
  const char *activeStr = isZeta ? ">> ZETA <<" : ">> THETA <<";
  std::string nameDisplay =
      playerName.empty() ? "" : (" [" + playerName + "] ");
  Debug::Print(std::string("Active: ") + activeStr + nameDisplay, Vector2(5, 5),
               isZeta ? Debug::CYAN : Debug::YELLOW);
  Debug::Print("Tab: Switch | WASD: Move | Space: Jump", Vector2(5, 10),
               Debug::WHITE);
  if (isZeta)
    Debug::Print("F: Zap | E: Cable Teleport", Vector2(5, 15), Debug::WHITE);
  else
    Debug::Print("Q: Lockdown | F: Ground Slam (in air)", Vector2(5, 15),
                 Debug::WHITE);

  float yOffset = 22.0f;
  if (zeta)
    zeta->DrawHUD(yOffset);
  if (theta)
    theta->DrawHUD(yOffset);

  auto &ecs = scene.getEcs();
  auto genView = ecs.view<Generator>();
  int idx = 0;
  for (auto [entity, gen] : genView.each()) {
    char buf[64];
    snprintf(buf, sizeof(buf), "Generator %d: %s", idx,
             gen.isOn ? "ON" : "OFF");
    Debug::Print(buf, Vector2(5, yOffset + idx * 5.0f),
                 gen.isOn ? Debug::GREEN : Debug::RED);
    idx++;
  }
  float plateY = yOffset + idx * 5.0f;
  auto plateView = ecs.view<PressurePlate>();
  int pIdx = 0;
  for (auto [entity, plate] : plateView.each()) {
    char buf[64];
    snprintf(buf, sizeof(buf), "Plate %d: %s", pIdx,
             plate.isActivated ? "ACTIVATED" : "INACTIVE");
    Debug::Print(buf, Vector2(5, plateY + pIdx * 5.0f),
                 plate.isActivated ? Debug::GREEN : Debug::RED);
    pIdx++;
  }

  ScoreHUD::Render();
}

// == Main update
// ==============================================================

void ZetaGame::UpdateGame(float dt) {
  damageCooldown = (damageCooldown > 0.0f) ? damageCooldown - dt : 0.0f;

  bool paused = menu.IsPaused();

  if (!paused) {
      HandleCharacterSwitch();
  }

  InputTracker currentInputs = paused ? InputTracker() : GatherInputs();

  if (netcode) {
    netcode->Update(dt, currentInputs);
  }

  constexpr float fixedTimestep = 1.0f / 60.0f;
  const int cCollisionSteps = 1;
  static float accumalator = 0.0f;

  switch (mode) {
  case NetworkRole::Host:
      if ((!paused && IsNetworkValid()) || mode == NetworkRole::None) {
          if (activeCharacter) activeCharacter->HandleInput(dt);
      }

      if (zeta)  zeta->Update(dt);
      if (theta) {
          theta->Update(dt);
          theta->CheckPressurePlates();
      }

      accumalator += dt;

      while (accumalator >= fixedTimestep) {
          physics.Update(fixedTimestep, cCollisionSteps, &tempAllocator,
              &jobSystem);
          accumalator -= fixedTimestep;
      }
      NCL::Physics::SyncPhysicsToTransforms(accumalator, scene, physics, mode);
      break;
  case NetworkRole::Client:
      if (theta) { theta->Update(dt); theta->CheckPressurePlates(); };
      break;
  case NetworkRole::None:
      if (!paused) {
          if (activeCharacter) activeCharacter->HandleInput(dt);
          if (zeta)  zeta->Update(dt);
          if (theta) {
              theta->Update(dt);
              theta->CheckPressurePlates();
          }

          accumalator += dt;

          while (accumalator >= fixedTimestep) {
              physics.Update(fixedTimestep, cCollisionSteps, &tempAllocator,
                  &jobSystem);
              accumalator -= fixedTimestep;
          }
          NCL::Physics::SyncPhysicsToTransforms(accumalator, scene, physics, mode);
      }
      break;
  }

  CheckEnemyCollisions();
  UpdateCamera(dt);

  if (!paused) {
    ScoreHUD::Update(dt);
  }
  DrawHUD();
}

// Input Tracker
InputTracker ZetaGame::GatherInputs() {
  InputTracker inputs{};

  if (!activeCharacter || !activeCharacter->IsValid()) {
    return inputs;
  }

  inputs.player1 = (activeCharacter == zeta.get());

  const Keyboard *kb = Window::GetKeyboard();
  if (!kb)
    return inputs;

  // Movement input
  if (kb->KeyDown(KeyCodes::W))
    inputs.moveZ += 1.0f;
  if (kb->KeyDown(KeyCodes::S))
    inputs.moveZ -= 1.0f;
  if (kb->KeyDown(KeyCodes::A))
    inputs.moveX -= 1.0f;
  if (kb->KeyDown(KeyCodes::D))
    inputs.moveX += 1.0f;

    float len = sqrtf(inputs.moveX * inputs.moveX + inputs.moveZ * inputs.moveZ);
    if (len > 1.0f) {
        inputs.moveX /= len;
        inputs.moveZ /= len;
    }


  // Action inputs
  inputs.jump = kb->KeyDown(KeyCodes::SPACE);
  inputs.f = kb->KeyDown(KeyCodes::F);
  inputs.q = kb->KeyDown(KeyCodes::E) || kb->KeyDown(KeyCodes::Q);

  return inputs;
}

