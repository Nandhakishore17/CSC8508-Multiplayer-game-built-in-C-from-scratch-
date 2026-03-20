#include "CableSystem.h"
#include "Components/CableComponent.h"
#include "Window.h"
#include "components/player.hpp"
#include "components/transform.hpp"
#include "ecs-logger.hpp"
#include <math.h>

#ifdef _WIN32
#include <Xinput.h>
#pragma comment(lib, "Xinput.lib")
#ifndef ERROR_SUCCESS
#define ERROR_SUCCESS 0
#endif
#endif

#ifdef _PS5
#include "..\\PS5Core\\PS5Controller.h"
#include "..\\PS5Core\\PS5Window.h"
using namespace NCL::PS5;
#endif

using namespace components;
using namespace Events;
using namespace systems;

CableSystem::CableSystem(entt::registry& r, entt::dispatcher& d,
                         JPH::BodyInterface& BI)
    : registry(r), bodyInterface(BI), dispatcher(d), prevInteractDown(false) {
  dispatcher.sink<PuzzleSignalEvent>().connect<&CableSystem::OnSignal>(*this);
}

void CableSystem::BuildSignalMap() {
  signalToCables.clear();
  auto view = registry.view<CableComponent>();
  for (auto entity : view) {
    auto& cable = view.get<CableComponent>(entity);
    if (cable.powerSignalID != -1) {
      signalToCables[cable.powerSignalID].push_back(entity);
    }
  }
}

void CableSystem::OnSignal(const PuzzleSignalEvent& e) {
  auto it = signalToCables.find(e.signalID);
  if (it != signalToCables.end()) {
    for (auto entity : it->second) {
      auto& cable = registry.get<CableComponent>(entity);
      if (cable.powerSignalID == e.signalID) {
        cable.isActive = e.active;
        ECS_INFO("Cable {} active state set to {}", (int)entity, e.active);
      }
    }
  }
}
void CableSystem::Update(float dt) {
  const NCL::Keyboard* kb = NCL::Window::GetKeyboard();
  // NOTE: do not return here if keyboard is null — controllers may be used.
  // if (!kb)
  //   return;

  const int ZETA_INDEX = 0;
  entt::entity electricPlayer = entt::null;
  components::Transform* playerTransform = nullptr;
  NCL::Maths::Vector3 playerPos;

  auto playerView = registry.view<PlayerTag, Transform>();
  playerView.each([&](auto entity, PlayerTag& player, Transform& transform) {
    auto& tag = playerView.get<PlayerTag>(entity);
    if (tag.playerIndex == ZETA_INDEX) {
      electricPlayer = entity;
      playerTransform = &playerView.get<Transform>(entity);
      playerPos = playerTransform->getGlobal().GetColumn(3);
    }
  });

  if (electricPlayer == entt::null)
    return;

  auto cableView = registry.view<CableComponent>();
  bool hasTeleportedThisFrame = false;

  // Gather controller/keyboard interact edge for this frame
  bool interactPressedThisFrame = false;
  bool currentInteractDown = false;

  // Keyboard edge (E)
  if (kb && kb->KeyPressed(NCL::KeyCodes::E)) {
    // KeyPressed is already an edge; treat as press
    interactPressedThisFrame = true;
    currentInteractDown = true;
  } else {
    // Check XInput (Windows)
#ifdef _WIN32
    XINPUT_STATE state{};
    if (XInputGetState(0, &state) == ERROR_SUCCESS) {
      const WORD buttons = state.Gamepad.wButtons;
      bool bDown = (buttons & XINPUT_GAMEPAD_B) != 0;
      currentInteractDown = currentInteractDown || bDown;
      if (bDown && !prevInteractDown) {
        interactPressedThisFrame = true;
      }
    }
#endif

    // Check PS5 controller mapping
#ifdef _PS5
    auto win = static_cast<NCL::PS5::PS5Window*>(NCL::Window::GetWindow());
    if (win && win->GetController()) {
      bool ps5Down = win->GetController()->GetButton(
          1); // B / Circle mapping used elsewhere
      currentInteractDown = currentInteractDown || ps5Down;
      if (ps5Down && !prevInteractDown) {
        interactPressedThisFrame = true;
      }
    }
#endif
  }

  // Update prevInteractDown for next frame
  prevInteractDown = currentInteractDown;

  for (auto entity : cableView) {
    if (hasTeleportedThisFrame)
      break;

    auto& cable = cableView.get<CableComponent>(entity);
    if (!cable.isActive)
      continue;

    if (!registry.valid(cable.startNodeEntity) ||
        !registry.valid(cable.endNodeEntity))
      continue;

    auto* startTrans = registry.try_get<Transform>(cable.startNodeEntity);
    auto* endTrans = registry.try_get<Transform>(cable.endNodeEntity);
    if (!startTrans || !endTrans)
      continue;

    NCL::Maths::Vector3 startPos = startTrans->getGlobal().GetColumn(3);
    NCL::Maths::Vector3 endPos = endTrans->getGlobal().GetColumn(3);

    float distToStart = Vector::Length(playerPos - startPos);
    float distToEnd = Vector::Length(playerPos - endPos);

    entt::entity destinationNode = entt::null;
    NCL::Maths::Vector3 destinationPos;

    if (distToStart <= cable.interactRange) {
      destinationNode = cable.endNodeEntity;
      destinationPos = endPos;
    } else if (distToEnd <= cable.interactRange) {
      destinationNode = cable.startNodeEntity;
      destinationPos = startPos;
    }

    if (destinationNode != entt::null && interactPressedThisFrame) {

      destinationPos.y += 1.0f;

      playerTransform->getLocalMut().SetPosition(destinationPos);

      if (registry.all_of<JPH::BodyID>(electricPlayer)) {
        auto bodyID = registry.get<JPH::BodyID>(electricPlayer);
        bodyInterface.SetPosition(
            bodyID,
            JPH::RVec3(destinationPos.x, destinationPos.y, destinationPos.z),
            JPH::EActivation::Activate);
        bodyInterface.SetLinearVelocity(bodyID, JPH::Vec3::sZero());
      }

      hasTeleportedThisFrame = true;
      ECS_INFO("Zeta teleported via Cable {}. Target Node: {}", (int)entity,
               (int)destinationNode);
    }
  }
}