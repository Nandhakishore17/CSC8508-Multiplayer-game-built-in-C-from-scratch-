#pragma once
#include <cstdint>
#include "NetTypes.h"

namespace NCL::CSC8503::Net {

enum InputBits : uint16_t {
    JumpPressed   = 1 << 0,
    SwitchPressed = 1 << 1,
    Ability1      = 1 << 2,
    Ability2      = 1 << 3,
    Ability3      = 1 << 4,
};

struct InputCommand {
    Tick tick = 0;
    int8_t moveX = 0;
    int8_t moveZ = 0;
    uint16_t buttons = 0;
};

inline int8_t QuantizeAxis(float v) {
    if (v > 1.0f) v = 1.0f;
    if (v < -1.0f) v = -1.0f;
    return static_cast<int8_t>(v * 127.0f);
}

}
