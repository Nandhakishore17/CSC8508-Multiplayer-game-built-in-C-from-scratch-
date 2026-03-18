#pragma once
#include "Vector.h" 
#include <vector>
#include <entt/entt.hpp>
#include <set>
namespace components {
  enum class PoolState { Inactive, Active, Completed };
  struct inPoolTag {
    entt::entity poolEntity;
  };
  struct PoolsComponent {
    PoolState state = PoolState::Inactive;

    bool hasPower = false;
    bool puzzleSolved = false;

    // signal listeners
    std::vector<int> powerSignalIDs;
    int solveSignalID = -1;
    std::set<int> linkedSignalIDs;
    int requiredSignals = 0; // number of signals required

    float damagePerSecond;
  };
} // namespace components