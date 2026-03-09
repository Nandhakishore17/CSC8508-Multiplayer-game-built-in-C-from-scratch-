#include "TutorialGame.h"
#include "GameWorld.h"
#include "RenderObject.h"
#include "TextureLoader.h"

#include "components/camera.hpp"
#include "components/color.hpp"
#include "components/lights.hpp"
#include "components/player.hpp"
#include "components/transform.hpp"

#include "phys-logger.hpp"
#include "settings/PhysicsSettings.hpp"
#include "settings/TutorialSettings.hpp"

#include "OrientationConstraint.h"
#include "PositionConstraint.h"
#include "StateGameObject.h"
#include "Window.h"

#ifdef JPH_PLATFORM_BLUE
#include "Jolt/Core/PlatformBlue.h" 
#endif

#include <Jolt/Jolt.h>

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyActivationListener.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/GroupFilterTable.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Constraints/FixedConstraint.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Body/BodyLockMulti.h>

#include "GLTFLoader.h"
#include "MeshAnimation.h"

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
    PHYS_TRACE("Contact validate callback");

    // Allows you to ignore a contact before it is created (using layers to not
    // make objects collide is cheaper!)
    return ValidateResult::AcceptAllContactsForThisBodyPair;
  }

  virtual void OnContactAdded(const Body& inBody1, const Body& inBody2,
                              const ContactManifold& inManifold,
                              ContactSettings& ioSettings) override {
    PHYS_TRACE("A contact was added");
  }

  virtual void OnContactPersisted(const Body& inBody1, const Body& inBody2,
                                  const ContactManifold& inManifold,
                                  ContactSettings& ioSettings) override {
    PHYS_TRACE("A contact was persisted");
  }

  virtual void OnContactRemoved(const SubShapeIDPair& inSubShapePair) override {
    PHYS_TRACE("A contact was removed");
  }
};

TutorialGame::TutorialGame(NCL::Scene& scene,
                           GameTechRendererInterface& inRenderer,
                           JPH::PhysicsSystem& inPhysics)
    : scene(scene), renderer(inRenderer), physics(inPhysics),
      bodyInterface(&inPhysics.GetBodyInterface()) {
  forceMagnitude = 10.0f;
  useGravity = true;
  inSelectionMode = false;
  slowMotion = false;

  physics.SetGravity({0, -9.81f, 0});

  InitialiseAssets();
}

TutorialGame::~TutorialGame() {
  ecs::Ecs& registry = scene.getEcs();

  auto constraints = physics.GetConstraints();
  for (JPH::Ref<JPH::Constraint>& constraintRef : constraints) {
    physics.RemoveConstraint(constraintRef.GetPtr());
  }
  constraints.clear();

  auto view = registry.view<JPH::BodyID>();

  view.each([&](JPH::BodyID& bodyId) {
    bodyInterface->RemoveBody(bodyId);
    bodyInterface->DestroyBody(bodyId);
  });

  UnregisterTypes();

  delete Factory::sInstance;
  Factory::sInstance = nullptr;

  physics.SetContactListener(nullptr);

  delete contactListener;
  contactListener = nullptr;
}

/*

Each of the little demo scenarios used in the game uses the same 2 meshes,
and the same texture and shader. There's no need to ever load in anything else
for this module, even in the coursework, but you can add it if you like!

*/
void TutorialGame::InitialiseAssets() {
  cubeMesh = renderer.LoadMesh("cube.msh");
  sphereMesh = renderer.LoadMesh("sphere.msh");

  renderer.setCubeMesh(cubeMesh).setSphereMesh(sphereMesh);

  charMesh = renderer.LoadGltf("CesiumMan/CesiumMan.gltf");
  enemyMesh = renderer.LoadMesh("Role_T.msh");

  capsuleMesh = renderer.LoadMesh("capsule.msh");

  basicTex = renderer.LoadTexture("checkerboard.png");
  basicShader = renderer.LoadShader("default.vert.glsl", "default.frag.glsl");
  auto skyboxCubemap = renderer.LoadCubemap(
      "Cubemap/skyrender0004.png", "Cubemap/skyrender0001.png",
      "Cubemap/skyrender0003.png", "Cubemap/skyrender0006.png",
      "Cubemap/skyrender0002.png", "Cubemap/skyrender0005.png");
  skyboxCubemap->label("Skybox cubemap");

  enemyAnim = new MeshAnimation("Role_T.anm");

  InitWorld();
}

void TutorialGame::UpdateGame(float dt) {
  UpdateKeys();

  constexpr float fixedTimestep =  1.0f / 60.0f;

  if (useGravity) {
    Debug::Print("(G)ravity on", Vector2(5, 95), Debug::RED);
  } else {
    Debug::Print("(G)ravity off", Vector2(5, 95), Debug::RED);
  }

  Debug::DrawLine(Vector3(), Vector3(100, 0, 0), Vector4(1, 0, 0, 1));
  Debug::DrawLine(Vector3(), Vector3(0, 100, 0), Vector4(0, 1, 0, 1));
  Debug::DrawLine(Vector3(), Vector3(0, 0, 100), Vector4(0, 0, 1, 1));

  float slowMotionFactor = slowMotion ? 0.25f : 1.0f;

  const int cCollisionSteps = 1;
  static float accumalator = 0.0f;
  accumalator += dt * slowMotionFactor;

  while (accumalator >= fixedTimestep) {
    physics.Update(fixedTimestep, cCollisionSteps, &tempAllocator,
                   &jobSystem);
    accumalator -= fixedTimestep;
  }

  interpolationAlpha = accumalator / fixedTimestep;

  SyncPhysicsToTransforms(fixedTimestep);
}

// iterate ECS entities with a Jolt BodyID
void TutorialGame::SyncPhysicsToTransforms(float fixedTimestep) {
  ecs::Ecs& registry = scene.getEcs();
  auto view = registry.view<JPH::BodyID, components::Transform>();
  std::vector<JPH::BodyID> bodyIds;
  std::vector<components::Transform*> transforms;

  view.each([&](JPH::BodyID& bodyId, components::Transform& transform) { 
      bodyIds.push_back(bodyId);
      transforms.push_back(&transform);
  });

  if (bodyIds.empty())
    return;

  JPH::BodyLockMultiRead lock(physics.GetBodyLockInterface(), bodyIds.data(),
                              static_cast<int>(bodyIds.size()));

  for (size_t i = 0; i < bodyIds.size(); ++i) {

    const JPH::Body* body = lock.GetBody(static_cast<int>(i));
    if (!body && !body->IsActive())
      continue;

    auto& compTransform = transforms[i];

    JPH::Vec3 jPos = body->GetPosition();
    JPH::Vec3 jVel = body->GetLinearVelocity();

    JPH::Vec3 interpolatedPos = jPos + jVel * (interpolationAlpha * fixedTimestep);

    JPH::Quat jRot = body->GetRotation();

    Vector3 worldPos(interpolatedPos.GetX(), interpolatedPos.GetY(),
                     interpolatedPos.GetZ());
    Quaternion worldRot(jRot.GetX(), jRot.GetY(), jRot.GetZ(), jRot.GetW());

    ecs::Entity parentEntity = compTransform->getParent();

    if (parentEntity.isValid() && parentEntity.hasAllComponents<components::Transform>()) {
      const Matrix4& parentGlobal =
          parentEntity.getComponents<components::Transform>().getGlobal();
      Matrix4 parentInverse = Matrix::Inverse(parentGlobal);

      Vector4 localPos4 =
          parentInverse * Vector4(worldPos.x, worldPos.y, worldPos.z, 1.0f);

      compTransform->getLocalMut()
          .SetPosition(Vector3(localPos4.x, localPos4.y, localPos4.z))
          .SetOrientation(
              worldRot); 
    } else {
      compTransform->getLocalMut().SetPosition(worldPos).SetOrientation(worldRot);
    }
  }
}

void TutorialGame::UpdateKeys() {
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

  if (Window::GetKeyboard()->KeyPressed(KeyCodes::R)) {
    ecs::Entity camEntity = scene.getActiveCamera();

    Vector3 camPos = camEntity.getComponents<components::Transform>().getLocal().GetPosition();

    Vector2 screenMouse = Window::GetMouse()->GetAbsolutePosition();
    Vector2i screenSize = Window::GetWindow()->GetScreenSize();

    Vector3 nearPos = Vector3(screenMouse.x, screenMouse.y, 0.0f);
    Vector3 farPos = Vector3(screenMouse.x, screenMouse.y, 1.0f);

    Vector3 a = Unproject(nearPos, camEntity);
    Vector3 b = Unproject(farPos, camEntity);
    Vector3 c = Vector::Normalise(b - a);

    ecs::Entity hitEntity = RaycastFind(Vec3(camPos.x, camPos.y, camPos.z), c);
    
    if (hitEntity.isValid()) {
      if (hitEntity.hasAllComponents<components::Name>()) {
        std::cout << "Hit entity: "
                  << hitEntity.getComponents<components::Name>().name
                  << std::endl;
      } else {
        std::cout << "Hit entity with no name component" << std::endl;
      }
    }
    else {
        std::cout << "No entity hit" << std::endl;
    }
  }

  if (Window::GetKeyboard()->KeyDown(KeyCodes::SHIFT)) {
    slowMotion = true;
  } else {
    slowMotion = false;
  }
}

void TutorialGame::InitWorld() {
  scene.clear();

  contactListener = new MyContactListener();

  physics.SetContactListener(contactListener);

  bodyInterface = &physics.GetBodyInterface();

  // Camera
  auto cameraEntity = scene.createEntity("Camera");
  auto& camTransform = cameraEntity.addComponent<components::Transform>();
  camTransform.getLocalMut()
      .SetPosition({settings::Tutorial::CameraStartX,
                    settings::Tutorial::CameraStartY,
                    settings::Tutorial::CameraStartZ})
      .SetOrientation(Quaternion::AxisAngleToQuaterion(
          Vector3(1, 0, 0), settings::Tutorial::CameraStartPitch));
  auto& camComp = cameraEntity.addComponent<components::PerspectiveCameraZO>(
      components::PerspectiveCamera::Params{
          .fov = settings::Tutorial::CameraFov,
          .aspect = Window::GetWindow()->GetScreenAspect(),
      });
  camComp.setSkybox(skybox);

  // Directional light
  auto lightEntity = scene.createEntity("DirectionalLight");
  lightEntity.addComponent<components::DirectionalLight>(
      components::DirectionalLight{
          .direction = settings::Tutorial::LightDirection,
          .color = settings::Tutorial::LightColor,
          .intensity = settings::Tutorial::LightIntensity,
      });

  InitMixedGridWorld(
      settings::Tutorial::GridRows, settings::Tutorial::GridCols, settings::Tutorial::GridLayers,
                     settings::Tutorial::RowSpacing,
                     settings::Tutorial::ColSpacing,
                     settings::Tutorial::LayerSpacing);

  InitDefaultFloor();

  physics.OptimizeBroadPhase();
}

/*

A single function to add a large immoveable cube to the bottom of our world

*/
ecs::Entity TutorialGame::AddFloorToWorld(std::string name,
                                          const Vector3& position) {
  auto entity = scene.createEntity(name);

  Vector3 floorSize =
      Vector3(settings::Tutorial::FloorScaleX, settings::Tutorial::FloorScaleY,
              settings::Tutorial::FloorScaleZ);

  auto& transform = entity.addComponent<components::Transform>();
  transform.getLocalMut().SetPosition(position).SetScale(floorSize);

  entity.addComponent<Rendering::Mesh>(cubeMesh);

  // TODO: Add material

  BoxShapeSettings floorShapeSettings(
      Vec3(floorSize.x * 0.5f, floorSize.y * 0.5f, floorSize.z * 0.5f));
  floorShapeSettings.SetEmbedded();

  ShapeSettings::ShapeResult floorShapeResult = floorShapeSettings.Create();
  ShapeRefC floorShape = floorShapeResult.Get();

  BodyCreationSettings floorSettings(
      floorShape, RVec3(position.x, position.y, position.z), Quat::sIdentity(),
      EMotionType::Static, Layers::NON_MOVING);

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
                                           float radius, float inverseMass,
                                           bool isStatic) {
  auto entity = scene.createEntity(name);

  auto& transform = entity.addComponent<components::Transform>();
  transform.getLocalMut().SetPosition(position).SetScale(
      {radius, radius, radius});

  entity.addComponent<Rendering::Mesh>(sphereMesh);

  entity.addComponent<components::Color>(
      NCL::Maths::Vector4(1.0f, 0.0f, 0.0f, 1.0f));

  // TODO: Add material

  EMotionType motionType =
      isStatic ? EMotionType::Static : EMotionType::Dynamic;

  auto layer = isStatic ? Layers::NON_MOVING : Layers::MOVING;

  BodyCreationSettings sphereSettings(new SphereShape(radius),
                                      RVec3(position.x, position.y, position.z),
                                      Quat::sIdentity(), motionType, layer);

  if (!isStatic) {
    sphereSettings.mOverrideMassProperties =
        EOverrideMassProperties::CalculateInertia;
    sphereSettings.mMassPropertiesOverride.mMass = 1 / inverseMass;
    sphereSettings.mRestitution = settings::Tutorial::SphereRestitution;
    sphereSettings.mGravityFactor = settings::Tutorial::SphereGravityScale;
    sphereSettings.mFriction = settings::Tutorial::SphereFriction;
  }

  Body* sphere = bodyInterface->CreateBody(sphereSettings);

  EActivation activationMode =
      isStatic ? EActivation::DontActivate : EActivation::Activate;

  bodyInterface->AddBody(sphere->GetID(), activationMode);

  entity.addComponent<JPH::BodyID>(sphere->GetID());

  return entity;
}

ecs::Entity TutorialGame::AddCubeToWorld(std::string name,
                                         const Vector3& position,
                                         Vector3 dimensions,
                                         float inverseMass, bool isStatic) {
  auto entity = scene.createEntity(name);

  auto& transform = entity.addComponent<components::Transform>();
  transform.getLocalMut().SetPosition(position).SetScale(dimensions);

  entity.addComponent<Rendering::Mesh>(cubeMesh);

  entity.addComponent<components::Color>(
      NCL::Maths::Vector4(0.0f, 0.0f, 1.0f, 1.0f));

  // TODO: Add material

  BoxShapeSettings cubeShapeSettings(
      Vec3(dimensions.x * 0.5f, dimensions.y * 0.5f, dimensions.z * 0.5f));
  cubeShapeSettings.SetEmbedded();

  ShapeSettings::ShapeResult cubeShapeResult = cubeShapeSettings.Create();
  ShapeRefC cubeShape = cubeShapeResult.Get();

  EMotionType motionType =
      isStatic ? EMotionType::Static : EMotionType::Dynamic;

  auto layer = isStatic ? Layers::NON_MOVING : Layers::MOVING;

  BodyCreationSettings cubeSettings(
      cubeShape, RVec3(position.x, position.y, position.z), Quat::sIdentity(),
      motionType, layer);

  if (!isStatic) {
    cubeSettings.mOverrideMassProperties =
        EOverrideMassProperties::CalculateInertia;
    cubeSettings.mMassPropertiesOverride.mMass = 1 / inverseMass;
    cubeSettings.mGravityFactor = settings::Tutorial::CubeGravityScale;
    cubeSettings.mFriction = settings::Tutorial::CubeFriction;
    cubeSettings.mRestitution = settings::Tutorial::CubeRestitution;
  }

  Body* cube = bodyInterface->CreateBody(cubeSettings);

  EActivation activationMode =
      isStatic ? EActivation::DontActivate : EActivation::Activate;

  bodyInterface->AddBody(cube->GetID(), activationMode);

  entity.addComponent<JPH::BodyID>(cube->GetID());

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

  // TODO: Add material

  BodyCreationSettings playerSettings(
      new CapsuleShape(0.5f, 1.0f), RVec3(position.x, position.y, position.z),
      Quat::sIdentity(), EMotionType::Dynamic, Layers::MOVING);

  playerSettings.mOverrideMassProperties =
      EOverrideMassProperties::CalculateInertia;
  playerSettings.mMassPropertiesOverride.mMass = settings::Tutorial::PlayerMass;

  Body* player = bodyInterface->CreateBody(playerSettings);

  bodyInterface->AddBody(player->GetID(), EActivation::Activate);
  entity.addComponent<JPH::BodyID>(player->GetID());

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

  // TODO: Add material

  BodyCreationSettings enemySettings(
      new CapsuleShape(0.5f, 1.0f), RVec3(position.x, position.y, position.z),
      Quat::sIdentity(), EMotionType::Dynamic, Layers::MOVING);

  enemySettings.mOverrideMassProperties =
      EOverrideMassProperties::CalculateInertia;
  enemySettings.mMassPropertiesOverride.mMass = settings::Tutorial::EnemyMass;

  Body* enemy = bodyInterface->CreateBody(enemySettings);

  bodyInterface->AddBody(enemy->GetID(), EActivation::Activate);

  entity.addComponent<JPH::BodyID>(enemy->GetID());

  return entity;
}

void TutorialGame::InitDefaultFloor() {
  auto e =
      AddFloorToWorld("Floor", Vector3(0, settings::Tutorial::FloorPosY, 0));
  e.addComponent<components::Color>(settings::Tutorial::FloorColor);
}

void TutorialGame::InitGameExamples() {
  AddPlayerToWorld("Player", Vector3(0, 5, 0));
  AddEnemyToWorld("Enemy", Vector3(5, 5, 0));
}

void TutorialGame::InitFixedConstraint(int numBodies,
                                       const Vector3& startPosition) {
  Ref<GroupFilterTable> groupFilter = new GroupFilterTable(numBodies);
  for (CollisionGroup::SubGroupID i = 0; i < numBodies - 1; ++i) {
    groupFilter->DisableCollision(i, i + 1);
  }

  for (int randomness = 0; randomness < 2; ++randomness) {
    CollisionGroup::GroupID groupId = randomness;

    RVec3 position(startPosition.x, startPosition.y,
                   startPosition.z - randomness * 5.0f);
    ecs::Entity topEntity = AddSphereToWorld(
        "Sphere", Vector3(position.GetX(), position.GetY(), position.GetZ()),
        settings::Tutorial::SphereRadius, 0.1f, true);

    default_random_engine random;
    uniform_real_distribution<float> displacement(-1.0f, 1.0f);

    std::vector<ecs::Entity> segmentEntities;
    segmentEntities.push_back(topEntity);

    for (int i = 1; i < numBodies; ++i) {
      Quat rotation;
      if (randomness == 0) {
        position += Vec3(settings::Tutorial::SphereRadius, 0, 0);
        rotation = Quat::sIdentity();
      } else {
        position +=
            Vec3(settings::Tutorial::SphereRadius + abs(displacement(random)),
                 displacement(random), displacement(random));
        rotation = Quat::sRandom(random);
      }

      ecs::Entity segmentEntity = AddSphereToWorld(
          "Sphere", Vector3(position.GetX(), position.GetY(), position.GetZ()),
          settings::Tutorial::SphereRadius, 0.1f);

      segmentEntities.push_back(segmentEntity);
    }

    Body* prev = nullptr;

    const BodyLockInterface& lockInterface = physics.GetBodyLockInterface();
    {
      BodyLockWrite lock(lockInterface, topEntity.getComponents<JPH::BodyID>());
      if (lock.Succeeded()) {
        Body& top = lock.GetBody();

        prev = &top;
      }
    }

    for (int i = 1; i < segmentEntities.size(); ++i) {
      bodyInterface->SetCollisionGroup(
          segmentEntities[i].getComponents<JPH::BodyID>(),
          CollisionGroup(groupFilter, groupId, CollisionGroup::SubGroupID(i)));
      const BodyLockInterface& segmentLockInterface =
          physics.GetBodyLockInterface();
      {
        BodyLockWrite segmentLock(
            segmentLockInterface,
            segmentEntities[i].getComponents<JPH::BodyID>());

        Body& segment = segmentLock.GetBody();

        FixedConstraintSettings settings;
        settings.mAutoDetectPoint = true;

        JPH::TwoBodyConstraint* joltConstraint = settings.Create(
            const_cast<Body&>(*prev), const_cast<Body&>(segment));

        physics.AddConstraint(joltConstraint);

        prev = &segment;
      }
    }
  }
}

void TutorialGame::InitHingeConstraint(int numBodies, const Vector3& startPosition,
                         float MinAngle, float MaxAngle) {
  Ref<GroupFilterTable> groupFilter = new GroupFilterTable(numBodies);
  for (CollisionGroup::SubGroupID i = 0; i < numBodies - 1; ++i) {
    groupFilter->DisableCollision(i, i + 1);
  }

  CollisionGroup::GroupID groupId;


  for (int randomness = 0; randomness < 2; ++randomness) {
    groupId = CollisionGroup::GroupID(randomness);

    RVec3 position(startPosition.x, startPosition.y, startPosition.z -randomness * 5.0f);

    std::vector<ecs::Entity> segmentEntities;
    ecs::Entity topEntity;

    topEntity = AddCubeToWorld("Top", Vector3(position.GetX(), position.GetY(), position.GetZ()),
                     Vector3(settings::Tutorial::CubeDimension, settings::Tutorial::CubeDimension, settings::Tutorial::CubeDimension),
        0.1f, true);

    segmentEntities.push_back(topEntity);

    default_random_engine random;
    uniform_real_distribution<float> displacement(-1.0f, 1.0f);

    for (int i = 1; i < numBodies; ++i)
    {
      Quat rotation;
      if (randomness == 0)
      {
        position += Vec3(settings::Tutorial::CubeDimension, 0, 0);
        rotation = Quat::sIdentity();
      }
      else
      {
          position += Vec3(settings::Tutorial::CubeDimension + abs(displacement(random)),
                         displacement(random), displacement(random));
        rotation = Quat::sRandom(random);
      }

      ecs::Entity segmentEntity =
          AddCubeToWorld("Segment", Vector3(position.GetX(), position.GetY(), position.GetZ()),
                         Vector3(settings::Tutorial::CubeDimension,
                                 settings::Tutorial::CubeDimension,
                                 settings::Tutorial::CubeDimension));

      segmentEntities.push_back(segmentEntity);
    }

    
    Body* prev = nullptr;

    const BodyLockInterface& lockInterface = physics.GetBodyLockInterface();
    {
      BodyLockWrite lock(lockInterface, topEntity.getComponents<JPH::BodyID>());
      if (lock.Succeeded()) {
        Body& top = lock.GetBody();

        prev = &top;
      }
    }

    for (int i = 1; i < segmentEntities.size(); ++i) {
      bodyInterface->SetCollisionGroup(
          segmentEntities[i].getComponents<JPH::BodyID>(),
          CollisionGroup(groupFilter, groupId, CollisionGroup::SubGroupID(i)));
      const BodyLockInterface& segmentLockInterface =
          physics.GetBodyLockInterface();
      {
        BodyLockWrite segmentLock(
            segmentLockInterface,
            segmentEntities[i].getComponents<JPH::BodyID>());

        Body& segment = segmentLock.GetBody();

        HingeConstraintSettings settings;

        Vec3 position = segment.GetPosition();

        if ((i & 1) == 0) {
          settings.mPoint1 = settings.mPoint2 =
              position + Vec3(-0.5f * settings::Tutorial::CubeDimension, 0,
                              0.5f * settings::Tutorial::CubeDimension);
          settings.mHingeAxis1 = settings.mHingeAxis2 = Vec3::sAxisY();
          settings.mNormalAxis1 = settings.mNormalAxis2 = Vec3::sAxisX();
        } else {
          settings.mPoint1 = settings.mPoint2 =
              position + Vec3(-0.5f * settings::Tutorial::CubeDimension,
                              -0.5f * settings::Tutorial::CubeDimension, 0);
          settings.mHingeAxis1 = settings.mHingeAxis2 = Vec3::sAxisZ();
          settings.mNormalAxis1 = settings.mNormalAxis2 = Vec3::sAxisX();
        }

        settings.mLimitsMin = MinAngle * (JPH_PI / 180.0f);
        settings.mLimitsMax = MaxAngle * (JPH_PI / 180.0f);

        physics.AddConstraint(settings.Create(const_cast<Body&>(*prev),
                                              const_cast<Body&>(segment)));

        prev = &segment;
      }
    }
  }
}

Vector3 TutorialGame::Unproject(const Vector3& screenPos,
                                   ecs::Entity& camEntity) {
  Vector2i screenSize = Window::GetWindow()->GetScreenSize();

  auto& perspectiveCam =
      camEntity.getComponents<components::PerspectiveCameraZO>();

  auto& camTransform = camEntity.getComponents<components::Transform>();

  Matrix4 proj = perspectiveCam.getProjectionMatrix();

  Matrix4 invProj = Matrix::Inverse(proj);

  Vector4 clipSpace = Vector4((screenPos.x / screenSize.x) * 2.0f - 1.0f,
                            (screenPos.y / screenSize.y) * 2.0f - 1.0f,
                              screenPos.z, 1.0f);

  Vector4 viewSpace = invProj * clipSpace;

  if (viewSpace.w != 0.0f) {
    viewSpace /= viewSpace.w;
    viewSpace.w = 1.0f;
  }

  Matrix4 camWorld = camTransform.getGlobal();
  Vector4 worldSpace = camWorld * viewSpace;

  return Vector3(worldSpace.x, worldSpace.y, worldSpace.z);
}

ecs::Entity TutorialGame::RaycastFind(const Vec3& rayOrigin, const Vector3& dir,
                               const float rayLength) { 
    RayCast ray{rayOrigin, JPH::Vec3(dir.x * rayLength, dir.y * rayLength,
                                    dir.z * rayLength)};
    AllHitCollisionCollector<RayCastBodyCollector> collector;
    physics.GetBroadPhaseQuery().CastRay(ray, collector);

    int numHits = static_cast<int>(collector.mHits.size());
    BroadPhaseCastResult* results = collector.mHits.data();

    if (numHits == 0) {
        return ecs::Entity::null();
    }

    const BroadPhaseCastResult* closestHit = &results[1];

    for (int i = 0; i < numHits; ++i) {
      if (results[i].mFraction < closestHit->mFraction) {
        closestHit = &results[i];
      }
    }

    const auto& hit = closestHit;

    ecs::Ecs& registry = scene.getEcs();
    JPH::BodyID hitBodyId = hit->mBodyID;

    ecs::Entity hitEntity;
    bool found = false;

    auto view = registry.view<JPH::BodyID>();
    for (auto entity : view) {
        if (view.get<JPH::BodyID>(entity) == hitBodyId) {
            hitEntity = ecs::Entity(entity, registry);
            found = true;
            break;
        }
    }

    if (found)
    {
        return hitEntity;
    }

    return ecs::Entity::null();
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
                                      float rowSpacing, float colSpacing, float layerSpacing) {
  float sphereRadius = settings::Tutorial::SphereRadius;
  float cubeDim = settings::Tutorial::CubeDimension;
  Vector3 cubeDims = Vector3(cubeDim, cubeDim, cubeDim);

  for (int y = settings::Tutorial::SpawnHeight;
       y < settings::Tutorial::SpawnHeight + numLayers * layerSpacing;
       y += layerSpacing) {
    for (int x = 0; x < numCols; ++x) {
      for (int z = 0; z < numRows; ++z) {
        Vector3 position = Vector3(
            x * colSpacing, y, z * rowSpacing);

        if (rand() % 2) {
          AddCubeToWorld("Cube", position, cubeDims,
                         settings::Tutorial::CubeMass);
        } else {
          AddSphereToWorld("Sphere", position, sphereRadius,
                           settings::Tutorial::SphereMass);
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
