#pragma once

namespace NCL::CSC8503::Input {

  struct GamepadState {
    bool connected = false;
    float leftX = 0.0f; // -1..+1
    float leftY = 0.0f; // -1..+1
    bool aButton = false;
  };

  // Platform-abstract API (gameplay uses ONLY this)
  GamepadState PollGamepad(int index = 0);
} // namespace CSC8503::Input