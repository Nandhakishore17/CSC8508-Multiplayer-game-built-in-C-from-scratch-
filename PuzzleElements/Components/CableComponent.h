#pragma once
#include <entt/entt.hpp>

namespace components {
  struct CableNodeComponent {
    int nodeID = -1;
    int cableID = -1;
  };
  struct CableComponent {
    bool isActive = false;  
    int powerSignalID = -1; 
    int cableID = -1;   

// 使用 Entity 句柄替代 ID，方便在 System 中直接定位节点位置
    entt::entity startNodeEntity = entt::null;
    entt::entity endNodeEntity = entt::null;


    float interactRange = 2.0f; 
  };
} // namespace components