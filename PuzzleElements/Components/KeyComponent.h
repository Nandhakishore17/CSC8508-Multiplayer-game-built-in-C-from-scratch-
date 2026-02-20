#pragma once
namespace components {
  enum class KeyState { Inactive, Active, Completed };

  struct KeyComponent {

    KeyState state = KeyState::Inactive;

    int signalID = -1;
  };
} // namespace components