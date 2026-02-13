#include "MainMenu.h"
#include "Window.h"
#include "imgui.h"

using namespace NCL::CSC8503;

namespace {
  void PushButtonStyle(const ImVec4& color) {
    ImVec4 hovered(color.x * 1.2f, color.y * 1.2f, color.z * 1.2f, color.w);
    ImVec4 active(color.x * 0.8f, color.y * 0.8f, color.z * 0.8f, color.w);
    ImGui::PushStyleColor(ImGuiCol_Button, color);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hovered);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, active);
  }

  void PopButtonStyle() { ImGui::PopStyleColor(3); }

  bool CenteredButton(const char* label, ImVec2 size, float centerX) {
    ImGui::SetCursorPosX(centerX - size.x * 0.5f);
    return ImGui::Button(label, size);
  }
} // namespace

void MainMenu::Update(float dt) {
  if (currentState != GameState::MainMenu) {
    return;
  }

  ImGuiIO& io = ImGui::GetIO();
  float windowWidth = io.DisplaySize.x;
  float windowHeight = io.DisplaySize.y;
  float centerX = windowWidth * 0.5f;

  // Style
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12.0f, 8.0f));
  ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.05f, 0.05f, 0.08f, 0.92f));

  ImGui::SetNextWindowPos(ImVec2(0, 0));
  ImGui::SetNextWindowSize(ImVec2(windowWidth, windowHeight));
  ImGui::Begin("##MainMenu", nullptr,
               ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                   ImGuiWindowFlags_NoCollapse);

  // Title
  {
    ImGui::PushFont(nullptr);
    const char* title = "CSC8508 Team 4";
    float titleScale = 2.5f;
    ImGui::SetWindowFontScale(titleScale);
    float titleWidth = ImGui::CalcTextSize(title).x;
    ImGui::SetCursorPos(
        ImVec2(centerX - titleWidth * 0.5f, windowHeight * 0.18f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.85f, 0.30f, 1.0f));
    ImGui::Text("%s", title);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
    ImGui::PopFont();
  }

  // Subtitle
  {
    const char* subtitle = "Group Project";
    float subtitleScale = 1.3f;
    ImGui::SetWindowFontScale(subtitleScale);
    float subtitleWidth = ImGui::CalcTextSize(subtitle).x;
    ImGui::SetCursorPos(
        ImVec2(centerX - subtitleWidth * 0.5f, windowHeight * 0.28f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.7f, 0.7f, 0.75f, 1.0f));
    ImGui::Text("%s", subtitle);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }

  // Buttons
  ImVec2 buttonSize(280.0f, 52.0f);
  float spacing = 16.0f;
  float totalButtonHeight = buttonSize.y * 3 + spacing * 2;
  float buttonsStartY = windowHeight * 0.45f;

  float buttonScale = 1.15f;
  ImGui::SetWindowFontScale(buttonScale);

  // Start Game
  float cursorY = buttonsStartY;
  ImGui::SetCursorPosY(cursorY);
  PushButtonStyle(ImVec4(0.18f, 0.55f, 0.34f, 1.0f));
  if (CenteredButton("Start Game", buttonSize, centerX)) {
    currentState = GameState::Playing;
  }
  PopButtonStyle();

  // Test Game
  cursorY += buttonSize.y + spacing;
  ImGui::SetCursorPosY(cursorY);
  PushButtonStyle(ImVec4(0.20f, 0.40f, 0.65f, 1.0f));
  if (CenteredButton("Test Game", buttonSize, centerX)) {
    currentState = GameState::TestMode;
  }
  PopButtonStyle();

  // Exit Game
  cursorY += buttonSize.y + spacing;
  ImGui::SetCursorPosY(cursorY);
  PushButtonStyle(ImVec4(0.65f, 0.18f, 0.18f, 1.0f));
  if (CenteredButton("Exit Game", buttonSize, centerX)) {
    currentState = GameState::ExitGame;
  }
  PopButtonStyle();

  ImGui::SetWindowFontScale(1.0f);

  // Footer
  {
    const char* footer = "Press a button to continue";
    float footerScale = 0.9f;
    ImGui::SetWindowFontScale(footerScale);
    float footerWidth = ImGui::CalcTextSize(footer).x;
    ImGui::SetCursorPos(
        ImVec2(centerX - footerWidth * 0.5f, windowHeight * 0.85f));
    float alpha = 0.5f + 0.5f * sinf((float)ImGui::GetTime() * 2.5f);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.7f, 0.7f, 0.7f, alpha));
    ImGui::Text("%s", footer);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }

  ImGui::End();
  ImGui::PopStyleColor(1);
  ImGui::PopStyleVar(3);
}
