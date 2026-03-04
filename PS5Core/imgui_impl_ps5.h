#pragma once
#include "imgui.h" // IMGUI_IMPL_API
#ifndef IMGUI_DISABLE

// Follow "Getting Started" link and check examples/ folder to learn about using
// backends!
IMGUI_IMPL_API bool ImGui_ImplPS5_Init();
IMGUI_IMPL_API void ImGui_ImplPS5_Shutdown();
IMGUI_IMPL_API void ImGui_ImplPS5_NewFrame(float dtSeconds);
IMGUI_IMPL_API void ImGui_ImplPS5_RenderDrawData(ImDrawData* draw_data);
#endif // #ifndef IMGUI_DISABLE
