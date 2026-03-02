#pragma once
#include <entt/entt.hpp>

namespace components {
  struct CableComponent {
    bool isActive = false;  
    int powerSignalID = -1; 

    entt::entity connectedNode = entt::null; 

    float interactRange = 2.0f; 
  };
} // namespace components