#include "TestGame.h"

#include "components/camera.hpp"
#include "components/color.hpp"
#include "components/lights.hpp"
#include "components/player.hpp"
#include "components/transform.hpp"

#include "settings/PhysicsSettings.hpp"
#include "settings/PlayerSettings.hpp"
#include "settings/WorldSettings.hpp"
#include "settings/ParticleSettings.hpp"
#include "settings/InputSettings.hpp"

#include "Debug.h"
#include "Window.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <Xinput.h>
#pragma comment(lib, "xinput.lib")
#endif

#include <cmath>
#include <cstdlib>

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

  GamepadState PollGamepad() {
    GamepadState gp;
#ifdef _WIN32
    XINPUT_STATE state{};
    if (XInputGetState(0, &state) == ERROR_SUCCESS) {
      gp.connected = true;
      float lx = state.Gamepad.sThumbLX / 32767.0f;
      float ly = state.Gamepad.sThumbLY / 32767.0f;
      if (fabsf(lx) < settings::Input::GamepadDeadzone) lx = 0;
      if (fabsf(ly) < settings::Input::GamepadDeadzone) ly = 0;
      gp.leftX = lx;
      gp.leftY = ly;
      gp.aButton = (state.Gamepad.wButtons & XINPUT_GAMEPAD_A) != 0;
    }
#endif
    return gp;
  }
} // namespace

TestGame::TestGame(NCL::Scene& scene, GameTechRendererInterface& inRenderer,
                   PhysicsSystem& inPhysics)
    : scene(scene), renderer(inRenderer), physics(inPhysics) {
  srand(static_cast<unsigned>(time(nullptr)));
  InitialiseAssets();
}

void TestGame::InitialiseAssets() {
  cubeMesh = renderer.LoadMesh("cube.msh");
  capsuleMesh = renderer.LoadMesh("capsule.msh");
  sphereMesh = renderer.LoadMesh("sphere.msh");
  basicShader =
      renderer.LoadShader("default.vert.glsl", "default.frag.glsl");
  InitWorld();
}

void TestGame::InitWorld() {
  scene.clear();
  physics.Clear();
  particles.clear();

  // Camera
  cameraEntity = scene.createEntity("Camera");
  auto& camTransform = cameraEntity.addComponent<components::Transform>();
  camTransform.getLocalMut()
      .SetPosition({settings::World::CameraStartX,
                    settings::World::CameraStartY,
                    settings::World::CameraStartZ})
      .SetOrientation(Quaternion::AxisAngleToQuaterion(
          Vector3(1, 0, 0), settings::World::CameraStartPitch));
  cameraEntity.addComponent<components::PerspectiveCameraZO>(
      components::PerspectiveCamera::PerspectiveParams{
          .fov = settings::World::CameraFov,
          .aspect = Window::GetWindow()->GetScreenAspect(),
      });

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
      .SetScale({settings::World::FloorScaleX,
                 settings::World::FloorScaleY,
                 settings::World::FloorScaleZ});
  floorEntity.addComponent<Rendering::Mesh>(cubeMesh);
  floorEntity.addComponent<components::Color>(settings::World::FloorColor);
  floorEntity.addComponent<components::BoxCollider>(components::BoxCollider{
      .halfSize = {settings::World::FloorHalfX,
                   settings::World::FloorHalfY,
                   settings::World::FloorHalfZ},
  });

  // Player capsule
  playerEntity = scene.createEntity("Player");
  auto& pTransform = playerEntity.addComponent<components::Transform>();
  pTransform.getLocalMut()
      .SetPosition({0, settings::Player::GroundY, 0})
      .SetScale({settings::Player::ScaleX,
                 settings::Player::ScaleY,
                 settings::Player::ScaleZ});
  playerEntity.addComponent<Rendering::Mesh>(capsuleMesh);
  playerEntity.addComponent<components::Color>(settings::Player::Color);
  playerEntity.addComponent<components::PlayerTag>();
  playerEntity.addComponent<components::Velocity>();
  playerEntity.addComponent<components::SimplePhysics>(components::SimplePhysics{
      .mass = settings::Player::Mass,
      .gravityScale = settings::Player::GravityScale,
      .linearDamping = settings::Physics::LinearDamping,
      .groundY = settings::Player::GroundY,
      .groundHalfExtentX = settings::World::FloorHalfX,
      .groundHalfExtentZ = settings::World::FloorHalfZ,
      .grounded = true,
  });
  playerEntity.addComponent<components::BoxCollider>(components::BoxCollider{
      .halfSize = {settings::Player::ColliderHalfX,
                   settings::Player::ColliderHalfY,
                   settings::Player::ColliderHalfZ},
  });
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

  SpawnRandomObjects();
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
    float size = RandF(settings::World::CubeSizeMin,
                       settings::World::CubeSizeMax);
    float halfExt = size * 0.5f;
    float limit = FLOOR_HALF - halfExt;
    float groundY = halfExt;

    float x = 0, z = 0;
    bool found = false;
    for (int attempt = 0; attempt < MAX_PLACE_ATTEMPTS; ++attempt) {
      x = RandF(-limit, limit);
      z = RandF(-limit, limit);
      if (!overlaps(x, z, halfExt, halfExt)) { found = true; break; }
    }
    if (!found) continue;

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
    e.addComponent<components::Velocity>();
    e.addComponent<components::SimplePhysics>(components::SimplePhysics{
        .mass = size * size * size,
        .gravityScale = settings::World::ObjectGravityScale,
        .linearDamping = settings::Physics::LinearDamping,
        .friction = settings::Physics::ObjectFriction,
        .groundY = groundY,
        .groundHalfExtentX = settings::World::FloorHalfX,
        .groundHalfExtentZ = settings::World::FloorHalfZ,
        .grounded = true,
    });
    e.addComponent<components::BoxCollider>(components::BoxCollider{
        .halfSize = {halfExt, halfExt, halfExt},
    });
  }

  for (int i = 0; i < numSpheres; ++i) {
    float radius = RandF(settings::World::SphereRadiusMin,
                         settings::World::SphereRadiusMax);
    float limit = FLOOR_HALF - radius;
    float groundY = radius;

    float x = 0, z = 0;
    bool found = false;
    for (int attempt = 0; attempt < MAX_PLACE_ATTEMPTS; ++attempt) {
      x = RandF(-limit, limit);
      z = RandF(-limit, limit);
      if (!overlaps(x, z, radius, radius)) { found = true; break; }
    }
    if (!found) continue;

    placed.push_back({x, z, radius, radius});

    auto e = scene.createEntity("Sphere_" + std::to_string(i));
    auto& t = e.addComponent<components::Transform>();
    t.getLocalMut().SetPosition({x, groundY, z}).SetScale(
        {radius, radius, radius});
    e.addComponent<Rendering::Mesh>(sphereMesh);
    e.addComponent<components::Color>(NCL::Maths::Vector4{
        RandF(settings::World::ObjectColorMin, settings::World::ObjectColorMax),
        RandF(settings::World::ObjectColorMin, settings::World::ObjectColorMax),
        RandF(settings::World::ObjectColorMin, settings::World::ObjectColorMax),
        1.0f});
    e.addComponent<components::Velocity>();
    e.addComponent<components::SimplePhysics>(components::SimplePhysics{
        .mass = radius * radius * radius,
        .gravityScale = settings::World::ObjectGravityScale,
        .linearDamping = settings::Physics::LinearDamping,
        .friction = settings::Physics::ObjectFriction,
        .groundY = groundY,
        .groundHalfExtentX = settings::World::FloorHalfX,
        .groundHalfExtentZ = settings::World::FloorHalfZ,
        .grounded = true,
    });
    e.addComponent<components::BoxCollider>(components::BoxCollider{
        .halfSize = {radius, radius, radius},
    });
  }
}

void TestGame::HandlePlayerInput(float dt) {
  if (!playerEntity.isValid()) return;

  auto& vel = playerEntity.getComponents<components::Velocity>();
  auto& phys = playerEntity.getComponents<components::SimplePhysics>();

  float moveX = 0;
  float moveZ = 0;
  bool jump = false;

  // Keyboard input
  const Keyboard* kb = Window::GetKeyboard();
  bool kbActive = false;
  if (kb) {
    if (kb->KeyDown(KeyCodes::W)) { moveZ += 1.0f; kbActive = true; }
    if (kb->KeyDown(KeyCodes::S)) { moveZ -= 1.0f; kbActive = true; }
    if (kb->KeyDown(KeyCodes::A)) { moveX -= 1.0f; kbActive = true; }
    if (kb->KeyDown(KeyCodes::D)) { moveX += 1.0f; kbActive = true; }
    if (kb->KeyPressed(KeyCodes::SPACE)) { jump = true; kbActive = true; }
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
      if (gp.aButton) jump = true;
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
  vel.linear.x = moveX * settings::Player::MoveSpeed;
  vel.linear.z = moveZ * settings::Player::MoveSpeed;

  // Jump
  if (jump && phys.grounded) {
    vel.linear.y = settings::Player::JumpForce;
    phys.grounded = false;
  }
}

void TestGame::UpdatePhysics(float dt) {
  auto view = scene.view<components::Transform, components::Velocity,
                         components::SimplePhysics>();

  for (auto [eId, transform, vel, phys] : view.each()) {
    // Gravity (always applied; ground clamp prevents falling through)
    vel.linear.y += settings::Physics::Gravity * phys.gravityScale * dt;

    // Air damping (frame-rate independent)
    float damping = powf(phys.linearDamping, dt);
    vel.linear.x *= damping;
    vel.linear.z *= damping;

    // Ground friction (stronger horizontal slowdown when on ground)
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

  // AABB collision detection between dynamic entities with BoxCollider
  auto colView = scene.view<components::Transform, components::Velocity,
                            components::SimplePhysics, components::BoxCollider>();

  auto it = colView.begin();
  auto end = colView.end();
  for (; it != end; ++it) {
    auto jt = it;
    ++jt;
    for (; jt != end; ++jt) {
      auto& tA = colView.get<components::Transform>(*it);
      auto& tB = colView.get<components::Transform>(*jt);
      auto& colA = colView.get<components::BoxCollider>(*it);
      auto& colB = colView.get<components::BoxCollider>(*jt);

      Vector3 posA = tA.getLocal().GetPosition();
      Vector3 posB = tB.getLocal().GetPosition();

      float dx = posB.x - posA.x;
      float dy = posB.y - posA.y;
      float dz = posB.z - posA.z;

      float overlapX = (colA.halfSize.x + colB.halfSize.x) - fabsf(dx);
      float overlapY = (colA.halfSize.y + colB.halfSize.y) - fabsf(dy);
      float overlapZ = (colA.halfSize.z + colB.halfSize.z) - fabsf(dz);

      if (overlapX <= 0 || overlapY <= 0 || overlapZ <= 0)
        continue;

      // Resolve along axis of minimum penetration with impulse
      auto& velA = colView.get<components::Velocity>(*it);
      auto& velB = colView.get<components::Velocity>(*jt);
      auto& physA = colView.get<components::SimplePhysics>(*it);
      auto& physB = colView.get<components::SimplePhysics>(*jt);

      float invMassA = 1.0f / physA.mass;
      float invMassB = 1.0f / physB.mass;
      float totalInvMass = invMassA + invMassB;
      float ratioA = invMassA / totalInvMass;
      float ratioB = invMassB / totalInvMass;

      constexpr float restitution = settings::Physics::Restitution;

      if (overlapX <= overlapY && overlapX <= overlapZ) {
        float sign = (dx >= 0) ? 1.0f : -1.0f;
        posA.x -= sign * overlapX * ratioA;
        posB.x += sign * overlapX * ratioB;
        float relVel = velB.linear.x - velA.linear.x;
        float impulse = -(1.0f + restitution) * relVel / totalInvMass;
        velA.linear.x -= impulse * invMassA;
        velB.linear.x += impulse * invMassB;
      } else if (overlapY <= overlapX && overlapY <= overlapZ) {
        float sign = (dy >= 0) ? 1.0f : -1.0f;
        posA.y -= sign * overlapY * ratioA;
        posB.y += sign * overlapY * ratioB;
        float relVel = velB.linear.y - velA.linear.y;
        float impulse = -(1.0f + restitution) * relVel / totalInvMass;
        velA.linear.y -= impulse * invMassA;
        velB.linear.y += impulse * invMassB;
      } else {
        float sign = (dz >= 0) ? 1.0f : -1.0f;
        posA.z -= sign * overlapZ * ratioA;
        posB.z += sign * overlapZ * ratioB;
        float relVel = velB.linear.z - velA.linear.z;
        float impulse = -(1.0f + restitution) * relVel / totalInvMass;
        velA.linear.z -= impulse * invMassA;
        velB.linear.z += impulse * invMassB;
      }

      tA.getLocalMut().SetPosition(posA);
      tB.getLocalMut().SetPosition(posB);
    }
  }

  // Collision between dynamic entities and static colliders (e.g., floor)
  auto& ecs = scene.getEcs();
  auto staticView = ecs.view<components::Transform, components::BoxCollider>(
      entt::exclude<components::Velocity>);

  for (auto [sId, sTrans, sCol] : staticView.each()) {
    Vector3 sPos = sTrans.getLocal().GetPosition();

    for (auto dIt = colView.begin(); dIt != colView.end(); ++dIt) {
      auto& dTrans = colView.get<components::Transform>(*dIt);
      auto& dCol = colView.get<components::BoxCollider>(*dIt);
      auto& dVel = colView.get<components::Velocity>(*dIt);

      Vector3 dPos = dTrans.getLocal().GetPosition();

      float dx = dPos.x - sPos.x;
      float dy = dPos.y - sPos.y;
      float dz = dPos.z - sPos.z;

      float overlapX = (dCol.halfSize.x + sCol.halfSize.x) - fabsf(dx);
      float overlapY = (dCol.halfSize.y + sCol.halfSize.y) - fabsf(dy);
      float overlapZ = (dCol.halfSize.z + sCol.halfSize.z) - fabsf(dz);

      if (overlapX <= 0 || overlapY <= 0 || overlapZ <= 0)
        continue;

      constexpr float staticRestitution = settings::Physics::StaticRestitution;

      if (overlapX <= overlapY && overlapX <= overlapZ) {
        float sign = (dx >= 0) ? 1.0f : -1.0f;
        dPos.x += sign * overlapX;
        dVel.linear.x = -dVel.linear.x * staticRestitution;
      } else if (overlapY <= overlapX && overlapY <= overlapZ) {
        float sign = (dy >= 0) ? 1.0f : -1.0f;
        dPos.y += sign * overlapY;
        dVel.linear.y = -dVel.linear.y * staticRestitution;
      } else {
        float sign = (dz >= 0) ? 1.0f : -1.0f;
        dPos.z += sign * overlapZ;
        dVel.linear.z = -dVel.linear.z * staticRestitution;
      }

      dTrans.getLocalMut().SetPosition(dPos);
    }
  }
}

void TestGame::UpdateParticles(float dt) {
  if (!playerEntity.isValid()) return;
  if (!playerEntity.hasAllComponents<components::ParticleEmitter>()) return;

  auto& emitter =
      playerEntity.getComponents<components::ParticleEmitter>();
  auto playerPos =
      playerEntity.getComponents<components::Transform>().getLocal().GetPosition();
  auto& vel = playerEntity.getComponents<components::Velocity>();
  bool moving = (fabsf(vel.linear.x) > settings::Particle::MovingThreshold ||
                 fabsf(vel.linear.z) > settings::Particle::MovingThreshold);

  // Spawn particles when moving
  if (moving) {
    emitter.spawnTimer += dt;
    float interval = 1.0f / emitter.spawnRate;
    while (emitter.spawnTimer >= interval &&
           static_cast<int>(particles.size()) < emitter.maxParticles) {
      emitter.spawnTimer -= interval;

      auto particle = scene.createEntity("Particle");
      auto& pT = particle.addComponent<components::Transform>();
      Vector3 spawnPos = playerPos;
      spawnPos.x += RandF(-settings::Particle::SpawnOffsetXZ,
                           settings::Particle::SpawnOffsetXZ);
      spawnPos.y += RandF(settings::Particle::SpawnOffsetYMin,
                          settings::Particle::SpawnOffsetYMax);
      spawnPos.z += RandF(-settings::Particle::SpawnOffsetXZ,
                           settings::Particle::SpawnOffsetXZ);
      pT.getLocalMut()
          .SetPosition(spawnPos)
          .SetScale({emitter.particleSize, emitter.particleSize,
                     emitter.particleSize});
      particle.addComponent<Rendering::Mesh>(cubeMesh);

      float alpha = RandF(0.5f, 1.0f);
      particle.addComponent<components::Color>(NCL::Maths::Vector4{
          emitter.particleColor.x, emitter.particleColor.y,
          emitter.particleColor.z, alpha});

      Vector3 pVel{
          RandF(-settings::Particle::VelXZRange,
                 settings::Particle::VelXZRange) * emitter.particleSpeed,
          RandF(settings::Particle::VelYMin,
                settings::Particle::VelYMax) * emitter.particleSpeed,
          RandF(-settings::Particle::VelXZRange,
                 settings::Particle::VelXZRange) * emitter.particleSpeed};

      particles.push_back(ParticleInfo{
          .handle = particle.getHandle(),
          .lifetime = 0.0f,
          .maxLifetime = emitter.particleLifetime,
          .velocity = pVel,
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
    pos.x += p.velocity.x * dt;
    pos.y += p.velocity.y * dt;
    pos.z += p.velocity.z * dt;
    p.velocity.y += settings::Physics::Gravity * settings::Particle::GravityScale * dt;

    float lifeRatio = p.lifetime / p.maxLifetime;
    float scale = settings::Particle::Size * (1.0f - lifeRatio * settings::Particle::ShrinkFactor);
    t.getLocalMut().SetPosition(pos).SetScale({scale, scale, scale});

    if (ecs.all_of<components::Color>(p.handle)) {
      auto& col = ecs.get<components::Color>(p.handle);
      col.color.w = (1.0f - lifeRatio);
    }
  }
}

void TestGame::UpdateCamera(float dt) {
  if (!playerEntity.isValid() || !cameraEntity.isValid()) return;

  auto playerPos =
      playerEntity.getComponents<components::Transform>().getLocal().GetPosition();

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

  camTransform.getLocalMut()
      .SetPosition(newPos)
      .SetOrientation(
          Quaternion::AxisAngleToQuaterion(Vector3(1, 0, 0),
                                          settings::World::CameraFollowPitch));
}

void TestGame::UpdateGame(float dt) {
  HandlePlayerInput(dt);
  UpdatePhysics(dt);
  UpdateParticles(dt);
  UpdateCamera(dt);

  // HUD
  const char* inputStr =
      (activeInput == InputDevice::Gamepad) ? "Gamepad" : "Keyboard";
  Debug::Print(std::string("Input: ") + inputStr, Vector2(5, 5), Debug::WHITE);
  Debug::Print("WASD: Move | Space: Jump | Gamepad: LStick+A",
               Vector2(5, 10), Debug::WHITE);

  if (playerEntity.isValid()) {
    auto pos =
        playerEntity.getComponents<components::Transform>().getLocal().GetPosition();
    char buf[128];
    snprintf(buf, sizeof(buf), "Player: %.1f, %.1f, %.1f", pos.x, pos.y,
             pos.z);
    Debug::Print(buf, Vector2(5, 15), Debug::YELLOW);
  }
}
