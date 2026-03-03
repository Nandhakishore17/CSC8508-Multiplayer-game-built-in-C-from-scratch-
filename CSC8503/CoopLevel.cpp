#include "CoopLevel.h"

#include "components/camera.hpp"
#include "components/color.hpp"
#include "components/coop.hpp"
#include "components/lights.hpp"
#include "components/player.hpp"
#include "components/transform.hpp"

#include "settings/PhysicsSettings.hpp"
#include "settings/WorldSettings.hpp"

#include "Debug.h"
#include "Window.h"

#ifdef _WIN32
#include <Xinput.h>
#include <windows.h>
#endif

#include <cmath>
#include <cstdlib>

JPH_SUPPRESS_WARNINGS

using namespace JPH;
using namespace JPH::literals;
using namespace NCL;
using namespace CSC8503;

// ©¤©¤ Physics layers (same convention as TestGame) ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤
namespace Layers {
  static constexpr ObjectLayer NON_MOVING = 0;
  static constexpr ObjectLayer MOVING = 1;
  static constexpr ObjectLayer NUM_LAYERS = 2;
} // namespace Layers

// ©¤©¤ Character tuning ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤
namespace Zeta {
  constexpr float MoveSpeed = 20.0f;
  constexpr float JumpForce = 12.0f;
  constexpr float Mass = 1.0f;
  constexpr float ScaleX = 0.8f;
  constexpr float ScaleY = 0.8f;
  constexpr float ScaleZ = 0.8f;
  inline const Maths::Vector4 Color{0.2f, 0.8f, 1.0f, 1.0f}; // electric blue
} // namespace Zeta

namespace Theta {
  constexpr float MoveSpeed = 10.0f; // roughly half Zeta's speed
  constexpr float JumpForce = 8.0f;
  constexpr float Mass = 80.0f; // heavy ¡ª triggers pressure plates
  constexpr float ScaleX = 1.5f;
  constexpr float ScaleY = 1.5f;
  constexpr float ScaleZ = 1.5f;
  inline const Maths::Vector4 Color{0.9f, 0.5f, 0.1f, 1.0f}; // orange
} // namespace Theta

// ©¤©¤ Camera ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤
namespace Cam {
  constexpr float OffsetX = 0.0f;
  constexpr float OffsetY = 18.0f;
  constexpr float OffsetZ = -14.0f;
  constexpr float SmoothSpeed = 5.0f;
  constexpr float Pitch = -50.0f;
  constexpr float Fov = 60.0f;
} // namespace Cam

// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T
// Construction / Destruction
// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T

CoopLevel::CoopLevel(NCL::Scene& scene, GameTechRendererInterface& inRenderer,
                     PhysicsSystem& inPhysics)
    : scene(scene), renderer(inRenderer), physics(inPhysics) {
  srand(static_cast<unsigned>(time(nullptr)));
  InitialiseAssets();
}

CoopLevel::~CoopLevel() {
  ecs::Ecs& registry = scene.getEcs();
  auto view = registry.view<JPH::BodyID>();

  view.each([&](JPH::BodyID& bodyId) {
    bodyInterface->RemoveBody(bodyId);
    bodyInterface->DestroyBody(bodyId);
  });

  UnregisterTypes();
  projectiles.clear();
  abilityParticles.clear();
}

// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T
// Asset Loading
// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T

void CoopLevel::InitialiseAssets() {
  cubeMesh = renderer.LoadMesh("cube.msh");
  capsuleMesh = renderer.LoadMesh("capsule.msh");
  sphereMesh = renderer.LoadMesh("sphere.msh");
  basicShader =
      renderer.LoadShader("default.vert.glsl", "default.frag.glsl");
  auto skyboxCubemap = renderer.LoadCubemap(
      "Cubemap/skyrender0004.png", "Cubemap/skyrender0001.png",
      "Cubemap/skyrender0003.png", "Cubemap/skyrender0006.png",
      "Cubemap/skyrender0002.png", "Cubemap/skyrender0005.png");
  skyboxCubemap->label("Skybox cubemap");
  InitWorld();
}

// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T
// World Building
// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T

ecs::Entity CoopLevel::CreateBox(const char* name, float x, float y, float z,
                                 float sx, float sy, float sz,
                                 Maths::Vector4 color, bool isStatic) {
  auto e = scene.createEntity(name);
  auto& t = e.addComponent<components::Transform>();
  t.getLocalMut().SetPosition({x, y, z}).SetScale({sx, sy, sz});
  e.addComponent<Rendering::Mesh>(cubeMesh);
  e.addComponent<components::Color>(color);

  BoxShapeSettings ss(Vec3(sx * 0.5f, sy * 0.5f, sz * 0.5f));
  ss.SetEmbedded();
  auto result = ss.Create();
  ShapeRefC shape = result.Get();

  EMotionType motion =
      isStatic ? EMotionType::Static : EMotionType::Dynamic;
  ObjectLayer layer = isStatic ? Layers::NON_MOVING : Layers::MOVING;

  BodyCreationSettings bcs(shape, RVec3(x, y, z), Quat::sIdentity(), motion,
                           layer);
  if (!isStatic) {
    bcs.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
    bcs.mMassPropertiesOverride.mMass = sx * sy * sz;
    bcs.mLinearDamping = settings::Physics::LinearDamping;
    bcs.mFriction = settings::Physics::ObjectFriction;
    bcs.mRestitution = settings::Physics::Restitution;
  }

  Body* body = bodyInterface->CreateBody(bcs);
  bodyInterface->AddBody(body->GetID(),
                         isStatic ? EActivation::DontActivate
                                  : EActivation::Activate);
  e.addComponent<JPH::BodyID>(body->GetID());
  return e;
}

ecs::Entity CoopLevel::CreateSphere(const char* name, float x, float y,
                                    float z, float radius,
                                    Maths::Vector4 color, bool isStatic) {
  auto e = scene.createEntity(name);
  auto& t = e.addComponent<components::Transform>();
  t.getLocalMut().SetPosition({x, y, z}).SetScale({radius, radius, radius});
  e.addComponent<Rendering::Mesh>(sphereMesh);
  e.addComponent<components::Color>(color);

  EMotionType motion =
      isStatic ? EMotionType::Static : EMotionType::Dynamic;
  ObjectLayer layer = isStatic ? Layers::NON_MOVING : Layers::MOVING;

  BodyCreationSettings bcs(new SphereShape(radius), RVec3(x, y, z),
                           Quat::sIdentity(), motion, layer);
  if (!isStatic) {
    bcs.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
    bcs.mMassPropertiesOverride.mMass = radius * radius * radius;
    bcs.mLinearDamping = settings::Physics::LinearDamping;
    bcs.mRestitution = settings::Physics::Restitution;
  }

  Body* body = bodyInterface->CreateBody(bcs);
  bodyInterface->AddBody(body->GetID(),
                         isStatic ? EActivation::DontActivate
                                  : EActivation::Activate);
  e.addComponent<JPH::BodyID>(body->GetID());
  return e;
}

namespace {
  float RandF(float lo, float hi) {
    return lo + static_cast<float>(rand()) /
                    (static_cast<float>(RAND_MAX / (hi - lo)));
  }
} // namespace

void CoopLevel::SpawnAbilityParticle(Maths::Vector3 pos, Maths::Vector3 vel,
                                     Maths::Vector4 color, float size,
                                     float lifetime) {
  auto p = scene.createEntity("VfxParticle");
  auto& pt = p.addComponent<components::Transform>();
  pt.getLocalMut().SetPosition(pos).SetScale({size, size, size});
  p.addComponent<Rendering::Mesh>(sphereMesh);
  p.addComponent<components::Color>(color);

  BodyCreationSettings bcs(new SphereShape(size * 0.5f),
                           RVec3(pos.x, pos.y, pos.z), Quat::sIdentity(),
                           EMotionType::Dynamic, Layers::MOVING);
  bcs.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
  bcs.mMassPropertiesOverride.mMass = 0.01f;
  bcs.mGravityFactor = 0.2f;
  bcs.mLinearDamping = 0.3f;

  Body* body = bodyInterface->CreateBody(bcs);
  bodyInterface->AddBody(body->GetID(), EActivation::Activate);
  bodyInterface->SetLinearVelocity(body->GetID(),
                                   Vec3(vel.x, vel.y, vel.z));
  p.addComponent<JPH::BodyID>(body->GetID());

  abilityParticles.push_back(VfxParticle{
      .handle = p.getHandle(),
      .bodyID = body->GetID(),
      .lifetime = 0.0f,
      .maxLifetime = lifetime,
  });
}

void CoopLevel::InitWorld() {
  scene.clear();
  projectiles.clear();
  abilityParticles.clear();
  physics.SetGravity(Vec3(0, settings::Physics::Gravity, 0));
  bodyInterface = &physics.GetBodyInterface();

  // ©¤©¤ Camera ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤
  cameraEntity = scene.createEntity("Camera");
  auto& camT = cameraEntity.addComponent<components::Transform>();
  camT.getLocalMut()
      .SetPosition({Cam::OffsetX, Cam::OffsetY, Cam::OffsetZ})
      .SetOrientation(
          Quaternion::AxisAngleToQuaterion(Vector3(1, 0, 0), Cam::Pitch));
  auto& camComp =
      cameraEntity.addComponent<components::PerspectiveCameraZO>(
          components::PerspectiveCamera::Params{
              .fov = Cam::Fov,
              .aspect = Window::GetWindow()->GetScreenAspect(),
          });
  camComp.setSkybox(skybox);

  // ©¤©¤ Directional light ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤
  auto lightEntity = scene.createEntity("Sun");
  lightEntity.addComponent<components::DirectionalLight>(
      components::DirectionalLight{
          .direction = settings::World::LightDirection,
          .color = settings::World::LightColor,
          .intensity = settings::World::LightIntensity,
      });

  // ©¤©¤ Spawn characters ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤
  SpawnZeta(-3.0f, 2.0f, 0.0f);
  SpawnTheta(3.0f, 2.0f, 0.0f);

  BuildLevel();
}

void CoopLevel::SpawnZeta(float x, float y, float z) {
  zetaEntity = scene.createEntity("Zeta");
  auto& t = zetaEntity.addComponent<components::Transform>();
  t.getLocalMut()
      .SetPosition({x, y, z})
      .SetScale({Zeta::ScaleX, Zeta::ScaleY, Zeta::ScaleZ});
  zetaEntity.addComponent<Rendering::Mesh>(capsuleMesh);
  zetaEntity.addComponent<components::Color>(Zeta::Color);

  // Character identity & abilities
  zetaEntity.addComponent<components::CoopCharacter>(
      components::CoopCharacter{.type = components::CharacterType::Zeta,
                                .isActive = true});
  zetaEntity.addComponent<components::ZapAbility>();
  zetaEntity.addComponent<components::DoubleJump>();
  zetaEntity.addComponent<components::CableTeleporter>();
  zetaEntity.addComponent<components::RockVulnerability>();

  // Physics
  BodyCreationSettings bcs(new CapsuleShape(0.4f, 0.8f),
                           RVec3(x, y, z), Quat::sIdentity(),
                           EMotionType::Dynamic, Layers::MOVING);
  bcs.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
  bcs.mMassPropertiesOverride.mMass = Zeta::Mass;
  bcs.mLinearDamping = settings::Physics::LinearDamping;
  bcs.mGravityFactor = 1.0f;
  bcs.mAllowedDOFs = EAllowedDOFs::TranslationX | EAllowedDOFs::TranslationY |
                     EAllowedDOFs::TranslationZ | EAllowedDOFs::RotationY;

  Body* body = bodyInterface->CreateBody(bcs);
  bodyInterface->AddBody(body->GetID(), EActivation::Activate);
  zetaEntity.addComponent<JPH::BodyID>(body->GetID());
}

void CoopLevel::SpawnTheta(float x, float y, float z) {
  thetaEntity = scene.createEntity("Theta");
  auto& t = thetaEntity.addComponent<components::Transform>();
  t.getLocalMut()
      .SetPosition({x, y, z})
      .SetScale({Theta::ScaleX, Theta::ScaleY, Theta::ScaleZ});
  thetaEntity.addComponent<Rendering::Mesh>(capsuleMesh);
  thetaEntity.addComponent<components::Color>(Theta::Color);

  // Character identity & abilities
  thetaEntity.addComponent<components::CoopCharacter>(
      components::CoopCharacter{.type = components::CharacterType::Theta,
                                .isActive = false});
  thetaEntity.addComponent<components::LockdownAbility>();
  thetaEntity.addComponent<components::GroundSlamAbility>();
  thetaEntity.addComponent<components::Chargeable>();
  thetaEntity.addComponent<components::WaterVulnerability>();

  // Physics ¡ª heavy, slow
  BodyCreationSettings bcs(new CapsuleShape(0.6f, 1.2f),
                           RVec3(x, y, z), Quat::sIdentity(),
                           EMotionType::Dynamic, Layers::MOVING);
  bcs.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
  bcs.mMassPropertiesOverride.mMass = Theta::Mass;
  bcs.mLinearDamping = settings::Physics::LinearDamping;
  bcs.mGravityFactor = 1.0f;
  bcs.mAllowedDOFs = EAllowedDOFs::TranslationX | EAllowedDOFs::TranslationY |
                     EAllowedDOFs::TranslationZ | EAllowedDOFs::RotationY;

  Body* body = bodyInterface->CreateBody(bcs);
  bodyInterface->AddBody(body->GetID(), EActivation::Activate);
  thetaEntity.addComponent<JPH::BodyID>(body->GetID());
}

void CoopLevel::BuildLevel() {
  // ©¤©¤ Ground ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤
  CreateBox("Floor", 0, -1, 0, 80, 2, 80, {0.35f, 0.35f, 0.35f, 1.0f}, true);

  // ©¤©¤ Platform section ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤
  CreateBox("Platform_1", -15, 1, 10, 8, 2, 8, {0.4f, 0.5f, 0.4f, 1.0f},
            true);
  CreateBox("Platform_2", 0, 3, 18, 6, 1, 6, {0.4f, 0.5f, 0.4f, 1.0f}, true);
  CreateBox("Platform_3", 15, 5, 10, 8, 2, 8, {0.4f, 0.5f, 0.4f, 1.0f},
            true);

  // ©¤©¤ Walls / obstacles ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤
  CreateBox("Wall_1", 0, 3, 30, 40, 6, 1, {0.5f, 0.5f, 0.5f, 1.0f}, true);
  CreateBox("Wall_2", -20, 3, 0, 1, 6, 60, {0.5f, 0.5f, 0.5f, 1.0f}, true);
  CreateBox("Wall_3", 20, 3, 0, 1, 6, 60, {0.5f, 0.5f, 0.5f, 1.0f}, true);
  CreateBox("Wall_4", 0, 3, -30, 40, 6, 1, {0.5f, 0.5f, 0.5f, 1.0f}, true);

  // ©¤©¤ Pressure plate (Theta only ¡ª requires high mass) ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤
  {
    auto plate =
        CreateBox("PressurePlate_1", 10, 0.15f, -10, 3, 0.3f, 3,
                  {0.8f, 0.2f, 0.2f, 1.0f}, true);
    plate.addComponent<components::PressurePlate>(
        components::PressurePlate{.requiredMass = 50.0f,
                                  .triggered = false,
                                  .plateId = 1});
  }

  // ©¤©¤ Puzzle door (opened by pressure plate 1) ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤
  {
    auto door = CreateBox("PuzzleDoor_1", 10, 2.5f, -5, 5, 5, 1,
                          {0.6f, 0.1f, 0.1f, 1.0f}, true);
    door.addComponent<components::PuzzleDoor>(
        components::PuzzleDoor{.requiredPlateId = 1,
                               .open = false,
                               .closedPos = {10, 2.5f, -5},
                               .openPos = {10, 8.0f, -5},
                               .moveSpeed = 4.0f});
  }

  // ©¤©¤ Power generator (activated by Zeta's zap) ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤
  {
    auto gen = CreateSphere("PowerGen_1", -10, 1.5f, -10, 1.0f,
                            {0.3f, 0.3f, 0.8f, 1.0f}, true);
    gen.addComponent<components::PowerGenerator>(
        components::PowerGenerator{.powered = false, .generatorId = 1});
  }

  // ©¤©¤ Powered door (opened when generator 1 is powered) ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤
  {
    auto door = CreateBox("PoweredDoor_1", -10, 2.5f, -5, 5, 5, 1,
                          {0.1f, 0.1f, 0.6f, 1.0f}, true);
    door.addComponent<components::PoweredDoor>(
        components::PoweredDoor{.generatorId = 1,
                                .open = false,
                                .closedPos = {-10, 2.5f, -5},
                                .openPos = {-10, 8.0f, -5},
                                .moveSpeed = 4.0f});
  }

  // ©¤©¤ Cable endpoints (Zeta can teleport between them) ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤
  {
    auto cableA = CreateSphere("Cable_A1", -15, 1.0f, 0, 0.5f,
                               {1.0f, 1.0f, 0.0f, 1.0f}, true);
    cableA.addComponent<components::CableEndpoint>(
        components::CableEndpoint{.cableId = 1});

    auto cableB = CreateSphere("Cable_B1", 15, 1.0f, 0, 0.5f,
                               {1.0f, 1.0f, 0.0f, 1.0f}, true);
    cableB.addComponent<components::CableEndpoint>(
        components::CableEndpoint{.cableId = 1});
  }

  // ©¤©¤ Water hazard (kills Theta, Zeta's zap can clear it) ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤
  {
    auto water = CreateBox("WaterHazard_1", 0, 0.1f, -20, 6, 0.2f, 6,
                           {0.1f, 0.3f, 0.9f, 0.7f}, true);
    water.addComponent<components::WaterHazard>();
  }

  // ©¤©¤ Level goal ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤
  {
    auto goal = CreateSphere("Goal", 0, 2.0f, -25, 1.5f,
                             {0.0f, 1.0f, 0.0f, 1.0f}, true);
    goal.addComponent<components::LevelGoal>();
  }
}

// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T
// Character Switch (Tab key)
// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T

void CoopLevel::HandleCharacterSwitch() {
  const Keyboard* kb = Window::GetKeyboard();
  if (!kb || !kb->KeyPressed(KeyCodes::TAB))
    return;
  if (!zetaEntity.isValid() || !thetaEntity.isValid())
    return;

  auto& zetaChar = zetaEntity.getComponents<components::CoopCharacter>();
  auto& thetaChar = thetaEntity.getComponents<components::CoopCharacter>();
  zetaChar.isActive = !zetaChar.isActive;
  thetaChar.isActive = !thetaChar.isActive;
}

// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T
// Movement Input
// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T

void CoopLevel::HandleActiveInput(float dt) {
  ecs::Entity active = zetaEntity;
  float speed = Zeta::MoveSpeed;

  if (thetaEntity.isValid() &&
      thetaEntity.getComponents<components::CoopCharacter>().isActive) {
    active = thetaEntity;
    speed = Theta::MoveSpeed;

    // Lockdown prevents movement
    if (active.hasAllComponents<components::LockdownAbility>()) {
      auto& lock = active.getComponents<components::LockdownAbility>();
      if (lock.active)
        return;
    }
  }

  if (!active.isValid())
    return;

  JPH::BodyID bodyID = active.getComponents<JPH::BodyID>();

  float moveX = 0, moveZ = 0;
  const Keyboard* kb = Window::GetKeyboard();
  if (kb) {
    if (kb->KeyDown(KeyCodes::W))
      moveZ += 1.0f;
    if (kb->KeyDown(KeyCodes::S))
      moveZ -= 1.0f;
    if (kb->KeyDown(KeyCodes::A))
      moveX -= 1.0f;
    if (kb->KeyDown(KeyCodes::D))
      moveX += 1.0f;
  }

  float len = sqrtf(moveX * moveX + moveZ * moveZ);
  if (len > 1.0f) {
    moveX /= len;
    moveZ /= len;
  }

  Vec3 currentVel = bodyInterface->GetLinearVelocity(bodyID);
  Vec3 newVel = moveX * Vec3::sAxisX() * speed +
                Vec3::sAxisY() * currentVel.GetY() +
                moveZ * Vec3::sAxisZ() * speed;
  bodyInterface->SetLinearVelocity(bodyID, newVel);
}

// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T
// Zeta Abilities
// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T

void CoopLevel::HandleZapAbility(float dt) {
  if (!zetaEntity.isValid())
    return;
  auto& zap = zetaEntity.getComponents<components::ZapAbility>();
  zap.timer -= dt;

  const Keyboard* kb = Window::GetKeyboard();
  auto& zetaChar = zetaEntity.getComponents<components::CoopCharacter>();
  if (!zetaChar.isActive || !kb || !kb->KeyPressed(KeyCodes::F))
    return;
  if (zap.timer > 0)
    return;

  zap.timer = zap.cooldown;

  auto zetaPos = zetaEntity.getComponents<components::Transform>()
                     .getLocal()
                     .GetPosition();

  // Shoot forward (+Z)
  float bx = zetaPos.x;
  float by = zetaPos.y + 0.5f;
  float bz = zetaPos.z + 1.5f;

  auto proj = scene.createEntity("ZapBolt");
  auto& pt = proj.addComponent<components::Transform>();
  pt.getLocalMut().SetPosition({bx, by, bz}).SetScale({0.25f, 0.25f, 0.25f});
  proj.addComponent<Rendering::Mesh>(sphereMesh);
  proj.addComponent<components::Color>(Maths::Vector4{0.5f, 0.9f, 1.0f, 1.0f});
  proj.addComponent<components::ZapProjectile>(
      components::ZapProjectile{.lifetime = 0, .maxLifetime = zap.projectileLifetime});

  BodyCreationSettings bcs(new SphereShape(0.25f), RVec3(bx, by, bz),
                           Quat::sIdentity(), EMotionType::Dynamic,
                           Layers::MOVING);
  bcs.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
  bcs.mMassPropertiesOverride.mMass = 0.1f;
  bcs.mGravityFactor = 0.0f;
  bcs.mLinearDamping = 0.0f;

  Body* body = bodyInterface->CreateBody(bcs);
  bodyInterface->AddBody(body->GetID(), EActivation::Activate);
  bodyInterface->SetLinearVelocity(body->GetID(),
                                   Vec3(0, 0, zap.projectileSpeed));

  proj.addComponent<JPH::BodyID>(body->GetID());

  projectiles.push_back(ProjectileInfo{
      .handle = proj.getHandle(),
      .bodyID = body->GetID(),
      .lifetime = 0,
      .maxLifetime = zap.projectileLifetime,
  });

  // ©¤©¤ Electric spark VFX at muzzle ©¤©¤
  for (int i = 0; i < 8; ++i) {
    Maths::Vector3 sparkPos{bx + RandF(-0.3f, 0.3f),
                            by + RandF(-0.3f, 0.3f),
                            bz + RandF(-0.2f, 0.2f)};
    Maths::Vector3 sparkVel{RandF(-3.0f, 3.0f), RandF(1.0f, 4.0f),
                            RandF(2.0f, 6.0f)};
    Maths::Vector4 sparkColor{0.3f + RandF(0.0f, 0.2f),
                               0.7f + RandF(0.0f, 0.3f),
                               1.0f, RandF(0.7f, 1.0f)};
    SpawnAbilityParticle(sparkPos, sparkVel, sparkColor, 0.1f, 0.5f);
  }
}

void CoopLevel::HandleDoubleJump(float dt) {
  if (!zetaEntity.isValid())
    return;
  auto& zetaChar = zetaEntity.getComponents<components::CoopCharacter>();
  if (!zetaChar.isActive)
    return;

  auto& dj = zetaEntity.getComponents<components::DoubleJump>();
  JPH::BodyID bodyID = zetaEntity.getComponents<JPH::BodyID>();
  Vec3 vel = bodyInterface->GetLinearVelocity(bodyID);
  bool grounded = fabsf(vel.GetY()) < 0.05f;

  if (grounded)
    dj.jumpsRemaining = dj.maxJumps;

  const Keyboard* kb = Window::GetKeyboard();
  if (kb && kb->KeyPressed(KeyCodes::SPACE) && dj.jumpsRemaining > 0) {
    // Reset vertical velocity then apply jump impulse
    bodyInterface->SetLinearVelocity(
        bodyID, Vec3(vel.GetX(), 0, vel.GetZ()));
    bodyInterface->AddImpulse(bodyID,
                              Vec3::sAxisY() * Zeta::JumpForce);
    dj.jumpsRemaining--;

    // ©¤©¤ Jump burst VFX (ring of electric particles at feet) ©¤©¤
    auto zetaPos = zetaEntity.getComponents<components::Transform>()
                       .getLocal()
                       .GetPosition();
    for (int i = 0; i < 12; ++i) {
      float angle = static_cast<float>(i) / 12.0f * 6.2832f;
      float rx = cosf(angle) * 1.5f + RandF(-0.3f, 0.3f);
      float rz = sinf(angle) * 1.5f + RandF(-0.3f, 0.3f);
      Maths::Vector3 pPos{zetaPos.x, zetaPos.y - 0.3f, zetaPos.z};
      Maths::Vector3 pVel{rx * 3.0f, RandF(0.5f, 2.0f), rz * 3.0f};
      Maths::Vector4 pColor{0.2f, 0.8f, 1.0f, 0.9f};
      SpawnAbilityParticle(pPos, pVel, pColor, 0.08f, 0.6f);
    }
  }
}

void CoopLevel::HandleCableTeleport() {
  if (!zetaEntity.isValid())
    return;
  auto& zetaChar = zetaEntity.getComponents<components::CoopCharacter>();
  if (!zetaChar.isActive)
    return;

  const Keyboard* kb = Window::GetKeyboard();
  if (!kb || !kb->KeyPressed(KeyCodes::E))
    return;

  auto& tp = zetaEntity.getComponents<components::CableTeleporter>();
  auto zetaPos = zetaEntity.getComponents<components::Transform>()
                     .getLocal()
                     .GetPosition();

  ecs::Ecs& ecs = scene.getEcs();
  auto cableView = ecs.view<components::CableEndpoint, components::Transform>();

  // Find the nearest cable endpoint
  float bestDist = tp.interactRadius * tp.interactRadius;
  int nearCableId = -1;
  ecs::EntityHandle nearHandle = ecs::INVALID_ENTITY_HANDLE;

  cableView.each([&](ecs::EntityHandle h, components::CableEndpoint& ce,
                     components::Transform& ct) {
    auto cPos = ct.getLocal().GetPosition();
    float dx = zetaPos.x - cPos.x;
    float dy = zetaPos.y - cPos.y;
    float dz = zetaPos.z - cPos.z;
    float d2 = dx * dx + dy * dy + dz * dz;
    if (d2 < bestDist) {
      bestDist = d2;
      nearCableId = ce.cableId;
      nearHandle = h;
    }
  });

  if (nearCableId < 0)
    return;

  // Find the other endpoint with the same cableId
  cableView.each([&](ecs::EntityHandle h, components::CableEndpoint& ce,
                     components::Transform& ct) {
    if (ce.cableId == nearCableId && h != nearHandle) {
      auto dest = ct.getLocal().GetPosition();
      JPH::BodyID bodyID = zetaEntity.getComponents<JPH::BodyID>();
      bodyInterface->SetPosition(bodyID,
                                 RVec3(dest.x, dest.y + 1.0f, dest.z),
                                 EActivation::Activate);
    }
  });
}

// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T
// Theta Abilities
// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T

void CoopLevel::HandleLockdown() {
  if (!thetaEntity.isValid())
    return;
  auto& thetaChar = thetaEntity.getComponents<components::CoopCharacter>();
  if (!thetaChar.isActive)
    return;

  const Keyboard* kb = Window::GetKeyboard();
  if (!kb || !kb->KeyPressed(KeyCodes::Q))
    return;

  auto& lock = thetaEntity.getComponents<components::LockdownAbility>();
  lock.active = !lock.active;

  JPH::BodyID bodyID = thetaEntity.getComponents<JPH::BodyID>();
  if (lock.active) {
    bodyInterface->SetLinearVelocity(bodyID, Vec3::sZero());
  }
}

void CoopLevel::HandleGroundSlam(float dt) {
  if (!thetaEntity.isValid())
    return;
  auto& thetaChar = thetaEntity.getComponents<components::CoopCharacter>();
  if (!thetaChar.isActive)
    return;

  auto& slam = thetaEntity.getComponents<components::GroundSlamAbility>();
  slam.timer -= dt;

  const Keyboard* kb = Window::GetKeyboard();
  if (!kb || !kb->KeyPressed(KeyCodes::F))
    return;
  if (slam.timer > 0)
    return;

  slam.timer = slam.cooldown;

  auto thetaPos = thetaEntity.getComponents<components::Transform>()
                      .getLocal()
                      .GetPosition();

  // ©¤©¤ Ground slam shockwave VFX ©¤©¤
  for (int i = 0; i < 16; ++i) {
    float angle = static_cast<float>(i) / 16.0f * 6.2832f;
    float rx = cosf(angle);
    float rz = sinf(angle);
    Maths::Vector3 pPos{thetaPos.x, thetaPos.y - 0.5f, thetaPos.z};
    Maths::Vector3 pVel{rx * 8.0f, RandF(1.0f, 3.0f), rz * 8.0f};
    Maths::Vector4 pColor{0.9f, 0.5f + RandF(0.0f, 0.2f), 0.1f, 1.0f};
    SpawnAbilityParticle(pPos, pVel, pColor, 0.15f, 0.8f);
  }

  // Push nearby dynamic bodies away
  ecs::Ecs& ecs = scene.getEcs();
  auto view = ecs.view<JPH::BodyID, components::Transform>();
  view.each([&](ecs::EntityHandle h, JPH::BodyID& bid,
               components::Transform& ct) {
    if (h == static_cast<ecs::EntityHandle>(thetaEntity))
      return;

    BodyLockRead lock(physics.GetBodyLockInterface(), bid);
    if (!lock.Succeeded())
      return;
    const Body& b = lock.GetBody();
    if (!b.IsDynamic())
      return;

    auto pos = ct.getLocal().GetPosition();
    float dx = pos.x - thetaPos.x;
    float dz = pos.z - thetaPos.z;
    float dist = sqrtf(dx * dx + dz * dz);
    if (dist < slam.radius && dist > 0.01f) {
      Vec3 dir(dx / dist, 0.5f, dz / dist);
      bodyInterface->AddImpulse(bid, dir * slam.force);
    }
  });
}

// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T
// Projectile Update
// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T

void CoopLevel::UpdateZapProjectiles(float dt) {
  ecs::Ecs& ecs = scene.getEcs();

  for (int i = static_cast<int>(projectiles.size()) - 1; i >= 0; --i) {
    auto& p = projectiles[i];
    p.lifetime += dt;

    bool expired = p.lifetime >= p.maxLifetime || !ecs.valid(p.handle);

    // Check collision with generators
    if (!expired && ecs.valid(p.handle)) {
      auto projPos =
          ecs.get<components::Transform>(p.handle).getLocal().GetPosition();

      // Power generators
      auto genView =
          ecs.view<components::PowerGenerator, components::Transform>();
      genView.each([&](components::PowerGenerator& pg,
                      components::Transform& gt) {
        auto gPos = gt.getLocal().GetPosition();
        float dx = projPos.x - gPos.x;
        float dy = projPos.y - gPos.y;
        float dz = projPos.z - gPos.z;
        if (dx * dx + dy * dy + dz * dz < 4.0f) {
          pg.powered = true;
          expired = true;
        }
      });

      // Charge Theta if hit
      if (thetaEntity.isValid()) {
        auto tPos = thetaEntity.getComponents<components::Transform>()
                        .getLocal()
                        .GetPosition();
        float dx = projPos.x - tPos.x;
        float dy = projPos.y - tPos.y;
        float dz = projPos.z - tPos.z;
        if (dx * dx + dy * dy + dz * dz < 4.0f) {
          auto& ch = thetaEntity.getComponents<components::Chargeable>();
          ch.charged = true;
          ch.chargeTimer = ch.chargeDuration;
          expired = true;
        }
      }

      // Destroy water hazards
      auto waterView =
          ecs.view<components::WaterHazard, components::Transform>();
      waterView.each([&](ecs::EntityHandle wh, components::WaterHazard&,
                        components::Transform& wt) {
        auto wPos = wt.getLocal().GetPosition();
        float dx = projPos.x - wPos.x;
        float dy = projPos.y - wPos.y;
        float dz = projPos.z - wPos.z;
        if (dx * dx + dy * dy + dz * dz < 9.0f) {
          if (ecs.valid(wh)) {
            if (ecs.all_of<JPH::BodyID>(wh)) {
              auto wBodyId = ecs.get<JPH::BodyID>(wh);
              bodyInterface->RemoveBody(wBodyId);
              bodyInterface->DestroyBody(wBodyId);
            }
            ecs.destroy(wh);
          }
          expired = true;
        }
      });
    }

    if (expired) {
      if (ecs.valid(p.handle)) {
        bodyInterface->RemoveBody(p.bodyID);
        bodyInterface->DestroyBody(p.bodyID);
        ecs.destroy(p.handle);
      }
      projectiles.erase(projectiles.begin() + i);
    }
  }
}

// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T
// Puzzle Systems
// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T

void CoopLevel::UpdatePressurePlates() {
  if (!thetaEntity.isValid())
    return;

  auto thetaPos = thetaEntity.getComponents<components::Transform>()
                      .getLocal()
                      .GetPosition();

  ecs::Ecs& ecs = scene.getEcs();
  auto view = ecs.view<components::PressurePlate, components::Transform>();
  view.each([&](components::PressurePlate& pp, components::Transform& pt) {
    auto pPos = pt.getLocal().GetPosition();
    float dx = thetaPos.x - pPos.x;
    float dz = thetaPos.z - pPos.z;
    float dist = sqrtf(dx * dx + dz * dz);
    // Theta's mass exceeds requiredMass, so just check proximity
    pp.triggered = (dist < 2.5f && Theta::Mass >= pp.requiredMass);
  });
}

void CoopLevel::UpdatePuzzleDoors(float dt) {
  ecs::Ecs& ecs = scene.getEcs();

  // Gather triggered plate IDs
  auto plateView = ecs.view<components::PressurePlate>();
  auto doorView =
      ecs.view<components::PuzzleDoor, components::Transform, JPH::BodyID>();

  doorView.each([&](components::PuzzleDoor& door, components::Transform& dt_,
                   JPH::BodyID& bid) {
    bool shouldOpen = false;
    plateView.each([&](components::PressurePlate& pp) {
      if (pp.plateId == door.requiredPlateId && pp.triggered)
        shouldOpen = true;
    });

    door.open = shouldOpen;
    auto target = door.open ? door.openPos : door.closedPos;
    auto current = dt_.getLocal().GetPosition();

    float dx = target.x - current.x;
    float dy = target.y - current.y;
    float dz = target.z - current.z;
    float dist = sqrtf(dx * dx + dy * dy + dz * dz);

    if (dist > 0.05f) {
      float step = door.moveSpeed * dt;
      if (step > dist)
        step = dist;
      float nx = current.x + (dx / dist) * step;
      float ny = current.y + (dy / dist) * step;
      float nz = current.z + (dz / dist) * step;
      bodyInterface->SetPosition(bid, RVec3(nx, ny, nz),
                                 EActivation::Activate);
    }
  });
}

void CoopLevel::UpdatePowerGenerators() {
  // Generator color changes when powered ¡ª handled in draw
  // Actual state set by zap projectile collision (in UpdateZapProjectiles)
  ecs::Ecs& ecs = scene.getEcs();
  auto view = ecs.view<components::PowerGenerator, components::Color>();
  view.each([](components::PowerGenerator& pg, components::Color& c) {
    if (pg.powered) {
      c.color = {0.2f, 1.0f, 0.2f, 1.0f}; // green when powered
    }
  });
}

void CoopLevel::UpdatePoweredDoors(float dt) {
  ecs::Ecs& ecs = scene.getEcs();

  auto genView = ecs.view<components::PowerGenerator>();
  auto doorView =
      ecs.view<components::PoweredDoor, components::Transform, JPH::BodyID>();

  doorView.each([&](components::PoweredDoor& door, components::Transform& dt_,
                   JPH::BodyID& bid) {
    bool shouldOpen = false;
    genView.each([&](components::PowerGenerator& pg) {
      if (pg.generatorId == door.generatorId && pg.powered)
        shouldOpen = true;
    });

    door.open = shouldOpen;
    auto target = door.open ? door.openPos : door.closedPos;
    auto current = dt_.getLocal().GetPosition();

    float dx = target.x - current.x;
    float dy = target.y - current.y;
    float dz = target.z - current.z;
    float dist = sqrtf(dx * dx + dy * dy + dz * dz);

    if (dist > 0.05f) {
      float step = door.moveSpeed * dt;
      if (step > dist)
        step = dist;
      float nx = current.x + (dx / dist) * step;
      float ny = current.y + (dy / dist) * step;
      float nz = current.z + (dz / dist) * step;
      bodyInterface->SetPosition(bid, RVec3(nx, ny, nz),
                                 EActivation::Activate);
    }
  });
}

void CoopLevel::UpdateWaterHazards(float dt) {
  if (!thetaEntity.isValid())
    return;

  auto thetaPos = thetaEntity.getComponents<components::Transform>()
                      .getLocal()
                      .GetPosition();

  ecs::Ecs& ecs = scene.getEcs();
  auto view = ecs.view<components::WaterHazard, components::Transform>();
  view.each([&](components::WaterHazard& wh, components::Transform& wt) {
    auto wPos = wt.getLocal().GetPosition();
    float dx = thetaPos.x - wPos.x;
    float dz = thetaPos.z - wPos.z;
    if (fabsf(dx) < 3.0f && fabsf(dz) < 3.0f) {
      // Theta is in water ¡ª push them back
      JPH::BodyID bid = thetaEntity.getComponents<JPH::BodyID>();
      bodyInterface->AddImpulse(bid, Vec3(dx > 0 ? 5 : -5, 3, dz > 0 ? 5 : -5));
    }
  });
}

void CoopLevel::UpdateChargeable(float dt) {
  if (!thetaEntity.isValid())
    return;
  auto& ch = thetaEntity.getComponents<components::Chargeable>();
  if (ch.charged) {
    ch.chargeTimer -= dt;
    if (ch.chargeTimer <= 0) {
      ch.charged = false;
      ch.chargeTimer = 0;
    }
  }
}

// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T
// Ability VFX Particles
// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T

void CoopLevel::UpdateAbilityParticles(float dt) {
  ecs::Ecs& ecs = scene.getEcs();

  for (int i = static_cast<int>(abilityParticles.size()) - 1; i >= 0; --i) {
    auto& p = abilityParticles[i];
    p.lifetime += dt;

    bool expired = p.lifetime >= p.maxLifetime || !ecs.valid(p.handle);

    if (expired) {
      if (ecs.valid(p.handle)) {
        bodyInterface->RemoveBody(p.bodyID);
        bodyInterface->DestroyBody(p.bodyID);
        ecs.destroy(p.handle);
      }
      abilityParticles.erase(abilityParticles.begin() + i);
      continue;
    }

    // Shrink and fade over lifetime
    float lifeRatio = p.lifetime / p.maxLifetime;
    auto& t = ecs.get<components::Transform>(p.handle);
    auto pos = t.getLocal().GetPosition();
    auto scale = t.getLocal().GetScale();
    float s = scale.x * (1.0f - lifeRatio * 0.7f);
    t.getLocalMut().SetPosition(pos).SetScale({s, s, s});

    if (ecs.all_of<components::Color>(p.handle)) {
      auto& col = ecs.get<components::Color>(p.handle);
      col.color.w = 1.0f - lifeRatio;
    }
  }

  // Trail particles on live zap projectiles
  for (auto& proj : projectiles) {
    if (!ecs.valid(proj.handle))
      continue;
    auto projPos =
        ecs.get<components::Transform>(proj.handle).getLocal().GetPosition();
    if (RandF(0.0f, 1.0f) < 0.4f) { // sparse trail
      Maths::Vector3 tPos{projPos.x + RandF(-0.15f, 0.15f),
                          projPos.y + RandF(-0.15f, 0.15f),
                          projPos.z + RandF(-0.15f, 0.15f)};
      Maths::Vector3 tVel{RandF(-1.0f, 1.0f), RandF(0.5f, 2.0f),
                          RandF(-1.0f, 1.0f)};
      Maths::Vector4 tColor{0.4f, 0.85f, 1.0f, 0.8f};
      SpawnAbilityParticle(tPos, tVel, tColor, 0.06f, 0.3f);
    }
  }
}

// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T
// Camera
// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T

void CoopLevel::UpdateCamera(float dt) {
  if (!cameraEntity.isValid())
    return;

  // Follow the active character
  ecs::Entity target = zetaEntity;
  if (thetaEntity.isValid() &&
      thetaEntity.getComponents<components::CoopCharacter>().isActive)
    target = thetaEntity;

  if (!target.isValid())
    return;

  auto playerPos =
      target.getComponents<components::Transform>().getLocal().GetPosition();

  Vector3 camOffset{Cam::OffsetX, Cam::OffsetY, Cam::OffsetZ};
  Vector3 targetPos = playerPos + camOffset;

  auto& camT = cameraEntity.getComponents<components::Transform>();
  auto currentPos = camT.getLocal().GetPosition();

  float s = Cam::SmoothSpeed * dt;
  Vector3 newPos{
      currentPos.x + (targetPos.x - currentPos.x) * s,
      currentPos.y + (targetPos.y - currentPos.y) * s,
      currentPos.z + (targetPos.z - currentPos.z) * s,
  };

  camT.getLocalMut().SetPosition(newPos).SetOrientation(
      Quaternion::AxisAngleToQuaterion(Vector3(1, 0, 0), Cam::Pitch));
}

// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T
// Physics Sync
// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T

void CoopLevel::SyncPhysicsToTransforms() {
  ecs::Ecs& registry = scene.getEcs();
  auto view = registry.view<JPH::BodyID, components::Transform>();

  view.each([&](JPH::BodyID& bodyId, components::Transform& compTransform) {
    BodyLockRead lock(physics.GetBodyLockInterface(), bodyId);
    if (!lock.Succeeded())
      return;

    const Body& body = lock.GetBody();
    Vec3 jPos = body.GetPosition();
    Quat jRot = body.GetRotation();

    compTransform.getLocalMut()
        .SetPosition({jPos.GetX(), jPos.GetY(), jPos.GetZ()})
        .SetOrientation(NCL::Maths::Quaternion(jRot.GetX(), jRot.GetY(),
                                                jRot.GetZ(), jRot.GetW()));
  });
}

// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T
// HUD
// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T

void CoopLevel::DrawHUD() {
  bool zetaActive = zetaEntity.isValid() &&
                    zetaEntity.getComponents<components::CoopCharacter>().isActive;

  const char* activeLabel = zetaActive ? "Zeta" : "Theta";
  Debug::Print(std::string("Active: ") + activeLabel, Vector2(5, 5),
               Debug::YELLOW);
  Debug::Print("TAB: Switch | WASD: Move | SPACE: Jump", Vector2(5, 10),
               Debug::WHITE);
  Debug::Print("F: Zap (Zeta) / Ground Slam (Theta)", Vector2(5, 15),
               Debug::WHITE);
  Debug::Print("E: Cable Teleport (Zeta) | Q: Lockdown (Theta)",
               Vector2(5, 20), Debug::WHITE);

  if (thetaEntity.isValid()) {
    auto& ch = thetaEntity.getComponents<components::Chargeable>();
    if (ch.charged) {
      char buf[64];
      snprintf(buf, sizeof(buf), "Theta CHARGED: %.1fs", ch.chargeTimer);
      Debug::Print(buf, Vector2(5, 30), Debug::CYAN);
    }
    auto& lock = thetaEntity.getComponents<components::LockdownAbility>();
    if (lock.active) {
      Debug::Print("Theta LOCKDOWN active", Vector2(5, 35), Debug::RED);
    }
  }

  // Active character position
  ecs::Entity active = zetaActive ? zetaEntity : thetaEntity;
  if (active.isValid()) {
    auto pos =
        active.getComponents<components::Transform>().getLocal().GetPosition();
    char buf[128];
    snprintf(buf, sizeof(buf), "Pos: %.1f, %.1f, %.1f", pos.x, pos.y, pos.z);
    Debug::Print(buf, Vector2(5, 25), Debug::WHITE);
  }
}

// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T
// Main Update
// ¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T¨T

void CoopLevel::UpdateGame(float dt) {
  // 1. Input
  HandleCharacterSwitch();
  HandleActiveInput(dt);

  // 2. Abilities
  HandleZapAbility(dt);
  HandleDoubleJump(dt);
  HandleCableTeleport();
  HandleLockdown();
  HandleGroundSlam(dt);

  // 3. Projectiles & puzzle mechanics
  UpdateZapProjectiles(dt);
  UpdatePressurePlates();
  UpdatePuzzleDoors(dt);
  UpdatePowerGenerators();
  UpdatePoweredDoors(dt);
  UpdateWaterHazards(dt);
  UpdateChargeable(dt);

  // 4. Ability VFX
  UpdateAbilityParticles(dt);

  // 5. Camera
  UpdateCamera(dt);

  // 6. HUD
  DrawHUD();

  // 7. Physics step
  const int cCollisionSteps = 1;
  physics.Update(dt, cCollisionSteps, &tempAllocator, &jobSystem);

  // 8. Sync
  SyncPhysicsToTransforms();
}
