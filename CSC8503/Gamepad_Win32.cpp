#include "Gamepad.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <Xinput.h>
#include <cmath>
namespace NCL::CSC8503::Input {

  static float NormaliseStick(short v, short deadzone) {
    int iv = (int)v;
    int ad = std::abs(iv);

    if (ad <= deadzone)
      return 0.0f;

    // scale remaining range into 0..1
    const float sign = (iv < 0) ? -1.0f : 1.0f;
    const float maxv = 32767.0f;
    float scaled = (ad - deadzone) / (maxv - deadzone);
    if (scaled > 1.0f)
      scaled = 1.0f;
    return sign * scaled;
  }

  GamepadState PollGamepad(int index) {
    GamepadState out{};

    XINPUT_STATE state{};
    if (XInputGetState((DWORD)index, &state) != ERROR_SUCCESS) {
      out.connected = false;
      return out;
    }

    out.connected = true;

    const auto& gp = state.Gamepad;
    out.leftX = NormaliseStick(gp.sThumbLX, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
    out.leftY = NormaliseStick(gp.sThumbLY, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
    out.aButton = (gp.wButtons & XINPUT_GAMEPAD_A) != 0;

    return out;
  }
} // namespace CSC8503::Input

#endif