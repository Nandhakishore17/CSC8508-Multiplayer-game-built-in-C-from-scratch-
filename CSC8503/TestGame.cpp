#include "TestGame.h"
#include "MshLoader.h"
#include "PlayerCharacter.h"
#include "ThetaCharacter.h"
#include "ZetaCharacter.h"

#include "components/animation.hpp"
#include "components/camera.hpp"
#include "components/color.hpp"
#include "components/lights.hpp"
#include "components/networkObj.hpp"
#include "components/player.hpp"
#include "components/transform.hpp"

#include "settings/InputSettings.hpp"
#include "settings/ParticleSettings.hpp"
#include "settings/PhysicsSettings.hpp"
#include "settings/PlayerSettings.hpp"
#include "settings/WorldSettings.hpp"
#include "settings/ZetaSettings.hpp"

#include "Debug.h"
#include "Window.h"

#ifdef _WIN32
#include <Xinput.h>
#include <windows.h>
#endif

// Add PS5 includes for controller access
#ifdef _PS5
#include "..\PS5Core\PS5Controller.h"
#include "..\PS5Core\PS5Window.h"
using namespace NCL::PS5;
#endif

#include <cmath>
#include <cstdlib>
#include <ctime>
#include <map>

#include "State.h"
#include "StateMachine.h"
#include "StateTransition.h"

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

#include "MainMenu.h"
#include "NetworkSync.h"
#include "PhysicsSetup.h"
#include "ScoreHUD.h"

JPH_SUPPRESS_WARNINGS

using namespace JPH;

using namespace JPH::literals;
using namespace components;
using namespace settings;
using namespace NCL;
using namespace CSC8503;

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

  const char* LevelNameForState(GameState state) {
    switch (state) {
    case GameState::TestLevel1:
      return "Level 1";
    case GameState::TestLevel2:
      return "Level 2";
    case GameState::TestLevel3:
      return "Level 3";
    default:
      return "Test";
    }
  }

  const char* CharacterNameForChoice(CharacterChoice choice) {
    switch (choice) {
    case CharacterChoice::Theta:
      return "Theta";
    case CharacterChoice::Zeta:
      return "Zeta";
    default:
      return "Character";
    }
  }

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

TestGame::TestGame(NCL::Scene& scene, GameTechRendererInterface& renderer,
                   JPH::PhysicsSystem& physics,
                   JPH::TempAllocatorImpl& tempAllocator,
                   JPH::JobSystemThreadPool& jobSystem, MainMenu& ref,
                   GameState state)
    : scene(scene), renderer(renderer), physics(physics), currentState(state),
      menu(ref), networkValid(true), tempAllocator(tempAllocator),
      jobSystem(jobSystem) {
  srand(static_cast<unsigned>(time(nullptr)));

  mode = menu.GetNetworkRole();
  characterChoice = menu.GetCharacterChoice();
  playerName = menu.GetPlayerName();
  ScoreHUD::Reset();
  ScoreHUD::SetPlayerInfo(playerName, CharacterNameForChoice(characterChoice));
  ScoreHUD::BeginLevel(LevelNameForState(currentState));

  JPH::BodyInterface& joltBodyInterface = physics.GetBodyInterface();
  // puzzleElements Systems
  doorSystem = std::make_unique<systems::DoorSystem>(scene.getEcs(), dispatcher,
                                                     joltBodyInterface);
  buttonSystem =
      std::make_unique<systems::ButtonSystem>(scene.getEcs(), dispatcher);
  platformSystem = std::make_unique<systems::PlatformSystem>(
      scene.getEcs(), dispatcher, joltBodyInterface);
  pressurePlateSystem = std::make_unique<systems::PressurePlateSystem>(
      scene.getEcs(), dispatcher, joltBodyInterface, this->physics);
  generatorSystem =
      std::make_unique<systems::GeneratorSystem>(scene.getEcs(), dispatcher);
  cableSystem = std::make_unique<systems::CableSystem>(
      scene.getEcs(), dispatcher, joltBodyInterface);
  poolsSystem = std::make_unique<systems::PoolsSystem>(
      scene.getEcs(), dispatcher, joltBodyInterface);

  dispatcher.sink<Events::LevelCompleteEvent>()
      .connect<&TestGame::OnLevelComplete>(*this);

  // Cache for remote health updates (networkID -> currentHealth,maxHealth
  // stored as pair)
  remotePlayerHealth.clear();

  InitialiseAssets();

  if (mode == NetworkRole::Host) {
    netcode = std::make_shared<NetCodeSession>(scene, true, this->physics);
    netcode->SetPlayerCharacters(zeta.get(), theta.get());
    if (zeta) {
      zeta->SetNetcode(netcode.get());
    }
    netcode->SetPort(menu.GetHostPort());
    networkValid = netcode->SetupNetworking();
  } else if (mode == NetworkRole::Client) {
    netcode = std::make_shared<NetCodeSession>(scene, false, this->physics);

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
              entity.addComponent<Rendering::Mesh>(sanctum.roleT);
              entity.addComponent<components::Animation>(sanctum.roleTAnim);
              entity.addComponent<NCL::Rendering::Material>(sanctum.roleTMat);

              break;
            case MeshType::Zeta:
              entity.addComponent<Rendering::Mesh>(sanctum.roleT);
              entity.addComponent<components::Animation>(sanctum.roleTAnim);
              entity.addComponent<NCL::Rendering::Material>(sanctum.roleTMat);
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

    netcode->SetEntityCreatedCallback([this, &scene](ecs::Entity& entity,
                                                     const EntityData& data) {
      std::string entityName(data.entityName, data.nameLength);

      switch (data.meshType) {
      case MeshType::Sphere:
        entity.addComponent<Rendering::Mesh>(sphereMesh);
        break;
      case MeshType::Capsule:
        entity.addComponent<Rendering::Mesh>(capsuleMesh);
        break;
      case MeshType::Theta:
        entity.addComponent<Rendering::Mesh>(sanctum.roleT);
        entity.addComponent<components::Animation>(sanctum.roleTAnim);
        entity.addComponent<NCL::Rendering::Material>(sanctum.roleTMat);
        break;
      case MeshType::Zeta:
        entity.addComponent<Rendering::Mesh>(sanctum.roleT);
        entity.addComponent<components::Animation>(sanctum.roleTAnim);
        entity.addComponent<NCL::Rendering::Material>(sanctum.roleTMat);
        break;
      case MeshType::Cube:
        entity.addComponent<Rendering::Mesh>(cubeMesh);
        break;
      }

      // Important: record remote player entity references so HUD code can look
      // up their NetworkObj.networkID
      if (entityName == "Zeta") {
        zetaEntity = entity;
      } else if (entityName == "Theta") {
        thetaEntity = entity;
      }

      JPH::EMotionType motionType =
          data.isStatic ? JPH::EMotionType::Static : JPH::EMotionType::Dynamic;
      JPH::ObjectLayer layer = data.isStatic ? 0 : 1;

      JPH::Ref<JPH::Shape> shape;
      if (data.meshType == MeshType::Sphere) {
        float radius = data.scale.x;
        shape = new JPH::SphereShape(radius);
      } else if (data.meshType == MeshType::Capsule ||
                 data.meshType == MeshType::Zeta ||
                 data.meshType == MeshType::Theta) {
        shape = new JPH::CapsuleShape(0.5f, 1.0f);
      } else if (data.meshType == MeshType::Cube) {
        shape = new JPH::BoxShape(JPH::Vec3(
            data.scale.x * 0.5f, data.scale.y * 0.5f, data.scale.z * 0.5f));
      } else {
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

      JPH::Body* body = bodyInterface->CreateBody(bodySettings);

      if (body) {
        JPH::EActivation activation = data.isStatic
                                          ? JPH::EActivation::DontActivate
                                          : JPH::EActivation::Activate;
        bodyInterface->AddBody(body->GetID(), activation);
        entity.addComponent<JPH::BodyID>(body->GetID());
      }

      // Reconstruct puzzle components from entity names
      if (entityName.find("PressurePlate") != std::string::npos) {
        entity.addComponent<components::PressurePlateComponent>(
            components::PressurePlateComponent{
                .weightThreshold = settings::Theta::PressurePlateRequiredMass,
                .isPressed = false});
      } else if (entityName.find("Generator") != std::string::npos) {
        entity.addComponent<components::GeneratorComponent>(
            components::GeneratorComponent{.isPowered = false});

        auto lEntity = scene.createEntity("GeneratorLight");
        auto& lT = lEntity.addComponent<components::Transform>();
        lT.getLocalMut().SetPosition({0, 4.0f, 0});
        lT.setParent(entity);
        lEntity.addComponent<components::PointLight>(
            NCL::Maths::Vector4(0.8f, 0.8f, 0.1f, 1.0f), 10.0f, 10.0f);
      } else if (entityName.find("WaterEnemy") != std::string::npos) {
        entity.addComponent<EnemyTag>(EnemyTag{
            .element = ElementType::Water, .health = 50.0f, .alive = true});
      } else if (entityName.find("RockEnemy") != std::string::npos) {
        entity.addComponent<EnemyTag>(EnemyTag{
            .element = ElementType::Rock, .health = 80.0f, .alive = true});
      }

      if (data.meshType == MeshType::Zeta) {
        auto lightEntity = scene.createEntity("Zeta Light");
        auto& lT = lightEntity.addComponent<components::Transform>();
        lT.getLocalMut().SetPosition({0, 4.0f, 0});
        lT.setParent(entity);
        lightEntity.addComponent<components::PointLight>(settings::Zeta::Color,
                                                         10.0f, 10.0f);
      }
    });

    netcode->SetPlayerHealthCallback([this](int networkID, float currentHealth,
                                            float maxHealth) {
      remotePlayerHealth[networkID] = std::make_pair(currentHealth, maxHealth);
    });

    netcode->SetLevelChangeCallBack([this](int nextLevelState) {
      const GameState next = static_cast<GameState>(nextLevelState);
      if (next == GameState::MainMenu) {
        nextStateRequest = GameState::MainMenu;
        return;
      }
      QueueLevelSwitch(next);
    });

    networkValid = netcode->SetupNetworking();
    if (!networkValid) {
      NET_DEBUG("TestGame: Failed to connect to server. Cannot start game.\n");
      return;
    }
  }

  renderer.setCubeMesh(cubeMesh).setSphereMesh(sphereMesh);
}

void TestGame::OnLevelComplete(const Events::LevelCompleteEvent& e) {
  if (e.playerIndex == 0)
    zetaExited = true;
  else if (e.playerIndex == 1)
    thetaExited = true;

  if (!(zetaExited && thetaExited)) {
    return;
  }

  GameState next = GameState::MainMenu;

  switch (currentState) {
  case (GameState::TestLevel1):
    next = GameState::TestLevel2;
    break;
  case (GameState::TestLevel2):
    next = GameState::TestLevel3;
    break;
  case (GameState::TestLevel3):
    next = GameState::TestLevel1;
    break;
  }

  zetaExited = false;
  thetaExited = false;

  if (next == GameState::MainMenu) {
    nextStateRequest = GameState::MainMenu; // only for final exit
    return;
  }

  if (mode == NetworkRole::Host) {
    // Broadcast next level packet to clients (add this to NetCodeSession)
    netcode->BroadcastLevelChange((int)next);
  }

  QueueLevelSwitch(next);
}

TestGame::~TestGame() {
  enemySystem.reset();

  if (netcode) {
    netcode->CloseNetworking();
    netcode.reset();
    netcode = nullptr;
  }

  UnregisterTypes();
  particles.clear();
}

void TestGame::InitialiseAssets() {
  cubeMesh = renderer.LoadMesh("cube.msh");
  capsuleMesh = renderer.LoadMesh("capsule.msh");
  sphereMesh = renderer.LoadMesh("sphere.msh");
  skybox = renderer.LoadCubemap(
      "Cubemap/skyrender0004.png", "Cubemap/skyrender0001.png",
      "Cubemap/skyrender0003.png", "Cubemap/skyrender0006.png",
      "Cubemap/skyrender0002.png", "Cubemap/skyrender0005.png");
  if (skybox) {
    skybox->label("Skybox cubemap");
  }

  using MD = NCL::Rendering::MeshData;
  using MM = NCL::Rendering::MeshMaterial;
#define S "Sanctum/inner_sanctum_max_"
  struct SanctumData {
    MD roleT;
    MD chair;
    MD straight;
    MD straightEndL;
    MD straightEndR;
    MD cornerInBoth;
    MD cornerInL;
    MD cornerInLOutR;
    MD cornerInLOutREnd;
    MD cornerInR;
    MD cornerInROutL;
    MD cornerInROutLEnd;
    MM roleTMat{"Role_T.mat"};
    MM chairMat{"Sanctum/InSanct_Max_Table_Big_Chair.mat"};
    MM wallMat{S "wall_straight_mid.mat"};
  } meshData;

  using ML = NCL::Rendering::MshLoader;

  ML::LoadMesh("Role_T.msh", meshData.roleT);
  ML::LoadMesh("Sanctum/InSanct_Max_Table_Big_Chair.msh", meshData.chair);
  ML::LoadMesh(S "wall_straight_mid.msh", meshData.straight);
  ML::LoadMesh(S "wall_straight_mid_end_L.msh", meshData.straightEndL);
  ML::LoadMesh(S "wall_straight_mid_end_R.msh", meshData.straightEndR);
  ML::LoadMesh(S "wall_corner_in_Both.msh", meshData.cornerInBoth);
  ML::LoadMesh(S "wall_corner_in_L.msh", meshData.cornerInL);
  ML::LoadMesh(S "Wall_Corner_In_L_Out_R.msh", meshData.cornerInLOutR);
  ML::LoadMesh(S "Wall_Corner_In_L_Out_R_end.msh", meshData.cornerInLOutREnd);
  ML::LoadMesh(S "wall_corner_in_R.msh", meshData.cornerInR);
  ML::LoadMesh(S "Wall_Corner_In_R_Out_L.msh", meshData.cornerInROutL);
  ML::LoadMesh(S "Wall_Corner_In_R_Out_L_end.msh", meshData.cornerInROutLEnd);
#undef S

  Rendering::MeshAnimation roleTAnimData("Role_T.anm");

  auto mshes = renderer.LoadMeshes(
      {meshData.roleT, meshData.chair, meshData.cornerInBoth,
       meshData.cornerInL, meshData.cornerInLOutR, meshData.cornerInLOutREnd,
       meshData.cornerInR, meshData.cornerInROutL, meshData.cornerInROutLEnd,
       meshData.straight, meshData.straightEndL, meshData.straightEndR});

  sanctum.roleT = mshes[0];
  sanctum.chair = mshes[0];
  sanctum.cornerInBoth = mshes[1];
  sanctum.cornerInL = mshes[2];
  sanctum.cornerInLOutR = mshes[3];
  sanctum.cornerInLOutREnd = mshes[4];
  sanctum.cornerInR = mshes[5];
  sanctum.cornerInROutL = mshes[6];
  sanctum.cornerInROutLEnd = mshes[7];
  sanctum.straight = mshes[8];
  sanctum.straightEndL = mshes[9];
  sanctum.straightEndR = mshes[10];

  sanctum.roleTMat = renderer.LoadMaterial(meshData.roleTMat);
  sanctum.chairMat = renderer.LoadMaterial(meshData.chairMat);
  sanctum.wallMat = renderer.LoadMaterial(meshData.wallMat);

  sanctum.roleTAnim = renderer.LoadAnimation(meshData.roleT, roleTAnimData);

  sanctum.chairMat.indices.push_back(
      sanctum.chairMat.indices[0]); // Both submeshes use the same material

  InitWorld();
}

void TestGame::InitWorld() {
  ECS_INFO("Initializing world for state: {}", (int)currentState);
  nextStateRequest = currentState;
  scene.clear();
  particles.clear();

  zetaExited = false;
  thetaExited = false;
  Debug::Print("LOADING NEXT LEVEL...", Vector2(30, 50), Debug::CYAN);
  Debug::Print("Please Wait...", Vector2(35, 55), Debug::WHITE);
  switch (currentState) {
  case GameState::TestLevel1:
    InitLevel_1();
    break;
  case GameState::TestLevel2:
    InitLevel_2();
    break;
  case GameState::TestLevel3:
    InitLevel_3();
    break;
  default:
    InitLevel_1();
    break;
  }
}

void TestGame::HandleCharacterSwitch() {
  if (mode != NetworkRole::None) {
    return;
  }

  bool switchPressed = false;

  const Keyboard* kb = Window::GetKeyboard();
  if (kb) {
    bool tabDown = kb->KeyDown(KeyCodes::TAB);
    if (tabDown && !tabKeyWasDown) {
      switchPressed = true;
    }
    tabKeyWasDown = tabDown;
  } else {
    tabKeyWasDown = false;
  }

#ifdef _WIN32
  static bool yButtonWasDown = false;

  XINPUT_STATE state{};
  if (XInputGetState(0, &state) == ERROR_SUCCESS) {
    bool yDown = (state.Gamepad.wButtons & XINPUT_GAMEPAD_Y) != 0;
    if (yDown && !yButtonWasDown) {
      switchPressed = true;
    }
    yButtonWasDown = yDown;
  } else {
    yButtonWasDown = false;
  }
#endif

#ifdef _PS5
  // PS5: map the PlayStation Triangle button (index 0) to the same action
  static bool triangleWasDown = false;
  auto win = static_cast<NCL::PS5::PS5Window*>(NCL::Window::GetWindow());
  if (win && win->GetController()) {
    bool triDown = win->GetController()->GetButton(0); // Triangle
    if (triDown && !triangleWasDown) {
      switchPressed = true;
    }
    triangleWasDown = triDown;
  } else {
    triangleWasDown = false;
  }
#endif

  if (!switchPressed) {
    return;
  }

  if (!zeta || !theta) {
    return;
  }

  if (activeCharacter == zeta.get()) {
    activeCharacter = static_cast<PlayerCharacter*>(theta.get());
    characterChoice = CharacterChoice::Theta;
    ScoreHUD::SetPlayerInfo(playerName,
                            CharacterNameForChoice(characterChoice));
    NET_DEBUG("Switched active character to Theta\n");
  } else {
    activeCharacter = static_cast<PlayerCharacter*>(zeta.get());
    characterChoice = CharacterChoice::Zeta;
    ScoreHUD::SetPlayerInfo(playerName,
                            CharacterNameForChoice(characterChoice));
    NET_DEBUG("Switched active character to Zeta\n");
  }
}

void TestGame::SpawnDoors(const std::string& doorName, const Vector3& position,
                          const Vector3& scale, const Vector3& rotation,
                          bool isExit, bool isRepeatable, int playerID,
                          const std::vector<int>& powerIDs, int signalNums,
                          Vector4 color) {
  auto doorEntity = scene.createEntity(doorName);
  Quaternion nclQuat =
      Quaternion::EulerAnglesToQuaternion(rotation.x, rotation.y, rotation.z);

  auto& doorTransform = doorEntity.addComponent<components::Transform>();
  doorTransform.getLocalMut()
      .SetPosition(position)
      .SetScale(scale)
      .SetOrientation(nclQuat);
  doorEntity.addComponent<components::DoorComponent>(components::DoorComponent{
      .state = components::DoorState::Inactive,
      .hasPower = false,
      .puzzleSolved = false,
      .isExitDoor = isExit,
      .isrepeatable = isRepeatable,
      .PlayerIndex = playerID,
      .powerSignalIDs = powerIDs,
      .requiredSignals = signalNums,
  });
  doorEntity.addComponent<Rendering::Mesh>(cubeMesh);
  doorEntity.addComponent<components::Color>(color);
  doorEntity.addComponent<Events::NeedsUpdateTag>();
  BoxShapeSettings doorShapeSettings(
      Vec3(0.5f * scale.x, 0.5f * scale.y, 0.05f * scale.z));
  ShapeSettings::ShapeResult doorShapeResult = doorShapeSettings.Create();
  ShapeRefC doorShape = doorShapeResult.Get();

  Quat JoltQuat(nclQuat.x, nclQuat.y, nclQuat.z, nclQuat.w);

  RVec3 joltPosition(position.x, position.y + scale.y * 0.5f, position.z);

  BodyCreationSettings doorSettings(doorShape, joltPosition, JoltQuat,
                                    EMotionType::Static,
                                    NCL::Physics::Layers::NON_MOVING);
  doorSettings.mIsSensor = true;
  Body* doorBody = bodyInterface->CreateBody(doorSettings);
  bodyInterface->AddBody(doorBody->GetID(), EActivation::DontActivate);
  doorEntity.addComponent<JPH::BodyID>(doorBody->GetID());

  doorEntity.addComponent<NetworkObj>();
  doorEntity.getComponents<NetworkObj>().mesh = MeshType::Cube;
}

void TestGame::SpawnGenerators(const std::string& generatorName,
                               const Vector3& position, const Vector3& scale,
                               const Vector3& rotation, int outputID,
                               Vector4 color) {
  auto generatorEntity = scene.createEntity(generatorName);

  Quaternion nclQuat =
      Quaternion::EulerAnglesToQuaternion(rotation.x, rotation.y, rotation.z);

  auto& generatorTransform =
      generatorEntity.addComponent<components::Transform>();
  generatorTransform.getLocalMut()
      .SetPosition(position)
      .SetScale(scale)
      .SetOrientation(nclQuat);
  generatorEntity.addComponent<components::GeneratorComponent>(
      components::GeneratorComponent{
          .outputSignalID = outputID,
          .state = components::GeneratorState::Inactive,
      });
  generatorEntity.addComponent<Rendering::Mesh>(cubeMesh);
  generatorEntity.addComponent<components::Color>(color);
  generatorEntity.addComponent<Events::NeedsUpdateTag>();
  BoxShapeSettings generatorShapeSettings(
      Vec3(0.5f * scale.x, 0.5f * scale.y, 0.5f * scale.z));
  ShapeSettings::ShapeResult generatorShapeResult =
      generatorShapeSettings.Create();
  ShapeRefC generatorShape = generatorShapeResult.Get();

  Quat JoltQuat(nclQuat.x, nclQuat.y, nclQuat.z, nclQuat.w);

  RVec3 joltPosition(position.x, position.y + scale.y * 0.5f, position.z);

  BodyCreationSettings generatorSettings(generatorShape, joltPosition, JoltQuat,
                                         EMotionType::Static,
                                         NCL::Physics::Layers::NON_MOVING);
  generatorSettings.mIsSensor = false;
  Body* generatorBody = bodyInterface->CreateBody(generatorSettings);
  bodyInterface->AddBody(generatorBody->GetID(), EActivation::DontActivate);
  generatorEntity.addComponent<JPH::BodyID>(generatorBody->GetID());

  auto lEntity = scene.createEntity("GeneratorLight");
  auto& lT = lEntity.addComponent<components::Transform>();
  lT.getLocalMut().SetPosition({0, 4.0f, 0});
  lT.setParent(generatorEntity);
  lEntity.addComponent<components::PointLight>(color, 10.0f, 10.0f);

  generatorEntity.addComponent<NetworkObj>();
  generatorEntity.getComponents<NetworkObj>().mesh = MeshType::Cube;
}

void TestGame::SpawnPressurePlates(const std::string pressurePlateName,
                                   const Vector3& position,
                                   const Vector3& scale,
                                   const Vector3& rotation,
                                   float weightThreshold, bool isRepeatable,
                                   int outputSignalID, Vector4 color) {
  auto pressurePlateEntity = scene.createEntity(pressurePlateName);

  Quaternion nclQuat =
      Quaternion::EulerAnglesToQuaternion(rotation.x, rotation.y, rotation.z);

  auto& pressurePlateTransform =
      pressurePlateEntity.addComponent<components::Transform>();
  pressurePlateTransform.getLocalMut()
      .SetPosition(position)
      .SetScale(scale)
      .SetOrientation(nclQuat);
  pressurePlateEntity.addComponent<components::PressurePlateComponent>(
      components::PressurePlateComponent{
          .state = components::PressurePlateState::Inactive,
          .signalID = outputSignalID,
          .weightThreshold = weightThreshold,
          .isRepeatable = isRepeatable,
          .isPressed = false,
      });
  pressurePlateEntity.addComponent<Rendering::Mesh>(cubeMesh);
  pressurePlateEntity.addComponent<components::Color>(color);
  pressurePlateEntity.addComponent<Events::NeedsUpdateTag>();
  BoxShapeSettings pressurePlateShapeSettings(
      Vec3(0.5f * scale.x, 0.1f * scale.y, 0.5f * scale.z));
  ShapeSettings::ShapeResult pressurePlateShapeResult =
      pressurePlateShapeSettings.Create();
  ShapeRefC pressurePlateShape = pressurePlateShapeResult.Get();
  Quat JoltQuat(nclQuat.x, nclQuat.y, nclQuat.z, nclQuat.w);

  RVec3 joltPosition(position.x, position.y + scale.y * 0.5f, position.z);

  BodyCreationSettings pressurePlateSettings(pressurePlateShape, joltPosition,
                                             JoltQuat, EMotionType::Static,
                                             NCL::Physics::Layers::NON_MOVING);
  pressurePlateSettings.mIsSensor = true;

  Body* pressurePlateBody = bodyInterface->CreateBody(pressurePlateSettings);
  bodyInterface->AddBody(pressurePlateBody->GetID(), EActivation::DontActivate);
  pressurePlateEntity.addComponent<JPH::BodyID>(pressurePlateBody->GetID());

  pressurePlateEntity.addComponent<NetworkObj>();
  pressurePlateEntity.getComponents<NetworkObj>().mesh = MeshType::Cube;
}

void TestGame::SpawnButtons(const std::string& buttonName,
                            const Vector3& position, const Vector3& scale,
                            const Vector3& rotation, bool isRepeatable,
                            int outputSignalID, Vector4 color) {
  auto buttonEntity = scene.createEntity(buttonName);

  Quaternion nclQuat =
      Quaternion::EulerAnglesToQuaternion(rotation.x, rotation.y, rotation.z);

  buttonEntity.addComponent<components::Transform>()
      .getLocalMut()
      .SetPosition(position)
      .SetScale(scale)
      .SetOrientation(nclQuat);
  buttonEntity.addComponent<components::ButtonComponent>(
      components::ButtonComponent{.state = components::ButtonState::Inactive,
                                  .signalID = outputSignalID,
                                  .isRepeatable = isRepeatable});
  buttonEntity.addComponent<Rendering::Mesh>(cubeMesh);
  buttonEntity.addComponent<components::Color>(color);
  buttonEntity.addComponent<Events::NeedsUpdateTag>();
  BoxShapeSettings buttonShapeSettings(
      Vec3(0.5f * scale.x, 0.1f * scale.y, 0.5f * scale.z));
  ShapeSettings::ShapeResult buttonShapeResult = buttonShapeSettings.Create();
  ShapeRefC buttonShape = buttonShapeResult.Get();

  Quat JoltQuat(nclQuat.x, nclQuat.y, nclQuat.z, nclQuat.w);

  RVec3 joltPosition(position.x, position.y + scale.y * 0.5f, position.z);

  BodyCreationSettings buttonSettings(buttonShape, joltPosition, JoltQuat,
                                      EMotionType::Static,
                                      NCL::Physics::Layers::NON_MOVING);
  buttonSettings.mIsSensor = true;

  Body* buttonBody = bodyInterface->CreateBody(buttonSettings);
  bodyInterface->AddBody(buttonBody->GetID(), EActivation::DontActivate);
  buttonEntity.addComponent<JPH::BodyID>(buttonBody->GetID());

  buttonEntity.addComponent<NetworkObj>();
  buttonEntity.getComponents<NetworkObj>().mesh = MeshType::Cube;
}

void TestGame::SpawnPlatforms(const std::string& platformName,
                              const Vector3& position, const Vector3& scale,
                              const Vector3& rotation, bool isFixed,
                              float speed, std::vector<Vector3> waypoints,
                              bool loop, bool pingpong, bool forward,
                              bool hasPower, std::vector<int> powerIDs,
                              int signalNums, Vector4 color) {
  auto platformEntity = scene.createEntity(platformName);
  Quaternion nclQuat =
      Quaternion::EulerAnglesToQuaternion(rotation.x, rotation.y, rotation.z);
  auto& platformTransform =
      platformEntity.addComponent<components::Transform>();
  platformTransform.getLocalMut()
      .SetPosition(position)
      .SetScale(scale)
      .SetOrientation(nclQuat);
  platformEntity.addComponent<components::PlatformComponent>(
      components::PlatformComponent{
          .state = components::PlatformState::Inactive,
          .mode = isFixed ? components::PlatformMovementMode::FixedTrack
                          : components::PlatformMovementMode::PlayerControlled,
          .currentPosition = position,
          .speed = speed,
          .waypoints = waypoints,
          .loop = loop,
          .pingPong = pingpong,
          .forward = forward,
          .hasPower = hasPower,
          .powerSignalIDs = powerIDs,
          .requiredSignals = signalNums,

      });
  platformEntity.addComponent<Rendering::Mesh>(cubeMesh);
  platformEntity.addComponent<components::Color>(color);
  platformEntity.addComponent<Events::NeedsUpdateTag>();
  BoxShapeSettings platformShapeSettings(
      Vec3(0.5f * scale.x, 0.5f * scale.y, 0.5f * scale.z));

  ShapeSettings::ShapeResult platformShapeResult =
      platformShapeSettings.Create();
  ShapeRefC platformShape = platformShapeResult.Get();
  Quat JoltQuat(nclQuat.x, nclQuat.y, nclQuat.z, nclQuat.w);
  RVec3 joltPosition(position.x, position.y + scale.y * 0.5f, position.z);
  BodyCreationSettings platformSettings(platformShape, joltPosition, JoltQuat,
                                        EMotionType::Kinematic,
                                        NCL::Physics::Layers::NON_MOVING);
  platformSettings.mOverrideMassProperties =
      EOverrideMassProperties::CalculateInertia;
  platformSettings.mMassPropertiesOverride.mMass = 100.0f;
  platformSettings.mGravityFactor = 0.0f;
  Body* platformBody = bodyInterface->CreateBody(platformSettings);
  bodyInterface->AddBody(platformBody->GetID(), EActivation::Activate);
  platformEntity.addComponent<JPH::BodyID>(platformBody->GetID());

  platformEntity.addComponent<NetworkObj>();
  platformEntity.getComponents<NetworkObj>().mesh = MeshType::Cube;
}

void TestGame::SpawnCables(const std::string& cableName,
                           const Vector3& startPos, const Vector3& endPos,
                           int cableID, int powerSignalID, float interactRange,
                           bool isActive, Vector4 color) {
  // Start Node
  auto startNode = scene.createEntity(cableName + "_StartNode");
  startNode.addComponent<components::Transform>()
      .getLocalMut()
      .SetPosition(startPos)
      .SetScale({0.5f, 0.5f, 0.5f});
  startNode.addComponent<components::CableNodeComponent>(cableID,
                                                         0); // nodeID, cableID
  startNode.addComponent<Rendering::Mesh>(sphereMesh);
  startNode.addComponent<components::Color>(color);

  // End Node
  auto endNode = scene.createEntity(cableName + "_EndNode");
  endNode.addComponent<components::Transform>()
      .getLocalMut()
      .SetPosition(endPos)
      .SetScale({0.5f, 0.5f, 0.5f});
  endNode.addComponent<components::CableNodeComponent>(cableID, 1);
  endNode.addComponent<Rendering::Mesh>(sphereMesh);
  endNode.addComponent<components::Color>(color);

  // Cable Entity
  auto cableEntity = scene.createEntity(cableName);

  Vector3 midPoint = (startPos + endPos) * 0.5f;
  cableEntity.addComponent<components::Transform>().getLocalMut().SetPosition(
      midPoint);

  cableEntity.addComponent<components::CableComponent>(
      components::CableComponent{.isActive = isActive,
                                 .powerSignalID = powerSignalID,
                                 .cableID = cableID,
                                 .startNodeEntity = startNode.getHandle(),
                                 .endNodeEntity = endNode.getHandle(),
                                 .interactRange = interactRange});

  cableEntity.addComponent<Events::NeedsUpdateTag>();
  // startNode physics body
  ShapeRefC sphereShape = new SphereShape(0.5f);
  BodyCreationSettings startsettings(
      sphereShape, RVec3(startPos.x, startPos.y, startPos.z), Quat::sIdentity(),
      EMotionType::Static, NCL::Physics::Layers::NON_MOVING);
  startsettings.mIsSensor = true;
  Body* startbody = bodyInterface->CreateBody(startsettings);
  bodyInterface->AddBody(startbody->GetID(), EActivation::DontActivate);
  startNode.addComponent<JPH::BodyID>(startbody->GetID());
  // endNode physics body
  BodyCreationSettings endsettings(
      sphereShape, RVec3(endPos.x, endPos.y, endPos.z), Quat::sIdentity(),
      EMotionType::Static, NCL::Physics::Layers::NON_MOVING);
  endsettings.mIsSensor = true;
  Body* endbody = bodyInterface->CreateBody(endsettings);
  bodyInterface->AddBody(endbody->GetID(), EActivation::DontActivate);
  endNode.addComponent<JPH::BodyID>(endbody->GetID());

  endNode.addComponent<NetworkObj>();
  endNode.getComponents<NetworkObj>().mesh = MeshType::Sphere;

  startNode.addComponent<NetworkObj>();
  startNode.getComponents<NetworkObj>().mesh = MeshType::Sphere;

  ECS_INFO("Spawned Cable {} with Nodes at {} and {}", cableName,
           (int)startNode.getHandle(), (int)endNode.getHandle());
}

void TestGame::SpawnPools(const std::string& poolName, const Vector3& position,
                          const Vector3& scale, float damagePerSecond,
                          std::vector<int> powerIDs, int requiredSignals,
                          bool isActive, Vector4 color) {
  auto poolEntity = scene.createEntity(poolName);

  auto& poolTransform = poolEntity.addComponent<components::Transform>();
  poolTransform.getLocalMut().SetPosition(position).SetScale(scale);

  poolEntity.addComponent<components::PoolsComponent>(
      components::PoolsComponent{
          .state = isActive ? components::PoolState::Active
                            : components::PoolState::Inactive,
          .hasPower = isActive,
          .powerSignalIDs = powerIDs,
          .requiredSignals = requiredSignals,
          .damagePerSecond = damagePerSecond,
      });

  poolEntity.addComponent<Rendering::Mesh>(cubeMesh);
  poolEntity.addComponent<components::Color>(color);
  poolEntity.addComponent<Events::NeedsUpdateTag>();

  BoxShapeSettings poolShapeSettings(
      Vec3(0.5f * scale.x, 0.5f * scale.y, 0.5f * scale.z));
  ShapeSettings::ShapeResult poolShapeResult = poolShapeSettings.Create();
  ShapeRefC poolShape = poolShapeResult.Get();

  RVec3 joltPosition(position.x, position.y, position.z);

  BodyCreationSettings poolSettings(poolShape, joltPosition, Quat::sIdentity(),
                                    EMotionType::Static,
                                    NCL::Physics::Layers::NON_MOVING);
  poolSettings.mIsSensor = true;

  Body* poolBody = bodyInterface->CreateBody(poolSettings);
  bodyInterface->AddBody(poolBody->GetID(), EActivation::DontActivate);

  poolEntity.addComponent<JPH::BodyID>(poolBody->GetID());

  poolEntity.addComponent<NetworkObj>();
  poolEntity.getComponents<NetworkObj>().mesh = MeshType::Cube;

  ECS_INFO("Spawned Pool ", poolName, " at position ", format_as(position),
           ",damage ", damagePerSecond);
}

void TestGame::SpawnEnemies(const std::vector<EnemySpawnConfig>& enemyConfigs) {
  // Initialize enemy system
  enemySystem = std::make_unique<EnemySystem>(scene, *bodyInterface, physics,
                                              navMesh.get());

  // Register destroy callback so host can broadcast destroy packets
  if (enemySystem) {
    enemySystem->SetEnemyDestroyCallback([this](int networkID) {
      if (netcode && mode == NetworkRole::Host) {
        netcode->BroadcastDestroy(networkID);
      }
    });
  }

  // Collect both player handles
  std::vector<ecs::EntityHandle> playerHandles;
  if (zeta && zeta->GetEntity().isValid()) {
    playerHandles.push_back(zeta->GetEntity().getHandle());
  }
  if (theta && theta->GetEntity().isValid()) {
    playerHandles.push_back(theta->GetEntity().getHandle());
  }

  for (const auto& config : enemyConfigs) {
    // Spawn enemy through the system
    auto enemy = enemySystem->SpawnEnemyOfType(
        config.enemyType, config.spawnPosition, config.patrolPointA,
        config.patrolPointB, playerHandles);

    // Add mesh
    enemy.addComponent<Rendering::Mesh>(capsuleMesh);

    // Create physics body
    BodyCreationSettings enemySettings(
        new CapsuleShape(0.4f, 0.75f),
        RVec3(config.spawnPosition.x, config.spawnPosition.y,
              config.spawnPosition.z),
        Quat::sIdentity(), EMotionType::Dynamic, NCL::Physics::Layers::MOVING);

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

    enemy.addComponent<NetworkObj>();
    enemy.getComponents<NetworkObj>().mesh = MeshType::Capsule;
  }
}

void TestGame::SpawnCube(const std::string& name, const Vector3& position,
                         const Vector3& scale, const Vector3& rotation,
                         const Vector4& color, bool isStatic) {
  auto e = scene.createEntity(name);

  Quaternion nclQuat =
      Quaternion::EulerAnglesToQuaternion(rotation.x, rotation.y, rotation.z);

  auto& t = e.addComponent<components::Transform>();
  t.getLocalMut().SetPosition(position).SetScale(scale).SetOrientation(nclQuat);

  e.addComponent<Rendering::Mesh>(cubeMesh);
  e.addComponent<components::Color>(color);
  BoxShapeSettings cubeShapeSettings(
      Vec3(scale.x * 0.5f, scale.y * 0.5f, scale.z * 0.5f));
  cubeShapeSettings.SetEmbedded();
  ShapeSettings::ShapeResult cubeShapeResult = cubeShapeSettings.Create();
  ShapeRefC cubeShape = cubeShapeResult.Get();

  Quat joltQuat(nclQuat.x, nclQuat.y, nclQuat.z, nclQuat.w);
  RVec3 joltPos(position.x, position.y, position.z);

  EMotionType motionType =
      isStatic ? EMotionType::Static : EMotionType::Dynamic;
  ObjectLayer layer = isStatic ? NCL::Physics::Layers::NON_MOVING
                               : NCL::Physics::Layers::MOVING;

  BodyCreationSettings cubeSettings(cubeShape, joltPos, joltQuat, motionType,
                                    layer);

  if (!isStatic) {
    cubeSettings.mOverrideMassProperties =
        EOverrideMassProperties::CalculateInertia;
    cubeSettings.mMassPropertiesOverride.mMass = scale.x * scale.y * scale.z;
    cubeSettings.mGravityFactor = settings::World::ObjectGravityScale;
    cubeSettings.mAllowSleeping = false;
  }

  Body* body = bodyInterface->CreateBody(cubeSettings);
  if (isStatic) {
    bodyInterface->AddBody(body->GetID(), EActivation::DontActivate);
  } else {
    bodyInterface->AddBody(body->GetID(), EActivation::Activate);
    bodyInterface->ActivateBody(body->GetID());
  }
  e.addComponent<JPH::BodyID>(body->GetID());

  e.addComponent<NetworkObj>();
  e.getComponents<NetworkObj>().mesh = MeshType::Cube;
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
    e.addComponent<components::NetworkObj>();
    e.getComponents<components::NetworkObj>().mesh = MeshType::Cube;

    BoxShapeSettings cubeShapeSettings(
        Vec3(size * 0.5f, size * 0.5f, size * 0.5f));
    cubeShapeSettings.SetEmbedded();

    ShapeSettings::ShapeResult cubeShapeResult = cubeShapeSettings.Create();
    ShapeRefC cubeShape = cubeShapeResult.Get();
    BodyCreationSettings cubeSettings(cubeShape, RVec3(x, groundY, z),
                                      Quat::sIdentity(), EMotionType::Dynamic,
                                      NCL::Physics::Layers::MOVING);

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

    BodyCreationSettings sphereSettings(
        new SphereShape(radius), RVec3(x, groundY, z), Quat::sIdentity(),
        EMotionType::Dynamic, NCL::Physics::Layers::MOVING);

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

    e.addComponent<components::NetworkObj>();
    e.getComponents<components::NetworkObj>().mesh = MeshType::Sphere;
  }
}

void TestGame::UpdateParticles(float dt) {
  if (!activeCharacter || !activeCharacter->GetEntity().isValid())
    return;
  if (!activeCharacter->GetEntity()
           .hasAllComponents<components::ParticleEmitter>())
    return;

  auto& emitter =
      activeCharacter->GetEntity().getComponents<components::ParticleEmitter>();
  auto playerPos = activeCharacter->GetEntity()
                       .getComponents<components::Transform>()
                       .getLocal()
                       .GetPosition();

  JPH::BodyID playerBodyID =
      activeCharacter->GetEntity().getComponents<JPH::BodyID>();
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
          EMotionType::Dynamic, NCL::Physics::Layers::MOVING);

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
  if (!activeCharacter || !activeCharacter->GetEntity().isValid() ||
      !cameraEntity.isValid())
    return;

  auto playerPos = activeCharacter->GetEntity()
                       .getComponents<components::Transform>()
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

void TestGame::DrawNavigationMesh() {
  if (!navMesh || !SHOW_NAV_MESH_DEBUG)
    return;

  const auto& triangles = navMesh->GetAllTris();
  const auto& vertices = navMesh->GetAllVerts();

  float yOffset = 0.15f;

  bool drawEdges = false;     // Triangle edges
  bool drawCentroids = true;  // Centroid markers
  bool drawNeighbors = false; // Neighbor connections (can be cluttered)
  bool drawVertices = true;   // Vertex markers (can be cluttered)

  for (const auto& tri : triangles) {
    Vector3 v0 = vertices[tri.indices[0]];
    Vector3 v1 = vertices[tri.indices[1]];
    Vector3 v2 = vertices[tri.indices[2]];

    v0.y += yOffset;
    v1.y += yOffset;
    v2.y += yOffset;

    if (drawEdges) {
      Debug::DrawLine(v0, v1, Debug::GREEN);
      Debug::DrawLine(v1, v2, Debug::GREEN);
      Debug::DrawLine(v2, v0, Debug::GREEN);
    }

    if (drawCentroids) {
      Vector3 centroid = tri.centroid;
      centroid.y += yOffset;

      float crossSize = 0.3f;
      Debug::DrawLine(centroid + Vector3(-crossSize, 0, 0),
                      centroid + Vector3(crossSize, 0, 0), Debug::YELLOW);
      Debug::DrawLine(centroid + Vector3(0, 0, -crossSize),
                      centroid + Vector3(0, 0, crossSize), Debug::YELLOW);
    }

    if (drawNeighbors) {
      Vector3 centroid = tri.centroid;
      centroid.y += yOffset;

      for (int i = 0; i < 3; ++i) {
        if (tri.neighbours[i] != nullptr) {
          Vector3 neighborCentroid = tri.neighbours[i]->centroid;
          neighborCentroid.y += yOffset;
          Debug::DrawLine(centroid, neighborCentroid, Debug::CYAN);
        }
      }
    }
  }

  if (drawVertices) {
    for (const auto& vert : vertices) {
      Vector3 v = vert;
      v.y += yOffset;

      float size = 0.15f;
      Debug::DrawLine(v + Vector3(-size, 0, 0), v + Vector3(size, 0, 0),
                      Debug::MAGENTA);
      Debug::DrawLine(v + Vector3(0, -size, 0), v + Vector3(0, size, 0),
                      Debug::MAGENTA);
      Debug::DrawLine(v + Vector3(0, 0, -size), v + Vector3(0, 0, size),
                      Debug::MAGENTA);
    }
  }
}

void TestGame::ResetLevel() {
  zetaExited = false;
  thetaExited = false;

  accumulator = 0.0f;
  damageCooldown = 0.0f;

  scene.clear();
  enemySystem.reset();
  navMesh.reset();

  activeCharacter = nullptr;
  zeta.reset();
  theta.reset();

  InitWorld();

  if (netcode && mode == NetworkRole::Host) {
    netcode->SetPlayerCharacters(zeta.get(), theta.get());
    if (zeta)
      zeta->SetNetcode(netcode.get());
  }

  ScoreHUD::SetPlayerInfo(playerName, CharacterNameForChoice(characterChoice));
  ScoreHUD::BeginLevel(LevelNameForState(currentState));
}

void TestGame::UpdateGame(float dt) {
  if (pendingLevelSwitch) {
    ApplyPendingLevelSwitch();
  }

#ifndef NDEBUG // If we're in debug mode, we can just press 0 to switch
  if (const Keyboard* kb = Window::GetKeyboard();
      kb && kb->KeyPressed(KeyCodes::NUM0) && mode != NetworkRole::Client) {
    NCL_DEBUG("TestGame: Pressed 0, advancing to next level early.");
    GameState next = GameState::MainMenu;
    if (currentState == GameState::TestLevel1) {
      next = GameState::TestLevel2;
    } else if (currentState == GameState::TestLevel2) {
      next = GameState::TestLevel3;
    }

    if (next == GameState::MainMenu) {
      nextStateRequest = GameState::MainMenu;
    } else {
      if (netcode && mode == NetworkRole::Host) {
        netcode->BroadcastLevelChange((int)next);
      }
      QueueLevelSwitch(next);
    }
  }
#endif

  if (nextStateRequest != currentState &&
      nextStateRequest != GameState::Playing &&
      nextStateRequest != GameState::MainMenu) {
    static int loadingFrame = 0;
    if (loadingFrame == 0) {
      Debug::Print("LOADING NEXT LEVEL...", Vector2(30, 50), Debug::CYAN);
      Debug::Print("PLEASE WAIT...", Vector2(35, 55), Debug::WHITE);
      ECS_INFO("Loading");
      loadingFrame = 1;
      return;
    }
    if (loadingFrame == 1) {
      currentState = nextStateRequest;
      InitWorld();
      loadingFrame = 0;
      return;
    }
  }
  if (zeta && zeta->GetHealth() <= 0.0f ||
      theta && theta->GetHealth() <= 0.0f) {
    if (zeta && zeta->GetHealth() <= 0.0f) {
      ImVec4 zetaCol = ImVec4(settings::Zeta::Color.x, settings::Zeta::Color.y,
                              settings::Zeta::Color.z, 1.0f);
      menu.AddNotification({"Zeta died! Resetting level...", 5.0f, zetaCol});
    } else {
      ImVec4 thetaCol =
          ImVec4(settings::Theta::Color.x, settings::Theta::Color.y,
                 settings::Theta::Color.z, 1.0f);
      menu.AddNotification({"Theta died! Resetting level...", 5.0f, thetaCol});
    }
    ECS_INFO("bodies nums:{}", physics.GetNumBodies());
    ResetLevel();

    return;
  }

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

  switch (mode) {
  case NetworkRole::Host:
    if (!paused && IsNetworkValid()) {
      if (activeCharacter)
        activeCharacter->HandleInput(dt);
    }

    if (zeta)
      zeta->Update(dt);
    if (theta) {
      theta->Update(dt);
      theta->CheckPressurePlates();
    }

    accumulator += dt;
    while (accumulator >= fixedTimestep) {
      physics.Update(fixedTimestep, cCollisionSteps, &tempAllocator,
                     &jobSystem);
      accumulator -= fixedTimestep;
    }
    NCL::Physics::SyncPhysicsToTransforms(accumulator, scene, physics, mode);
    break;

  case NetworkRole::Client:
    if (theta) {
      theta->Update(dt);
      theta->CheckPressurePlates();
    }
    break;

  case NetworkRole::None:
    if (!paused) {
      if (activeCharacter)
        activeCharacter->HandleInput(dt);
      if (zeta)
        zeta->Update(dt);
      if (theta) {
        theta->Update(dt);
        theta->CheckPressurePlates();
      }
      accumulator += dt;
      while (accumulator >= fixedTimestep) {
        physics.Update(fixedTimestep, cCollisionSteps, &tempAllocator,
                       &jobSystem);
        accumulator -= fixedTimestep;
      }
      NCL::Physics::SyncPhysicsToTransforms(accumulator, scene, physics, mode);
    }
    break;
  }

  damageCooldown = (damageCooldown > 0.0f) ? damageCooldown - dt : 0.0f;

  UpdateParticles(dt);

  if (enemySystem) {
    enemySystem->UpdateEnemies(dt);
  }

  // Draw navigation mesh visualization
  DrawNavigationMesh();
  UpdateCamera(dt);

  Debug::DrawLine(Vector3(0, 0, 0), Vector3(0, 20, 0), Debug::RED);
  // Puzzle Systems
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
  if (cableSystem) {
    cableSystem->Update(dt);
  }
  if (poolsSystem) {
    poolsSystem->Update(dt);
  }

  // HUD
  const char* inputStr =
      (activeInput == InputDevice::Gamepad) ? "Gamepad" : "Keyboard";
  Debug::Print(std::string("Input: ") + inputStr, Vector2(5, 5), Debug::WHITE);
  Debug::Print("WASD: Move | Space: Jump | Gamepad: LStick+A", Vector2(5, 10),
               Debug::WHITE);

  if (activeCharacter && activeCharacter->GetEntity().isValid()) {
    auto pos = activeCharacter->GetEntity()
                   .getComponents<components::Transform>()
                   .getLocal()
                   .GetPosition();
  }

  float zH = (zeta) ? zeta->GetHealth() : 0.0f;
  float zMax = (zeta) ? zeta->GetMaxHealth() : 100.0f;
  float tH = (theta) ? theta->GetHealth() : 0.0f;
  float tMax = (theta) ? theta->GetMaxHealth() : 100.0f;

  // If running as host, broadcast player health values so clients can show
  // accurate HUD
  if (mode == NetworkRole::Host && netcode) {
    if (zeta && zeta->GetEntity().isValid() &&
        zeta->GetEntity().hasAllComponents<components::NetworkObj>()) {
      int netID =
          zeta->GetEntity().getComponents<components::NetworkObj>().networkID;
      netcode->BroadcastPlayerHealth(netID, zH, zMax);
    }
    if (theta && theta->GetEntity().isValid() &&
        theta->GetEntity().hasAllComponents<components::NetworkObj>()) {
      int netID =
          theta->GetEntity().getComponents<components::NetworkObj>().networkID;
      netcode->BroadcastPlayerHealth(netID, tH, tMax);
    }
  }

  // If on client and zeta/theta pointers are null, use remotePlayerHealth map
  // to display values.
  if (!zeta || !zeta->IsValid()) {
    // attempt to get by networkID (if we know it)
    if (zetaEntity.isValid() &&
        zetaEntity.hasAllComponents<components::NetworkObj>()) {
      int zid = zetaEntity.getComponents<components::NetworkObj>().networkID;
      if (remotePlayerHealth.find(zid) != remotePlayerHealth.end()) {
        auto pr = remotePlayerHealth[zid];
        zH = pr.first;
        zMax = pr.second;
      }
    }
  }
  if (!theta || !theta->IsValid()) {
    if (thetaEntity.isValid() &&
        thetaEntity.hasAllComponents<components::NetworkObj>()) {
      int tid = thetaEntity.getComponents<components::NetworkObj>().networkID;
      if (remotePlayerHealth.find(tid) != remotePlayerHealth.end()) {
        auto pr = remotePlayerHealth[tid];
        tH = pr.first;
        tMax = pr.second;
      }
    }
  }

  ScoreHUD::SetPlayerHealths(zH, zMax, tH, tMax);

  if (!paused) {
    ScoreHUD::Update(dt);
    ScoreHUD::Render();
  }
}
// == Spawn Wall ===============================================================

void TestGame::SpawnWall(const Vector3& startPos, const Vector3& endPos,
                         float height, float thickness) {
  Vector3 wallDir = endPos - startPos;
  float wallLength = Maths::Vector::Length(wallDir);
  wallDir /= wallLength;

  uint32_t wallSegments = std::ceil(wallLength);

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
  t.getLocalMut().SetPosition(wallCenter).SetOrientation(orientation);
  for (int i = -wallLength / 2; i < wallLength / 2; i++) {
    auto segmentPos = Vector3(i + 0.5f, 0, thickness * 2);
    Vector3 scale{1.f, height / 6, thickness * 2};
    auto segment = scene.createEntity("WallSegment");
    auto& t = segment.addComponent<components::Transform>();
    t.setParent(e);
    t.getLocalMut().SetPosition(segmentPos).SetScale(scale);
    segment.addComponent<Rendering::Mesh>(sanctum.straight);
    segment.addComponent<Rendering::Material>(sanctum.wallMat);
    auto backSeg = scene.createEntity("WallSegmentBack");
    auto& t2 = backSeg.addComponent<components::Transform>();
    segmentPos.z = -segmentPos.z;
    t2.setParent(e);
    t2.getLocalMut()
        .SetPosition(segmentPos)
        .SetOrientation(Quaternion::EulerAnglesToQuaternion(0, 180, 0))
        .SetScale(scale);
    backSeg.addComponent<Rendering::Mesh>(sanctum.straight);
    backSeg.addComponent<Rendering::Material>(sanctum.wallMat);
  }

  BoxShapeSettings wallShapeSettings(
      Vec3(wallLength * 0.5f, height * 0.5f, thickness * 0.5f));
  wallShapeSettings.SetEmbedded();
  ShapeSettings::ShapeResult wallShapeResult = wallShapeSettings.Create();

  JPH::Quat jphRot(orientation.x, orientation.y, orientation.z, orientation.w);

  BodyCreationSettings wallSettings(
      wallShapeResult.Get(), RVec3(wallCenter.x, wallCenter.y, wallCenter.z),
      jphRot, EMotionType::Static, NCL::Physics::Layers::NON_MOVING);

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

  int nextNetworkID = 0;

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
      EMotionType::Static, NCL::Physics::Layers::NON_MOVING);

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
  // Spawn characters via OOP classes
  if (mode != NetworkRole::Client) {
    zeta = std::make_unique<ZetaCharacter>(
        scene, physics, *bodyInterface,
        [&](ecs::Entity& e) {
          e.addComponent<Rendering::Mesh>(sanctum.roleT);
          e.addComponent<Rendering::Material>(sanctum.roleTMat);
          e.addComponent<components::Animation>(sanctum.roleTAnim);
        },
        sphereMesh, Vector2{-12.5f, -10.0f});
    zeta->GetEntity().getComponents<components::NetworkObj>().networkID =
        nextNetworkID++;

    theta = std::make_unique<ThetaCharacter>(
        scene, physics, *bodyInterface,
        [&](ecs::Entity& e) {
          e.addComponent<Rendering::Mesh>(sanctum.roleT);
          e.addComponent<Rendering::Material>(sanctum.roleTMat);
          e.addComponent<components::Animation>(sanctum.roleTAnim);
        },
        Vector2{12.5f, -5.0f});
    theta->GetEntity().getComponents<components::NetworkObj>().networkID =
        nextNetworkID++;

    if (characterChoice == CharacterChoice::Theta) {
      activeCharacter = theta.get();
    } else {
      activeCharacter = zeta.get();
    }
  } else {
    theta = std::make_unique<ThetaCharacter>(
        scene, physics, *bodyInterface,
        [&](ecs::Entity& e) {
          e.addComponent<Rendering::Mesh>(sanctum.roleT);
          e.addComponent<Rendering::Material>(sanctum.roleTMat);
          e.addComponent<components::Animation>(sanctum.roleTAnim);
        },
        Vector2{12.5f, -5.0f});
    activeCharacter = theta.get();
  }

  if (mode != NetworkRole::Client) { // TODO
    // ZETA Exit Door
    SpawnDoors("ZETADoor", {20, 0, 20}, {1, 2, 0.1f},
               {0, 0, 0},   // position, scale, rotation
               true, false, // isExit, isRepeatable
               0, {101}, 1, // playerID, powerIDs, signalNums
               NCL::Maths::Vector4(0.1f, 0.8f, 0.1f, 1.0f)); // color
    // THETA Exit Door
    SpawnDoors("THETADoor", {-20, 0, 20}, {2, 4, 0.1f},
               {0, 0, 0},   // position, scale, rotation
               true, false, // isExit, isRepeatable
               1, {102}, 1, // playerID, powerIDs, signalNums
               NCL::Maths::Vector4(0.1f, 0.8f, 0.1f, 1.0f)); // color
    // Mid Door
    SpawnDoors("MIDDoor", {0, 0, 0}, {1, 2, 0.1f},
               {0, 90, 0},       // position, scale, rotation
               false, false,     // isExit, isRepeatable
               1, {101, 102}, 2, // playerID, powerID, signalNums
               NCL::Maths::Vector4(0.1f, 0.8f, 0.1f, 1.0f)); // color
    // Test Pressure Plate
    SpawnPressurePlates("TestPressurePlate", {5, 0.1f, -10}, {3, 0.2f, 3},
                        {0, 0, 0}, // position, scale, rotation
                        1.0f, false,
                        101, // weightThreshold, isRepeatable, outputSignalID
                        NCL::Maths::Vector4(0.1f, 0.1f, 0.8f, 1.0f)); // color
    // Test Generator
    SpawnGenerators("Generator", {-20, 0.5f, 10}, {2.0f, 2.0f, 2.0f},
                    {0, 0, 0}, // position, scale, rotation
                    102,       // outputID
                    NCL::Maths::Vector4(0.8f, 0.8f, 0.1f, 1.0f)); // color
    // Build signal maps for puzzle elements
    // Load navigation mesh
    navMesh = std::make_unique<NavigationMesh>("NavMesh1",
                                               Vector3(-48.0f, -1.36f, 30.0f));
    navMesh->PrintDebugInfo();

    // SpawnRandomObjects();
    //  Configure enemy spawns for Level 1
    std::vector<EnemySpawnConfig> level1Enemies{
        {
            {-10.0f, 1.0f, 10.0f},  // spawnPosition
            {-15.0f, 1.0f, -15.0f}, // patrolPointA
            {-5.0f, 1.0f, -5.0f},   // patrolPointB
            {EnemyType::Water}      // EnemyType
        },
        {
            {10.0f, 1.0f, 10.0f}, // spawnPosition
            {5.0f, 1.0f, 5.0f},   // patrolPointA
            {15.0f, 1.0f, 15.0f}, // patrolPointB
            {EnemyType::Rock}     // EnemyType
        }};
    SpawnEnemies(level1Enemies);

    auto& ecs = scene.getEcs();
    auto netView = ecs.view<components::NetworkObj>();
    for (auto enttEntity : netView) {
      auto& netObj = ecs.get<components::NetworkObj>(enttEntity);

      if (zeta && enemySystem) {
        zeta->SetEnemySystem(enemySystem.get());
      }
      if (zeta && theta && enemySystem) {
        enemySystem->SetPlayerCharacters(zeta.get(), theta.get());
      }

      auto& ecs = scene.getEcs();
      auto netView = ecs.view<components::NetworkObj>();
      for (auto enttEntity : netView) {
        auto& netObj = ecs.get<components::NetworkObj>(enttEntity);

        if (netObj.networkID == -1) {
          netObj.networkID = nextNetworkID++;
        }
      }
    }

    if (doorSystem) {
      doorSystem->BuildSignalMap();
    }
  }
}

void TestGame::InitLevel_2() {
  scene.clear();
  particles.clear();
  physics.SetGravity(Vec3(0, settings::Physics::Gravity, 0));

  bodyInterface = &physics.GetBodyInterface();

  int nextNetworkID = 0;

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
      EMotionType::Static, NCL::Physics::Layers::NON_MOVING);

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
  SpawnWall({0, 0, settings::World::FloorHalfZ}, {0, 0, 10}, 10.0f, 0.5f);
  // West Middle Walls
  SpawnWall({-settings::World::FloorHalfX, 0, 0}, {0, 0, 0}, 10.0f, 0.5f);
  // Player capsule

  // Spawn characters via OOP classes
  if (mode != NetworkRole::Client) {
    zeta = std::make_unique<ZetaCharacter>(
        scene, physics, *bodyInterface,
        [&](ecs::Entity& e) {
          e.addComponent<Rendering::Mesh>(sanctum.roleT);
          e.addComponent<Rendering::Material>(sanctum.roleTMat);
          e.addComponent<components::Animation>(sanctum.roleTAnim);
        },
        sphereMesh, Vector2{-12.5f, -10.0f});
    zeta->GetEntity().getComponents<components::NetworkObj>().networkID =
        nextNetworkID++;
    auto& zetaEntity = zeta->GetEntity();
    scene.getEcs().emplace<PlayerCharacter*>(zetaEntity.getHandle(),
                                             zeta.get());
    theta = std::make_unique<ThetaCharacter>(
        scene, physics, *bodyInterface,
        [&](ecs::Entity& e) {
          e.addComponent<Rendering::Mesh>(sanctum.roleT);
          e.addComponent<Rendering::Material>(sanctum.roleTMat);
          e.addComponent<components::Animation>(sanctum.roleTAnim);
        },
        Vector2{-12.5f, -5.0f});
    theta->GetEntity().getComponents<components::NetworkObj>().networkID =
        nextNetworkID++;
    auto& thetaEntity = theta->GetEntity();
    scene.getEcs().emplace<PlayerCharacter*>(thetaEntity.getHandle(),
                                             theta.get());
    if (characterChoice == CharacterChoice::Theta) {
      activeCharacter = theta.get();
    } else {
      activeCharacter = zeta.get();
    }
  } else {
    theta = std::make_unique<ThetaCharacter>(
        scene, physics, *bodyInterface,
        [&](ecs::Entity& e) {
          e.addComponent<Rendering::Mesh>(sanctum.roleT);
          e.addComponent<Rendering::Material>(sanctum.roleTMat);
          e.addComponent<components::Animation>(sanctum.roleTAnim);
        },
        Vector2{12.5f, -5.0f});
    activeCharacter = theta.get();
  }

  if (mode != NetworkRole::Client) {
    // ZETA Exit Door
    SpawnDoors("ZETADoor", {20, 0, 20}, {1, 2, 0.1f},
               {0, 0, 0},   // position, scale, rotation
               true, true,  // isExit, isRepeatable
               0, {101}, 1, // playerID, powerIDs, signalNums
               NCL::Maths::Vector4(0.1f, 0.8f, 0.1f, 1.0f)); // color
    // THETA Exit Door
    SpawnDoors("THETADoor", {-20, 0, 20}, {2, 4, 0.1f},
               {0, 0, 0},   // position, scale, rotation
               true, true,  // isExit, isRepeatable
               1, {102}, 1, // playerID, powerIDs, signalNums
               NCL::Maths::Vector4(0.1f, 0.8f, 0.1f, 1.0f)); // color
    // Test Pressure Plate
    SpawnPressurePlates("TestPressurePlate", {12.5f, 0.1f, 5}, {25, 0.2f, 10},
                        {0, 0, 0}, // position, scale, rotation
                        8.0f, false,
                        101, // weightThreshold, isRepeatable, outputSignalID
                        NCL::Maths::Vector4(0.8f, 0.8f, 0.1f, 1.0f)); // color
    // Test Button
    SpawnButtons("TestButton", {-5, 0.1f, 20}, {1, 0.5f, 1},
                 {0, 0, 0}, // position, scale, rotation
                 false,     // isRepeatable
                 102,       // outputSignalID
                 NCL::Maths::Vector4(0.8f, 0.1f, 0.1f, 1.0f)); // color
    // Test Platform
    SpawnPlatforms(
        "TestPlatform", {12.5, 1, 0}, {3, 0.5f, 3}, {0, 0, 0},
        true,                                                    // isFixedTrack
        3.0f, {{12.5f, 1, 0}, {12.5, 1, -12.5f}, {0, 1, -12.5}}, // trackPoints
        false, true, true, // loop,pingpong,forward
        false, {102}, 1,   // haspower, powerIDs, signalNums
        NCL::Maths::Vector4(0.8f, 0.1f, 0.1f, 1.0f)); // color
    // Test Cable
    SpawnCables("TestCable", Vector3(-10, 1, 10), Vector3(-10, 1, -10), 1, 0,
                2.0f, true, Vector4(0, 1, 1, 1));
    // Test Pool
    SpawnPools("TestEvilPool", Vector3(12.5f, 0, -12.5f), Vector3(25, 2, 25),
               20.0f, {}, 0, true,
               NCL::Maths::Vector4(0.2f, 0.5f, 1.0f, 0.6f)); // blue
    // Build signal maps for puzzle elements

    // SpawnRandomObjects();

    navMesh = std::make_unique<NavigationMesh>("NavMesh2",
                                               Vector3(-48.0f, -1.36f, 30.0f));
    navMesh->PrintDebugInfo();

    // Configure enemy spawns for Level 2
    std::vector<EnemySpawnConfig> level2Enemies{
        {
            {-15.0f, 1.0f, -15.0f}, // spawnPosition
            {-20.0f, 1.0f, -20.0f}, // patrolPointA

            {-10.0f, 1.0f, -10.0f}, // patrolPointB
            {EnemyType::Water}      // EnemyType

        },
        {
            {10.0f, 1.0f, 10.0f}, // spawnPosition
            {5.0f, 1.0f, 5.0f},   // patrolPointA
            {15.0f, 1.0f, 15.0f}  // patrolPointB
        }};

    SpawnEnemies(level2Enemies);
    if (zeta && enemySystem) {
      zeta->SetEnemySystem(enemySystem.get());
    }
    if (zeta && theta && enemySystem) {
      enemySystem->SetPlayerCharacters(zeta.get(), theta.get());
    }

    auto& ecs = scene.getEcs();
    auto netView = ecs.view<components::NetworkObj>();
    for (auto enttEntity : netView) {
      auto& netObj = ecs.get<components::NetworkObj>(enttEntity);

      if (netObj.networkID == -1) {
        netObj.networkID = nextNetworkID++;
      }
    }
  }

  if (doorSystem)
    doorSystem->BuildSignalMap();
  if (platformSystem)
    platformSystem->BuildSignalMap();
  if (cableSystem)
    cableSystem->BuildSignalMap();
  if (poolsSystem)
    poolsSystem->BuildSignalMap();
  // SpawnRandomObjects();
}

void TestGame::InitLevel_3() {
  scene.clear();
  particles.clear();
  physics.SetGravity(Vec3(0, settings::Physics::Gravity, 0));

  bodyInterface = &physics.GetBodyInterface();

  int nextNetworkID = 0;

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
      EMotionType::Static, NCL::Physics::Layers::NON_MOVING);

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
  // West Middle Walls
  SpawnWall({-settings::World::FloorHalfX, 0, 0}, {0, 0, 0}, 10.0f, 0.5f);
  // Player capsule
  // Spawn characters via OOP classes

  if (mode != NetworkRole::Client) {
    zeta = std::make_unique<ZetaCharacter>(
        scene, physics, *bodyInterface,
        [&](ecs::Entity& e) {
          e.addComponent<Rendering::Mesh>(sanctum.roleT);
          e.addComponent<Rendering::Material>(sanctum.roleTMat);
          e.addComponent<components::Animation>(sanctum.roleTAnim);
        },
        sphereMesh, Vector2{-12.5f, 10.0f});
    zeta->GetEntity().getComponents<components::NetworkObj>().networkID =
        nextNetworkID++;

    theta = std::make_unique<ThetaCharacter>(
        scene, physics, *bodyInterface,
        [&](ecs::Entity& e) {
          e.addComponent<Rendering::Mesh>(sanctum.roleT);
          e.addComponent<Rendering::Material>(sanctum.roleTMat);
          e.addComponent<components::Animation>(sanctum.roleTAnim);
        },
        Vector2{-12.5f, -5.0f});
    theta->GetEntity().getComponents<components::NetworkObj>().networkID =
        nextNetworkID++;

    if (characterChoice == CharacterChoice::Theta) {
      activeCharacter = theta.get();
    } else {
      activeCharacter = zeta.get();
    }
  } else {
    theta = std::make_unique<ThetaCharacter>(
        scene, physics, *bodyInterface,
        [&](ecs::Entity& e) {
          e.addComponent<Rendering::Mesh>(sanctum.roleT);
          e.addComponent<Rendering::Material>(sanctum.roleTMat);
          e.addComponent<components::Animation>(sanctum.roleTAnim);
        },
        Vector2{12.5f, -5.0f});
    activeCharacter = theta.get();
  }

  if (mode != NetworkRole::Client) {
    // ZETA Exit Door
    SpawnDoors("ZETADoor", {-15, 0, -20}, {1, 2, 0.1f},
               {0, 0, 0},   // position, scale, rotation
               true, true,  // isExit, isRepeatable
               0, {101}, 1, // playerID, powerIDs, signalNums
               NCL::Maths::Vector4(0.1f, 0.8f, 0.1f, 1.0f)); // color
    // THETA Exit Door
    SpawnDoors("THETADoor", {-15, 0, 6}, {2, 4, 0.1f},
               {0, 0, 0},   // position, scale, rotation
               true, true,  // isExit, isRepeatable
               1, {102}, 1, // playerID, powerIDs, signalNums
               NCL::Maths::Vector4(0.1f, 0.8f, 0.1f, 1.0f)); // color
    // Locked Door
    SpawnDoors("Locked_Door", {0, 0, 12.5f}, {25, 5, 0.1f},
               {0, 90, 0},       // position, scale, rotation
               true, true,       // isExit, isRepeatable
               2, {101, 102}, 2, // playerID, powerIDs, signalNums
               NCL::Maths::Vector4(0.1f, 0.1f, 0.8f, 1.0f)); // color
    // Generator
    SpawnGenerators("Generator", {-12.5f, 0.5f, 20}, {2.0f, 2.0f, 2.0f},
                    {0, 0, 0}, // position, scale, rotation
                    101,       // outputID
                    NCL::Maths::Vector4(0.8f, 0.8f, 0.1f, 1.0f)); // color
    // Pressure Plate
    SpawnPressurePlates("Level_3_PressurePlate", {12.5f, 0.1f, -5},
                        {5, 0.2f, 5}, {0, 0, 0}, // position, scale, rotation
                        8.0f, true,
                        102, // weightThreshold, isRepeatable, outputSignalID
                        NCL::Maths::Vector4(0.8f, 0.8f, 0.1f, 1.0f)); // color
    // Rising platform
    SpawnPlatforms("Rising_Platform", {12.5, 10, 0}, {3, 0.5f, 3}, {0, 0, 0},
                   true,                                   // isFixedTrack
                   3.0f, {{12.5f, 10, 0}, {12.5, 0.5, 0}}, // trackPoints
                   false, false, true, // loop,pingpong,forward
                   false, {102}, 1,    // haspower, powerIDs, signalNums
                   NCL::Maths::Vector4(0.8f, 0.1f, 0.1f, 1.0f)); // color
    // Cube on a platform
    SpawnCube("CubeOnPlatform", {12.5f, 12.5f, 0}, {3, 3, 3}, {0, 0, 0},
              NCL::Maths::Vector4(0.8f, 0.1f, 0.8f, 1.0f), // color
              false);                                      // isStatic

    // systems signal map

    navMesh = std::make_unique<NavigationMesh>("NavMesh3",
                                               Vector3(-48.0f, -1.36f, 30.0f));
    navMesh->PrintDebugInfo();

    // Configure enemy spawns for Level 3
    std::vector<EnemySpawnConfig> level3Enemies{
        {

            {-15.0f, 1.0f, 15.0f}, // spawnPosition
            {-20.0f, 1.0f, 10.0f}, // patrolPointA
            {-10.0f, 1.0f, 20.0f}, // patrolPointB
            {EnemyType::Water}     // EnemyType
        },
        {
            {15.0f, 1.0f, -15.0f}, // spawnPosition
            {20.0f, 1.0f, -20.0f}, // patrolPointA
            {10.0f, 1.0f, -10.0f}, // patrolPointB
            {EnemyType::Rock}      // EnemyType
        }};
    SpawnEnemies(level3Enemies);
    if (zeta && enemySystem) {
      zeta->SetEnemySystem(enemySystem.get());
    }
    if (zeta && theta && enemySystem) {
      enemySystem->SetPlayerCharacters(zeta.get(), theta.get());
    }

    auto& ecs = scene.getEcs();

    auto netView = ecs.view<components::NetworkObj>();
    for (auto enttEntity : netView) {
      auto& netObj = ecs.get<components::NetworkObj>(enttEntity);
      if (netObj.networkID == -1) {
        netObj.networkID = nextNetworkID++;
      }
    }
  }

  if (doorSystem)
    doorSystem->BuildSignalMap();
  if (platformSystem)
    platformSystem->BuildSignalMap();
}

InputTracker TestGame::GatherInputs() {
  InputTracker inputs{};

  if (!activeCharacter || !activeCharacter->IsValid()) {
    return inputs;
  }

  inputs.player1 = (activeCharacter == zeta.get());

  const Keyboard* kb = Window::GetKeyboard();
  if (kb) {
    // Movement input
    if (kb->KeyDown(KeyCodes::W))
      inputs.moveZ += 1.0f;
    if (kb->KeyDown(KeyCodes::S))
      inputs.moveZ -= 1.0f;
    if (kb->KeyDown(KeyCodes::A))
      inputs.moveX -= 1.0f;
    if (kb->KeyDown(KeyCodes::D))
      inputs.moveX += 1.0f;

    inputs.jump = inputs.jump || kb->KeyDown(KeyCodes::SPACE);
    inputs.f = inputs.f || kb->KeyDown(KeyCodes::F);
    inputs.q = inputs.q || kb->KeyDown(KeyCodes::E) || kb->KeyDown(KeyCodes::Q);
  }

#ifdef _WIN32
  // XInput (Xbox/PC controllers)
  {
    XINPUT_STATE state{};
    if (XInputGetState(0, &state) == ERROR_SUCCESS) {
      const WORD buttons = state.Gamepad.wButtons;
      inputs.jump = inputs.jump || (buttons & XINPUT_GAMEPAD_A);
      inputs.f = inputs.f || (buttons & XINPUT_GAMEPAD_X);
      inputs.q = inputs.q || (buttons & XINPUT_GAMEPAD_B);
      const SHORT lx = state.Gamepad.sThumbLX;
      const SHORT ly = state.Gamepad.sThumbLY;
      const SHORT deadzone = XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE;
      if (std::abs(lx) > deadzone) {
        inputs.moveX += static_cast<float>(lx) / 32767.0f;
      }
      if (std::abs(ly) > deadzone) {
        inputs.moveZ += static_cast<float>(ly) / 32767.0f;
      }
    }
  }
#endif

#ifdef _PS5
  {
    auto win = static_cast<NCL::PS5::PS5Window*>(NCL::Window::GetWindow());
    if (win && win->GetController()) {
      const float dead = 0.15f;
      float padX = win->GetController()->GetAxis(0);
      float padZ = -win->GetController()->GetAxis(1);
      if (std::fabs(padX) > dead) {
        inputs.moveX += padX;
      }
      if (std::fabs(padZ) > dead) {
        inputs.moveZ += padZ;
      }

      inputs.jump = inputs.jump || win->GetController()->GetButton(2);
      inputs.f = inputs.f || win->GetController()->GetButton(3);
      inputs.q = inputs.q || win->GetController()->GetButton(1);
    }
  }
#endif

  inputs.Normalise();
  return inputs;
}

void TestGame::QueueLevelSwitch(GameState nextLevel) {
  pendingLevel = nextLevel;
  pendingLevelSwitch = true;
}

void TestGame::ApplyPendingLevelSwitch() {
  ScoreHUD::EndLevel();
  currentState = pendingLevel;
  ResetLevel();
  nextStateRequest = GameState::Playing;
  pendingLevelSwitch = false;

  if (netcode && mode == NetworkRole::Host) {
    netcode->SetPlayerCharacters(zeta.get(), theta.get());
    if (zeta) {
      zeta->SetNetcode(netcode.get());
    }
    netcode->BroadcastWorldState();
  }
}
