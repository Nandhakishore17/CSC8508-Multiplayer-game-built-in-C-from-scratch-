#pragma once
enum class DoorState { Inactive, Active, Completed };

struct DoorComponent {

  DoorState state = DoorState::Inactive;

  // state flags
  bool hasPower = false;
  bool puzzleSolved = false;

  // signal listeners
  int powerSignalID = -1;
  int solveSignalID = -1;
};