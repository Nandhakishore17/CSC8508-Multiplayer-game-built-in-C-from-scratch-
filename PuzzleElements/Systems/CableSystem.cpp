#include "CableSystem.h"
#include "../ecs/include/ecs/ecs-logger.hpp"
#include "../CSC8503CoreClasses/components/player.hpp"
#include "../CSC8503CoreClasses/components/transform.hpp"
#include "Components/CableComponent.h"
#include "Window.h"
#include <math.h>

using namespace components;
using namespace Events;
using namespace systems;

CableSystem::CableSystem(entt::registry& r, entt::dispatcher& d)
    : registry(r), dispatcher(d) {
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
  if (!kb)
    return;

  // ZETA = 0
  const int ZETA_INDEX = 0;

  entt::entity electricPlayer = entt::null;
  NCL::Maths::Vector3 playerPos;
  components::Transform* playerTransform = nullptr;

  auto playerView = registry.view<PlayerTag, Transform>();
  playerView.each([&](auto entity, PlayerTag& player, Transform& transform) {
    auto& tag = playerView.get<PlayerTag>(entity);
    if (tag.playerIndex == ZETA_INDEX) {
      electricPlayer = entity;
      playerTransform = &playerView.get<Transform>(entity);
      playerPos = playerTransform->getGlobal().GetColumn(3);
    }
  });

  if (electricPlayer == entt::null || !playerTransform)
    return;

  auto cableView = registry.view<CableComponent, Transform>();
  bool hasTeleportedThisFrame = false;

  cableView.each([&](auto entity, CableComponent& cable,
                     Transform& cableTransform) {
    if (hasTeleportedThisFrame)
      return;
    if (!cable.isActive || cable.connectedNode == entt::null)
      return;

    NCL::Maths::Vector3 cablePos = cableTransform.getGlobal().GetColumn(3);
    NCL::Maths::Vector3 diff = playerPos - cablePos;
    float dist = Vector::Length(diff);

    if (dist <= cable.interactRange && kb->KeyPressed(NCL::KeyCodes::E)) {
      if (registry.valid(cable.connectedNode) &&
          registry.all_of<Transform>(cable.connectedNode)) {

        auto& targetTransform = registry.get<Transform>(cable.connectedNode);
        NCL::Maths::Vector3 targetPos =
            targetTransform.getGlobal().GetColumn(3);

        targetPos.y += 1.0f;

        playerTransform->getLocalMut().SetPosition(targetPos);

        // TODO: reset physicobject position and velocity

        hasTeleportedThisFrame = true; // 标记本帧已传送
        ECS_INFO("Electric Player teleported from Cable {} to Cable {}",
                 (int)entity, (int)cable.connectedNode);
      }
    }
  });
}