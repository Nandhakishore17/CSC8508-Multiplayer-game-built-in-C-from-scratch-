#include "InputActions.h"

#include "Gamepad.h" // PollGamepad()
#include "Window.h"

#include <algorithm>
#include <cmath>

namespace NCL::CSC8503::Input {

  static Actions g_actions{};
  static bool g_prevJumpHeld = false;

  static bool g_prevSwitchHeld = false;
  static bool g_prevA1Held = false;
  static bool g_prevA2Held = false;
  static bool g_prevA3Held = false;

  static float ApplyDeadzone(float v, float dz) {
    if (std::fabs(v) < dz)
      return 0.0f;
    // rescale to keep range feeling consistent
    const float sign = (v < 0.0f) ? -1.0f : 1.0f;
    const float mag = (std::fabs(v) - dz) / (1.0f - dz);
    return std::clamp(sign * mag, -1.0f, 1.0f);
  }

  void UpdateActions() {
    // --- Read Keyboard ---
    float kx = 0.0f, kz = 0.0f;
    bool kJumpHeld = false;
    bool keyboardActive = false;

    bool kSwitchHeld = false;
    bool kA1Held = false;
    bool kA2Held = false;
    bool kA3Held = false;

    const Keyboard* kb = Window::GetKeyboard();
    if (kb) {
      if (kb->KeyDown(KeyCodes::W)) {
        kz += 1.0f;
        keyboardActive = true;
      }
      if (kb->KeyDown(KeyCodes::S)) {
        kz -= 1.0f;
        keyboardActive = true;
      }
      if (kb->KeyDown(KeyCodes::A)) {
        kx -= 1.0f;
        keyboardActive = true;
      }
      if (kb->KeyDown(KeyCodes::D)) {
        kx += 1.0f;
        keyboardActive = true;
      }

      kJumpHeld = kb->KeyDown(KeyCodes::SPACE);
      if (kJumpHeld)
        keyboardActive = true;

      kSwitchHeld = kb->KeyDown(KeyCodes::TAB);
      kA1Held = kb->KeyDown(KeyCodes::F);
      kA2Held = kb->KeyDown(KeyCodes::E);
      kA3Held = kb->KeyDown(KeyCodes::Q);

      if (kSwitchHeld || kA1Held || kA2Held || kA3Held)
        keyboardActive = true;
    }

    // normalize keyboard diagonal
    const float kLen = std::sqrt(kx * kx + kz * kz);
    if (kLen > 1.0f) {
      kx /= kLen;
      kz /= kLen;
    }

    // --- Read Gamepad ---
    auto gp = PollGamepad(0);
    g_actions.connected = gp.connected;

    float gx = 0.0f, gz = 0.0f;
    bool gJumpHeld = false;
    bool gamepadActive = false;

    bool gSwitchHeld = false;
    bool gA1Held = false;
    bool gA2Held = false;
    bool gA3Held = false;

    if (gp.connected) {
      gx = ApplyDeadzone(gp.leftX, 0.18f);
      gz = ApplyDeadzone(gp.leftY, 0.18f);

      gJumpHeld = gp.aButton;
      gSwitchHeld = gp.startButton;
      gA1Held = gp.xButton;
      gA2Held = gp.bButton;
      gA3Held = gp.yButton;

      if (std::fabs(gx) > 0.0f || std::fabs(gz) > 0.0f || gJumpHeld ||
          gSwitchHeld || gA1Held || gA2Held || gA3Held) {
        gamepadActive = true;
      }
    }

    // --- Last-used device wins ---
    if (gamepadActive) {
      g_actions.activeDevice = ActiveDevice::Gamepad;
    } else if (keyboardActive) {
      g_actions.activeDevice = ActiveDevice::Keyboard;
    }

    // --- Publish final movement/jump (ONLY from active device) ---
    if (g_actions.activeDevice == ActiveDevice::Gamepad) {
      g_actions.moveX = gx;
      g_actions.moveZ = gz;
      g_actions.jumpHeld = gJumpHeld;
    } else {
      g_actions.moveX = kx;
      g_actions.moveZ = kz;
      g_actions.jumpHeld = kJumpHeld;
    }

    // Jump pressed (edge)
    g_actions.jumpPressed = (g_actions.jumpHeld && !g_prevJumpHeld);
    g_prevJumpHeld = g_actions.jumpHeld;

    bool switchHeld = false;
    bool a1Held = false;
    bool a2Held = false;
    bool a3Held = false;

    if (g_actions.activeDevice == ActiveDevice::Keyboard) {
      switchHeld = kSwitchHeld;
      a1Held = kA1Held;
      a2Held = kA2Held;
      a3Held = kA3Held;
    } else { // Gamepad
      switchHeld = gSwitchHeld;
      a1Held = gA1Held;
      a2Held = gA2Held;
      a3Held = gA3Held;
    }
    // (Gamepad mapping can be added later here)

    g_actions.switchPressed = (switchHeld && !g_prevSwitchHeld);
    g_actions.ability1Pressed = (a1Held && !g_prevA1Held);
    g_actions.ability2Pressed = (a2Held && !g_prevA2Held);
    g_actions.ability3Pressed = (a3Held && !g_prevA3Held);

    g_prevSwitchHeld = switchHeld;
    g_prevA1Held = a1Held;
    g_prevA2Held = a2Held;
    g_prevA3Held = a3Held;
  }

  const Actions& GetActions() { return g_actions; }

  const char* GetActiveDeviceName() {
    return (g_actions.activeDevice == ActiveDevice::Gamepad) ? "Gamepad"
                                                             : "Keyboard";
  }

} // namespace NCL::CSC8503::Input