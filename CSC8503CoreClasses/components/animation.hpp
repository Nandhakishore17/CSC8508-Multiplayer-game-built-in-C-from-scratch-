#pragma once

namespace components {
struct Animation {
  // Internal, don't modify
  uint32_t jointOffset;
  uint32_t jointCount;
  uint32_t frameCount;
  float frameRate;

  // Can be modified
  /// Current frame of the animation. Fractional frames are valid and will be
  /// rounded down.
  float frame = 0.f;
  /// Whether the animation is currently running or not. If false, the animation
  /// will not advance when update is called, but can still be advanced manually
  /// by calling advance.
  bool running = true;
  /// Speed multiplier for the animation. 1.f is normal speed, 0.5f is half
  /// speed, etc.
  float speed = 1.f;

  [[nodiscard]] uint32_t getCurrentFrame() const {
    return static_cast<uint32_t>(frame);
  }

  [[nodiscard]] uint32_t getCurrentJointDataIndex() const {
    return jointOffset + getCurrentFrame() * jointCount;
  }

  /// Advances the animation by the given delta time, if it's running.
  void update(float dt) {
    if (running) {
      advance(dt);
    }
  }

  /// Advances the animation by the given delta time, regardless of whether it's
  /// running or not.
  void advance(float dt) {
    frame += dt * frameRate * speed;
    while (frame >= float(frameCount)) {
      frame -= float(frameCount);
    }
  }
};
} // namespace components
