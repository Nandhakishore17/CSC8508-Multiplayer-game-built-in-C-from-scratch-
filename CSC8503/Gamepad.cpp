//#include "Gamepad.h"
//
//namespace NCL::CSC8503::Input {
//  GamepadState PollGamepad(int) {
//    return {}; // disconnected (safe fallback)
//  }
//} // namespace CSC8503::Input

#include "Gamepad.h"

#if !defined(_WIN32)
namespace CSC8503::Input {
  GamepadState PollGamepad(int) {
    return {}; // disconnected fallback
  }
} // namespace CSC8503::Input
#endif