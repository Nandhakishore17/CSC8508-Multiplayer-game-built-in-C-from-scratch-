#include "imgui.h" // IMGUI_IMPL_API

#include "PS5Controller.h"
#include "PS5Window.h"
#include <pad.h>
#include <sys\_defines\_sce_ok.h>

#ifndef IMGUI_DISABLE

// Follow "Getting Started" link and check examples/ folder to learn about using
// backends!
IMGUI_IMPL_API bool ImGui_ImplPS5_Init() {
  auto& io = ImGui::GetIO();
  io.BackendPlatformName = "imgui_impl_ps5";
  io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  return true;
}

IMGUI_IMPL_API void ImGui_ImplPS5_Shutdown() {}

IMGUI_IMPL_API void ImGui_ImplPS5_NewFrame(float dtSeconds) {
  auto& io = ImGui::GetIO();
  io.DeltaTime = dtSeconds;
  NCL::PS5::PS5Window* window =
      static_cast<NCL::PS5::PS5Window*>(NCL::Window::GetWindow());
  auto size = window->GetScreenSize();
  io.DisplaySize = ImVec2(size.x, size.y);
  auto& controller = *window->GetController();

  const auto& padInfo = controller.GetPadInfo();

  ScePadData padData;
  int ret = scePadReadState(controller.GetPadHandle(), &padData);
  if (ret == SCE_OK) {
#define MAP_BUTTON(IMGUI_KEY, SCE_BUTTON)                                      \
  io.AddKeyEvent(IMGUI_KEY, (padData.buttons & SCE_BUTTON) != 0);
#define IMP_SATURATE(V) (V < 0.0f ? 0.0f : V > 1.0f ? 1.0f : V)
#define MAP_ANALOG(KEY_NO, VALUE, V0, V1)                                      \
  {                                                                            \
    float vn = (float)(VALUE - V0) / (float)(V1 - V0);                         \
    io.AddKeyAnalogEvent(KEY_NO, vn > 0.10f, IMP_SATURATE(vn));                \
  }
    MAP_BUTTON(ImGuiKey_GamepadStart, SCE_PAD_BUTTON_OPTIONS);
    MAP_BUTTON(ImGuiKey_GamepadBack, SCE_PAD_BUTTON_TOUCH_PAD);
    MAP_BUTTON(ImGuiKey_GamepadFaceRight, SCE_PAD_BUTTON_CIRCLE);
    MAP_BUTTON(ImGuiKey_GamepadFaceLeft, SCE_PAD_BUTTON_SQUARE);
    MAP_BUTTON(ImGuiKey_GamepadFaceDown, SCE_PAD_BUTTON_CROSS);
    MAP_BUTTON(ImGuiKey_GamepadFaceUp, SCE_PAD_BUTTON_TRIANGLE);
    MAP_BUTTON(ImGuiKey_GamepadDpadLeft, SCE_PAD_BUTTON_LEFT);
    MAP_BUTTON(ImGuiKey_GamepadDpadRight, SCE_PAD_BUTTON_RIGHT);
    MAP_BUTTON(ImGuiKey_GamepadDpadUp, SCE_PAD_BUTTON_UP);
    MAP_BUTTON(ImGuiKey_GamepadDpadDown, SCE_PAD_BUTTON_DOWN);
    MAP_BUTTON(ImGuiKey_GamepadL1, SCE_PAD_BUTTON_L1);
    MAP_BUTTON(ImGuiKey_GamepadR1, SCE_PAD_BUTTON_R1);
    MAP_BUTTON(ImGuiKey_GamepadL3, SCE_PAD_BUTTON_L3);
    MAP_BUTTON(ImGuiKey_GamepadR3, SCE_PAD_BUTTON_R3);

    MAP_ANALOG(ImGuiKey_GamepadL2, padData.analogButtons.l2, 30, 255);
    MAP_ANALOG(ImGuiKey_GamepadR2, padData.analogButtons.r2, 30, 255);
    MAP_ANALOG(ImGuiKey_GamepadLStickLeft, -padData.leftStick.x,
               -padInfo.stickInfo.deadZoneLeft, -32768);
    MAP_ANALOG(ImGuiKey_GamepadLStickRight, padData.leftStick.x,
               padInfo.stickInfo.deadZoneLeft, 32767);
    MAP_ANALOG(ImGuiKey_GamepadLStickUp, -padData.leftStick.y,
               -padInfo.stickInfo.deadZoneLeft, -32768);
    MAP_ANALOG(ImGuiKey_GamepadLStickDown, padData.leftStick.y,
               padInfo.stickInfo.deadZoneLeft, 32767);
    MAP_ANALOG(ImGuiKey_GamepadRStickLeft, -padData.rightStick.x,
               -padInfo.stickInfo.deadZoneRight, -32768);
    MAP_ANALOG(ImGuiKey_GamepadRStickRight, padData.rightStick.x,
               padInfo.stickInfo.deadZoneRight, 32767);
    MAP_ANALOG(ImGuiKey_GamepadRStickUp, -padData.rightStick.y,
               -padInfo.stickInfo.deadZoneRight, -32768);
    MAP_ANALOG(ImGuiKey_GamepadRStickDown, padData.rightStick.y,
               padInfo.stickInfo.deadZoneRight, 32767);
#undef IMP_SATURATE
#undef MAP_ANALOG
#undef MAP_BUTTON
  }
}
IMGUI_IMPL_API void ImGui_ImplPS5_RenderDrawData(ImDrawData* draw_data) {}
#endif // #ifndef IMGUI_DISABLE
