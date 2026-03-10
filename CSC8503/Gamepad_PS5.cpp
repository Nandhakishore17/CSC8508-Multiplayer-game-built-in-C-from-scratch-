#include "Gamepad.h"

#if defined(__ORBIS__) || defined(__PROSPERO__)

#include <pad.h>
#include <user_service.h>
#include <cstring>

namespace NCL::CSC8503::Input {

  static bool gPadInitialized = false;
  static int gPadHandle = -1;

  static void InitPad() {
    if (gPadInitialized) return;
    
    SceUserServiceInitializeParams params;
    memset(&params, 0, sizeof(params));
    sceUserServiceInitialize(&params);
    
    gPadHandle = scePadOpen(SCE_USER_SERVICE_USER_SYSTEM, SCE_PAD_TYPE_STANDARD, 0, NULL);
    gPadInitialized = true;
  }

  static float NormaliseStick(int16_t v, int16_t deadzone) {
    int ad = std::abs((int)v);
    if (ad <= deadzone) return 0.0f;
    
    const float sign = (v < 0) ? -1.0f : 1.0f;
    float scaled = (ad - deadzone) / (32767.0f - deadzone);
    if (scaled > 1.0f) scaled = 1.0f;
    return sign * scaled;
  }

  GamepadState PollGamepad(int index) {
    GamepadState out{};
    
#if defined(__ORBIS__) || defined(__PROSPERO__)
    InitPad();
    
    if (gPadHandle < 0) {
      out.connected = false;
      return out;
    }

    ScePadData data;
    int32_t readSize = scePadReadState(gPadHandle, &data);
    
    if (readSize <= 0) {
      out.connected = false;
      return out;
    }

    out.connected = (data.connected != 0);

    if (!out.connected) return out;

    const auto& analog = data.analogButtons;
    const auto& stick = data.analogSticks;

    out.leftX = NormaliseStick(stick.lx, 0);
    out.leftY = NormaliseStick(stick.ly, 0);

    out.aButton = (analog.r2 > 128) || (data.buttons & SCE_PAD_BUTTON_CROSS);
    out.bButton = (analog.circle > 128) || (data.buttons & SCE_PAD_BUTTON_CIRCLE);
    out.xButton = (analog.square > 128) || (data.buttons & SCE_PAD_BUTTON_SQUARE);
    out.yButton = (analog.triangle > 128) || (data.buttons & SCE_PAD_BUTTON_TRIANGLE);

    out.startButton = (data.buttons & SCE_PAD_BUTTON_OPTIONS) != 0;

#else
    (void)index;
    out.connected = false;
#endif

    return out;
  }

  void ShutdownPad() {
    if (gPadHandle >= 0) {
      scePadClose(gPadHandle);
      gPadHandle = -1;
    }
    gPadInitialized = false;
    sceUserServiceTerminate();
  }

} // namespace CSC8503::Input

#endif
