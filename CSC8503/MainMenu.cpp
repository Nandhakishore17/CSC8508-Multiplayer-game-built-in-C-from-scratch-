#include "MainMenu.h"
#include "Window.h"
#include "imgui.h"

#include "settings/HudSettings.hpp"

#include <iostream>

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
    currentState = GameState::TestLevelSelect;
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

void MainMenu::UpdateLevelSelect(float dt) {
  if (currentState != GameState::TestLevelSelect) {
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
  ImGui::Begin("##LevelSelect", nullptr,
               ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                   ImGuiWindowFlags_NoCollapse);

  // Title
  {
    const char* title = "Select Level";
    float titleScale = 2.5f;
    ImGui::SetWindowFontScale(titleScale);
    float titleWidth = ImGui::CalcTextSize(title).x;
    ImGui::SetCursorPos(
        ImVec2(centerX - titleWidth * 0.5f, windowHeight * 0.18f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.85f, 0.30f, 1.0f));
    ImGui::Text("%s", title);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }

  // Subtitle
  {
    const char* subtitle = "Choose a level to test";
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
  float buttonsStartY = windowHeight * 0.45f;

  float buttonScale = 1.15f;
  ImGui::SetWindowFontScale(buttonScale);

  // Graphic Design
  float cursorY = buttonsStartY;
  ImGui::SetCursorPosY(cursorY);
  PushButtonStyle(ImVec4(0.18f, 0.55f, 0.34f, 1.0f));
  if (CenteredButton("Graphic Design", buttonSize, centerX)) {
    currentState = GameState::GraphicDesign;
  }
  PopButtonStyle();

  // Character Design
  cursorY += buttonSize.y + spacing;
  ImGui::SetCursorPosY(cursorY);
  PushButtonStyle(ImVec4(0.20f, 0.40f, 0.65f, 1.0f));
  if (CenteredButton("Character Design", buttonSize, centerX)) {
    currentState = GameState::CharacterDesign;
  }
  PopButtonStyle();

  ImGui::SetCursorPosY(cursorY);
  ImVec4 colour;
  std::string text;
  switch (GetMode()) {
    case HostingMode::Singleplayer:
        colour = ImVec4(0.75f,0.f,0.f,1.0f);
        text = "Mode: Singleplayer";
        break;
    case HostingMode::Host:
        colour = ImVec4(0.f, 0.75f, 0.f, 1.0f);
        text = "Mode: Host Server";
        break;
    case HostingMode::Join:
        colour = ImVec4(0.f, 0.f, 0.75f, 1.0f);
        text = "Mode: Join Server";
        break;
  }
  PushButtonStyle(colour);
  float altWidth = windowWidth * 0.75;
  if (CenteredButton(text.c_str(), buttonSize, altWidth)) {
      SetMode(static_cast<HostingMode>((static_cast<int>(GetMode()) + 1) % 3));
  }
  PopButtonStyle();

  // Level 1
  cursorY += buttonSize.y + spacing;
  ImGui::SetCursorPosY(cursorY);
  PushButtonStyle(ImVec4(0.45f, 0.25f, 0.60f, 1.0f));
  if (CenteredButton("Level 1", buttonSize, centerX)) {
    currentState = GameState::TestLevel1;
  }
  PopButtonStyle();

  // Level 2
  cursorY += buttonSize.y + spacing;
  ImGui::SetCursorPosY(cursorY);
  PushButtonStyle(ImVec4(0.55f, 0.35f, 0.15f, 1.0f));
  if (CenteredButton("Level 2", buttonSize, centerX)) {
    currentState = GameState::TestLevel2;
  }
  PopButtonStyle();

  // Level 3
  cursorY += buttonSize.y + spacing;
  ImGui::SetCursorPosY(cursorY);
  PushButtonStyle(ImVec4(0.15f, 0.50f, 0.55f, 1.0f));
  if (CenteredButton("Level 3", buttonSize, centerX)) {
    currentState = GameState::TestLevel3;
  }
  PopButtonStyle();

  // Back
  cursorY += buttonSize.y + spacing;
  ImGui::SetCursorPosY(cursorY);
  PushButtonStyle(ImVec4(0.65f, 0.18f, 0.18f, 1.0f));
  if (CenteredButton("Back", buttonSize, centerX)) {
    currentState = GameState::MainMenu;
  }
  PopButtonStyle();

  ImGui::SetWindowFontScale(1.0f);

  ImGui::End();
  ImGui::PopStyleColor(1);
  ImGui::PopStyleVar(3);
}

void MainMenu::TogglePause(GameState returnState) {
  if (currentState == GameState::Paused) {
    currentState = stateBeforePause;
  } else {
    stateBeforePause = returnState;
    currentState = GameState::Paused;
  }
}

void MainMenu::ReturnToMainMenu() {
  currentState = GameState::MainMenu;
}

void MainMenu::UpdatePauseMenu(float dt) {
  if (currentState != GameState::Paused) {
    return;
  }

  ImGuiIO& io = ImGui::GetIO();
  float screenW = io.DisplaySize.x;
  float screenH = io.DisplaySize.y;

  // Semi-transparent fullscreen overlay
  ImGui::SetNextWindowPos(ImVec2(0, 0));
  ImGui::SetNextWindowSize(ImVec2(screenW, screenH));
  ImGui::PushStyleColor(ImGuiCol_WindowBg,
                        ImVec4(0, 0, 0, settings::Hud::OverlayAlpha));
  ImGui::Begin("##PauseOverlay", nullptr,
               ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                   ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoCollapse);
  ImGui::End();
  ImGui::PopStyleColor();

  // Centered panel
  float panelW = screenW * settings::Hud::PanelWidthRatio;
  float panelH = screenH * settings::Hud::PanelHeightRatio;
  float panelX = (screenW - panelW) * 0.5f;
  float panelY = (screenH - panelH) * 0.5f;

  ImGui::SetNextWindowPos(ImVec2(panelX, panelY));
  ImGui::SetNextWindowSize(ImVec2(panelW, panelH));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,
                      settings::Hud::PanelRounding);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,
                      settings::Hud::ButtonRounding);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12.0f, 8.0f));
  ImGui::PushStyleColor(
      ImGuiCol_WindowBg,
      ImVec4(settings::Hud::PanelBgR, settings::Hud::PanelBgG,
             settings::Hud::PanelBgB, settings::Hud::PanelBgA));

  ImGui::Begin("##PausePanel", nullptr,
               ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                   ImGuiWindowFlags_NoCollapse);

  float centerX = panelW * 0.5f;

  // Title
  {
    const char* title = "Paused";
    ImGui::SetWindowFontScale(settings::Hud::TitleScale);
    float titleW = ImGui::CalcTextSize(title).x;
    ImGui::SetCursorPos(
        ImVec2(centerX - titleW * 0.5f,
               panelH * settings::Hud::TitleOffsetY));
    ImGui::PushStyleColor(
        ImGuiCol_Text,
        ImVec4(settings::Hud::TitleR, settings::Hud::TitleG,
               settings::Hud::TitleB, 1.0f));
    ImGui::Text("%s", title);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }

  // Buttons
  ImVec2 btnSize(settings::Hud::ButtonWidth, settings::Hud::ButtonHeight);
  ImGui::SetWindowFontScale(settings::Hud::ButtonFontScale);

  float cursorY = panelH * settings::Hud::ButtonsStartYRatio;

  // Continue
  ImGui::SetCursorPosY(cursorY);
  PushButtonStyle(ImVec4(settings::Hud::ContinueBtnR,
                         settings::Hud::ContinueBtnG,
                         settings::Hud::ContinueBtnB, 1.0f));
  if (CenteredButton("Continue", btnSize, centerX)) {
    currentState = stateBeforePause;
  }
  PopButtonStyle();

  // Back
  cursorY += btnSize.y + settings::Hud::ButtonSpacing;
  ImGui::SetCursorPosY(cursorY);
  PushButtonStyle(ImVec4(settings::Hud::BackBtnR,
                         settings::Hud::BackBtnG,
                         settings::Hud::BackBtnB, 1.0f));
  if (CenteredButton("Back", btnSize, centerX)) {
    currentState = GameState::MainMenu;
  }
  PopButtonStyle();

  ImGui::SetWindowFontScale(1.0f);
  ImGui::End();
  ImGui::PopStyleColor(1);
  ImGui::PopStyleVar(3);
}
