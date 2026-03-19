#include "LoadingScreen.h"
#include "imgui.h"
#include <cmath>

using namespace NCL::CSC8503;

// -- static storage ----------------------------------------------------------
bool        LoadingScreen::active         = false;
std::string LoadingScreen::loadingMessage = "Loading...";
std::string LoadingScreen::loadingTip     = "";
float       LoadingScreen::elapsed        = 0.0f;

// -- public API --------------------------------------------------------------

void LoadingScreen::Show(const std::string& message, const std::string& tip) {
  active         = true;
  loadingMessage = message;
  loadingTip     = tip;
  elapsed        = 0.0f;
}

void LoadingScreen::Hide() {
  active = false;
}

bool LoadingScreen::IsActive() {
  return active;
}

// -- rendering ---------------------------------------------------------------

void LoadingScreen::Render(float dt) {
  if (!active) return;

  elapsed += dt;

  ImGuiIO& io       = ImGui::GetIO();
  float windowW      = io.DisplaySize.x;
  float windowH      = io.DisplaySize.y;
  float centerX      = windowW * 0.5f;
  float centerY      = windowH * 0.5f;

  // Full-screen dark overlay
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
  ImGui::PushStyleColor(ImGuiCol_WindowBg,
                        ImVec4(0.04f, 0.04f, 0.07f, 0.96f));

  ImGui::SetNextWindowPos(ImVec2(0, 0));
  ImGui::SetNextWindowSize(ImVec2(windowW, windowH));
  ImGui::Begin("##LoadingOverlay", nullptr,
               ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
               ImGuiWindowFlags_NoMove     | ImGuiWindowFlags_NoScrollbar |
               ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoInputs);

  // ---- Animated spinner (rotating dots) ----
  {
    constexpr int   dotCount  = 8;
    constexpr float radius    = 28.0f;
    constexpr float dotRadius = 5.0f;
    float spinnerCX = centerX;
    float spinnerCY = centerY - 40.0f;

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    for (int i = 0; i < dotCount; ++i) {
      float angle = (2.0f * 3.14159265f / dotCount) * i - elapsed * 3.0f;
      float x = spinnerCX + cosf(angle) * radius;
      float y = spinnerCY + sinf(angle) * radius;

      // Dots fade based on index to create a trailing effect
      float alpha = 1.0f - static_cast<float>(i) / dotCount * 0.75f;
      ImU32 col = IM_COL32(230, 200, 70,
                           static_cast<int>(alpha * 255));
      drawList->AddCircleFilled(ImVec2(x, y), dotRadius, col);
    }
  }

  // ---- Loading message ----
  {
    ImGui::SetWindowFontScale(1.8f);
    ImVec2 textSize = ImGui::CalcTextSize(loadingMessage.c_str());
    ImGui::SetCursorPos(ImVec2(centerX - textSize.x * 0.5f,
                               centerY + 10.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.85f, 0.30f, 1.0f));
    ImGui::Text("%s", loadingMessage.c_str());
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }

  // ---- Animated ellipsis under the message ----
  {
    int dots = static_cast<int>(fmodf(elapsed * 2.0f, 4.0f));
    const char* ellipsis[] = {"", ".", "..", "..."};
    ImGui::SetWindowFontScale(1.8f);
    const char* dotStr = ellipsis[dots];
    ImVec2 dotSize = ImGui::CalcTextSize(dotStr);
    ImVec2 msgSize = ImGui::CalcTextSize(loadingMessage.c_str());
    ImGui::SetCursorPos(ImVec2(centerX + msgSize.x * 0.5f + 2.0f,
                               centerY + 10.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.85f, 0.30f, 1.0f));
    ImGui::Text("%s", dotStr);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }

  // ---- Optional tip text (pulsing alpha) ----
  if (!loadingTip.empty()) {
    float pulse = 0.5f + 0.5f * sinf(elapsed * 2.5f);
    ImGui::SetWindowFontScale(1.1f);
    ImVec2 tipSize = ImGui::CalcTextSize(loadingTip.c_str());
    ImGui::SetCursorPos(ImVec2(centerX - tipSize.x * 0.5f,
                               centerY + 60.0f));
    ImGui::PushStyleColor(ImGuiCol_Text,
                          ImVec4(0.7f, 0.7f, 0.75f, pulse));
    ImGui::Text("%s", loadingTip.c_str());
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }

  // ---- Bottom progress bar (animated sweep) ----
  {
    float barH   = 4.0f;
    float barY   = windowH - barH - 20.0f;
    float barW   = windowW * 0.4f;
    float barX   = centerX - barW * 0.5f;

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    // Background track
    drawList->AddRectFilled(ImVec2(barX, barY),
                            ImVec2(barX + barW, barY + barH),
                            IM_COL32(60, 60, 80, 180), 2.0f);
    // Animated sweep highlight
    float sweep   = fmodf(elapsed * 0.6f, 1.0f);
    float highlightW = barW * 0.3f;
    float hlX = barX + sweep * (barW + highlightW) - highlightW;
    float hlLeft  = hlX < barX ? barX : hlX;
    float hlRight = (hlX + highlightW) > (barX + barW)
                    ? (barX + barW) : (hlX + highlightW);
    if (hlRight > hlLeft) {
      drawList->AddRectFilled(ImVec2(hlLeft, barY),
                              ImVec2(hlRight, barY + barH),
                              IM_COL32(230, 200, 70, 220), 2.0f);
    }
  }

  ImGui::End();
  ImGui::PopStyleColor();
  ImGui::PopStyleVar(2);
}
