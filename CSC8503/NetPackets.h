#pragma once
#include "NetTypes.h"
#include "InputCommand.h"

namespace NCL::CSC8503::Net {

struct PacketHeader {
    MsgType type;
    uint8_t version = 1;
};

struct InputPacket {
    PacketHeader h{MsgType::Input, 1};
    uint32_t playerId = 0;
    InputCommand cmd{};
};

struct SnapshotPlayerState {
    uint32_t playerId = 0;
    float px=0, py=0, pz=0;
    float vx=0, vy=0, vz=0;
};

struct SnapshotPacket {
    PacketHeader h{MsgType::Snapshot, 1};
    Tick serverTick = 0;
    uint32_t count = 0;
};

}
