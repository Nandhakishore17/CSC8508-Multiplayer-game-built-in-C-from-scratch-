#pragma once

#include "Vector.h"
#include <cstdint>

namespace components {

  // ©¤©¤©¤ Character identity ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤

  enum class CharacterType : uint8_t { Zeta, Theta };

  /// Marks an entity as one of the two co-op characters.
  struct CoopCharacter {
    CharacterType type = CharacterType::Zeta;
    bool isActive = false; // currently controlled by the player
  };

  // ©¤©¤©¤ Zeta abilities ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤

  /// Zap: shoot an electricity projectile
  struct ZapAbility {
    float cooldown = 0.5f;
    float timer = 0.0f;
    float projectileSpeed = 40.0f;
    float projectileLifetime = 2.0f;
    float damage = 10.0f;
  };

  /// Double-jump support
  struct DoubleJump {
    int maxJumps = 2;
    int jumpsRemaining = 2;
  };

  /// Cable-teleportation target marker (placed on cable endpoint entities)
  struct CableEndpoint {
    int cableId = 0; // endpoints sharing the same id form a pair
  };

  /// Attached to Zeta so the teleport system can find cable endpoints
  struct CableTeleporter {
    float interactRadius = 2.0f;
  };

  // ©¤©¤©¤ Theta abilities ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤

  /// Lockdown: Theta sacrifices movement to stay fully still
  struct LockdownAbility {
    bool active = false;
  };

  /// Ground-slam: area-of-effect attack that can trigger pressure plates
  struct GroundSlamAbility {
    float cooldown = 1.5f;
    float timer = 0.0f;
    float radius = 5.0f;
    float force = 30.0f;
  };

  /// Theta can be charged by Zeta's zap
  struct Chargeable {
    bool charged = false;
    float chargeTimer = 0.0f;
    float chargeDuration = 5.0f;
  };

  // ©¤©¤©¤ Vulnerabilities ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤

  struct RockVulnerability { uint8_t _tag = 0; };  // Zeta
  struct WaterVulnerability { uint8_t _tag = 0; }; // Theta

  // ©¤©¤©¤ Puzzle elements ©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤©¤

  /// Pressure plate: only triggered when a heavy entity stands on it.
  struct PressurePlate {
    float requiredMass = 50.0f; // Theta's mass will exceed this
    bool triggered = false;
    int plateId = 0; // used to link to a door / gate
  };

  /// A door / gate controlled by one or more pressure plates.
  struct PuzzleDoor {
    int requiredPlateId = 0;
    bool open = false;
    NCL::Maths::Vector3 closedPos{0, 0, 0};
    NCL::Maths::Vector3 openPos{0, 5, 0};
    float moveSpeed = 4.0f;
  };

  /// Power generator: activated when hit by Zeta's zap.
  struct PowerGenerator {
    bool powered = false;
    int generatorId = 0;
  };

  /// Powered door ¡ª opens when its linked generator is powered.
  struct PoweredDoor {
    int generatorId = 0;
    bool open = false;
    NCL::Maths::Vector3 closedPos{0, 0, 0};
    NCL::Maths::Vector3 openPos{0, 5, 0};
    float moveSpeed = 4.0f;
  };

  /// Water hazard zone (kills Theta, destroyed by Zeta's zap)
  struct WaterHazard {
    float damagePerSecond = 100.0f;
  };

  /// Tag for zap projectile entities
  struct ZapProjectile {
    float lifetime = 0.0f;
    float maxLifetime = 2.0f;
  };

  /// Tag for entities representing the goal / level exit
  struct LevelGoal { uint8_t _tag = 0; };

} // namespace components
