#pragma once
#include "imgui/imgui.h"
#include <string>

namespace NCL::CSC8503 {
struct Notification {
  std::string message;
  float timeRemaining;
  ImVec4 colour;
};
} // namespace NCL::CSC8503