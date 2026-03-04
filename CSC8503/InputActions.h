#pragma once

namespace NCL::CSC8503::Input {

  enum class ActiveDevice { Keyboard, Gamepad };

  struct Actions {
    float moveX = 0.0f;       
    float moveZ = 0.0f;       
    bool jumpHeld = false;   
    bool jumpPressed = false; 

    bool switchPressed = false;   
    bool ability1Pressed = false; 
    bool ability2Pressed = false; 
    bool ability3Pressed = false; 
    
    bool connected = false;  
    ActiveDevice activeDevice = ActiveDevice::Keyboard;
  };

  // Call once per frame BEFORE gameplay reads GetActions()
  void UpdateActions();

  // Read-only snapshot for this frame
  const Actions& GetActions();

  // Convenience
  const char* GetActiveDeviceName();

} // namespace NCL::CSC8503::Input