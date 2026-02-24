#pragma once

#include "Vector.h"
#include <ecs/entity.hpp>

namespace NCL::CSC8503 {

  enum class ElementType : uint8_t {
    None,
    Electric,
    Water,
    Rock,
  };

  /// Marks an entity as a projectile with an element
  struct Projectile {
    ElementType element = ElementType::None;
    float lifetime = 0.0f;
    float maxLifetime = 3.0f;
    float speed = 40.0f;
    NCL::Maths::Vector3 direction{0, 0, 1};
  };

  /// Marks a power generator that can be turned on
  struct Generator {
    bool isOn = false;
  };

  /// Marks an enemy with an element type
  struct EnemyTag {
    ElementType element = ElementType::None;
    float health = 50.0f;
    bool alive = true;
  };

  /// Cable node for teleportation — stores the handle of the linked node
  struct CableNode {
    ecs::EntityHandle linkedNode = ecs::INVALID_ENTITY_HANDLE;
  };

  /// Pressure plate that requires a minimum mass to activate
  struct PressurePlate {
    float requiredMass = 10.0f;
    bool isActivated = false;
  };

  /// Marks an entity that can be charged by an Electric projectile (e.g. Theta)
  struct ChargeableTag {
    bool isCharged = false;
    float chargeDuration = 15.0f; // seconds the charge lasts
    float chargeTimer = 0.0f;
  };

} // namespace NCL::CSC8503
