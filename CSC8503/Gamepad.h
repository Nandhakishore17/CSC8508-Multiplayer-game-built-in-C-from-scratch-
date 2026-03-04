#pragma once

namespace NCL::CSC8503::Input {

  struct GamepadState {
    bool connected = false;
    float leftX = 0.0f; 
    float leftY = 0.0f; 
    bool aButton = false;
    bool bButton = false;
    bool xButton = false;
    bool yButton = false;
    bool startButton = false;
  };

 
  GamepadState PollGamepad(int index = 0);
} // namespace CSC8503::Input