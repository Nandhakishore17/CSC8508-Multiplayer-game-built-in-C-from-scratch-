#pragma once
#include "InputActions.h"
#include "InputCommand.h"

namespace NCL::CSC8503::Net {

inline InputCommand BuildInputCommand(Tick tick) {
    const auto& a = NCL::CSC8503::Input::GetActions();

    InputCommand cmd{};
    cmd.tick = tick;
    cmd.moveX = QuantizeAxis(a.moveX);
    cmd.moveZ = QuantizeAxis(a.moveZ);

    if (a.jumpPressed)      cmd.buttons |= InputBits::JumpPressed;
    if (a.switchPressed)    cmd.buttons |= InputBits::SwitchPressed;
    if (a.ability1Pressed)  cmd.buttons |= InputBits::Ability1;
    if (a.ability2Pressed)  cmd.buttons |= InputBits::Ability2;
    if (a.ability3Pressed)  cmd.buttons |= InputBits::Ability3;

    return cmd;
}

}
