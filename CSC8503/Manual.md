# Operation Manual

## Controls

### Keyboard

| Key | Action |
|-----|--------|
| `W` | Move forward |
| `S` | Move backward |
| `A` | Move left |
| `D` | Move right |
| `Space` | Jump |

### Gamepad (XInput)

| Input | Action |
|-------|--------|
| Left Stick | Move |
| A Button | Jump |

> Keyboard and gamepad switch seamlessly; the last used device becomes active.

---

## HUD Display

| Position | Content |
|----------|---------|
| Top-left line 1 | Current input device |
| Top-left line 2 | Control hints |
| Top-left line 3 | Player position (X, Y, Z) |

---

## Game Mechanics

### Player
- Blue capsule mesh
- Particle trail emitted while moving
- Affected by gravity with jump ability
- AABB collider (half-size 0.5 × 1.0 × 0.5)

### Physics
- **Gravity**: downward acceleration of `-25.0`
- **Air Damping**: linear damping factor `0.92`
- **Ground Friction**: cubes/spheres have friction `5.0` when grounded
- **Restitution**: `0.4` between dynamic objects, `0.3` against static objects
- **AABB Collision**: detected between all collider entities and the floor

### Scene
- **Floor**: 50×50 grey plane with collider
- **Cubes**: 5–15 randomly spawned, size range 0.5–2.0, random colours
- **Spheres**: 5–15 randomly spawned, radius range 0.4–1.5, random colours
- All objects spawn within the floor bounds without overlapping
- Camera automatically follows the player

### Particles
- Automatically emitted while the player is moving
- Particles shrink and fade over their lifetime
- Affected by gravity

---

## Settings Files

All tunable parameters are located in `CSC8503CoreClasses/settings/`:

| File | Contents |
|------|----------|
| `PhysicsSettings.hpp` | Gravity, damping, friction, restitution |
| `PlayerSettings.hpp` | Move speed, jump force, mass, scale, colour, collider size |
| `WorldSettings.hpp` | Floor, camera, lighting, object spawning parameters |
| `ParticleSettings.hpp` | Spawn rate, lifetime, speed, size, colour |
| `InputSettings.hpp` | Gamepad stick deadzone |

Edit the `constexpr` values in the corresponding `.hpp` file to adjust game parameters without modifying game logic.

---

## Project Structure

```
CSC8503/                     <- Game executable project
  TestGame.h / .cpp          <- Main game logic
CSC8503CoreClasses/          <- Core class library
  components/                <- ECS components
    player.hpp               <- Player / physics / particle / collider components
    transform.hpp            <- Transform component
    camera.hpp               <- Camera component
    color.hpp                <- Colour component
    lights.hpp               <- Light component
  settings/                  <- Configuration parameters
    PhysicsSettings.hpp
    PlayerSettings.hpp
    WorldSettings.hpp
    ParticleSettings.hpp
    InputSettings.hpp
```
