#pragma once
namespace components {
  enum class DoorState { Inactive, Active, Completed };

  struct DoorComponent {

    DoorState state = DoorState::Inactive;

    // state flags
    bool hasPower = false;
    bool puzzleSolved = false;

    // signal listeners
    int powerSignalID = -1;
    int solveSignalID = -1;
    int ExitSignalID = -1;
  };
} // namespace components