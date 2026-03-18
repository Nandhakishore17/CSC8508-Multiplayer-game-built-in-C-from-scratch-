#pragma once
#include <string>
#include "../vendor/imgui/imgui/imgui.h"

namespace NCL::CSC8503 {
    struct Notification {
        std::string message;
        float timeRemaining;
        ImVec4 colour;
    };
}