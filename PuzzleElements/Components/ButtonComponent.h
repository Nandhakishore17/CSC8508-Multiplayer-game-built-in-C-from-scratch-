#pragma once
namespace components {
  enum class ButtonState { Inactive, Active, Completed };

  struct ButtonComponent {

    ButtonState state = ButtonState::Inactive;
    int signalID = -1;

    bool isRepeatable = false; // repeatable/once-only button
    bool isPressed = false;    // is pressed this frame
  };
} // namespace components