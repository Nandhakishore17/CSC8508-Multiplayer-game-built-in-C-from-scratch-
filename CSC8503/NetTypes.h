#pragma once
#include <cstdint>

namespace NCL::CSC8503::Net {

using Tick = uint32_t;

enum class MsgType : uint8_t {
    Hello = 1,
    Input = 2,
    Snapshot = 3,
    Ping = 4,
    Pong = 5
};

}
