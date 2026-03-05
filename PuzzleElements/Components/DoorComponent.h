#pragma once
namespace components {
  enum class DoorState { Inactive, Active, Completed };

  struct DoorComponent {

    DoorState state = DoorState::Inactive;

    // state flags
    bool hasPower = false;
    bool puzzleSolved = false;
    bool isExitDoor = false;
    bool isrepeatable = false; 
    int PlayerIndex = -1; // for exit doors, which player can use it(Zeta = 0,Theta = 1)
    bool PlayerExited = false; // for exit doors, has the player exited through it


    // signal listeners
    std::vector<int> powerSignalIDs;
    int solveSignalID = -1;
    std::set<int> linkedSignalIDs;
    int requiredSignals = 0; // number of signals required
  };
} // namespace components