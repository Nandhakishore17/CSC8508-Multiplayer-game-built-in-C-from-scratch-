#include "MainMenu.h"
#include "Window.h"
#include "imgui.h"

#include "settings/HudSettings.hpp"

#include <cstring>
#include <cmath>

#ifdef _WIN32
#include <Xinput.h>
#include <windows.h>
#endif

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
    currentState = GameState::ModeSelect;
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

void MainMenu::UpdateModeSelect(float dt) {
  if (currentState != GameState::ModeSelect)
    return;

  ImGuiIO& io = ImGui::GetIO();
  float windowWidth = io.DisplaySize.x;
  float windowHeight = io.DisplaySize.y;
  float centerX = windowWidth * 0.5f;

  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12.0f, 8.0f));
  ImGui::PushStyleColor(ImGuiCol_WindowBg,
                        ImVec4(0.05f, 0.05f, 0.08f, 0.92f));

  ImGui::SetNextWindowPos(ImVec2(0, 0));
  ImGui::SetNextWindowSize(ImVec2(windowWidth, windowHeight));
  ImGui::Begin("##ModeSelect", nullptr,
               ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                   ImGuiWindowFlags_NoCollapse);

  // Title
  {
    const char* title = "Select Mode";
    ImGui::SetWindowFontScale(2.5f);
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
    const char* subtitle = "Choose singleplayer or multiplayer";
    ImGui::SetWindowFontScale(1.3f);
    float w = ImGui::CalcTextSize(subtitle).x;
    ImGui::SetCursorPos(
        ImVec2(centerX - w * 0.5f, windowHeight * 0.28f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.7f, 0.7f, 0.75f, 1.0f));
    ImGui::Text("%s", subtitle);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }

  ImVec2 buttonSize(280.0f, 52.0f);
  float spacing = 16.0f;
  float cursorY = windowHeight * 0.45f;
  ImGui::SetWindowFontScale(1.15f);

  // Singleplayer
  ImGui::SetCursorPosY(cursorY);
  PushButtonStyle(ImVec4(0.18f, 0.55f, 0.34f, 1.0f));
  if (CenteredButton("Singleplayer", buttonSize, centerX)) {
    gameMode = GameMode::Singleplayer;
    std::memset(nameBuffer, 0, sizeof(nameBuffer));
    std::memset(nameBuffer2, 0, sizeof(nameBuffer2));
    currentState = GameState::TypeName;
  }
  PopButtonStyle();

  // Multiplayer
  cursorY += buttonSize.y + spacing;
  ImGui::SetCursorPosY(cursorY);
  PushButtonStyle(ImVec4(0.20f, 0.40f, 0.65f, 1.0f));
  if (CenteredButton("Multiplayer", buttonSize, centerX)) {
    gameMode = GameMode::Multiplayer;
    std::memset(nameBuffer, 0, sizeof(nameBuffer));
    std::memset(nameBuffer2, 0, sizeof(nameBuffer2));
    currentState = GameState::TypeName;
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

void MainMenu::UpdateTypeName(float dt) {
  if (currentState != GameState::TypeName)
    return;

  ImGuiIO& io = ImGui::GetIO();
  float windowWidth = io.DisplaySize.x;
  float windowHeight = io.DisplaySize.y;
  float centerX = windowWidth * 0.5f;

  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12.0f, 8.0f));
  ImGui::PushStyleColor(ImGuiCol_WindowBg,
                        ImVec4(0.05f, 0.05f, 0.08f, 0.92f));

  ImGui::SetNextWindowPos(ImVec2(0, 0));
  ImGui::SetNextWindowSize(ImVec2(windowWidth, windowHeight));
  ImGui::Begin("##TypeName", nullptr,
               ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                   ImGuiWindowFlags_NoCollapse);

  // Title
  {
    const char* title = "Enter Your Name";
    ImGui::SetWindowFontScale(2.5f);
    float titleWidth = ImGui::CalcTextSize(title).x;
    ImGui::SetCursorPos(
        ImVec2(centerX - titleWidth * 0.5f, windowHeight * 0.18f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.85f, 0.30f, 1.0f));
    ImGui::Text("%s", title);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }

  // Mode indicator
  {
    const char* modeStr = (gameMode == GameMode::Singleplayer)
                              ? "Mode: Singleplayer"
                              : "Mode: Multiplayer";
    ImGui::SetWindowFontScale(1.3f);
    float w = ImGui::CalcTextSize(modeStr).x;
    ImGui::SetCursorPos(
        ImVec2(centerX - w * 0.5f, windowHeight * 0.28f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.7f, 0.7f, 0.75f, 1.0f));
    ImGui::Text("%s", modeStr);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }

  // Name input fields
  float inputWidth = 320.0f;
  bool isMultiplayer = (gameMode == GameMode::Multiplayer);

  // Player 1 label + input
  {
    const char* label = isMultiplayer ? "Player 1" : "Player";
    ImGui::SetWindowFontScale(1.1f);
    float labelW = ImGui::CalcTextSize(label).x;
    ImGui::SetCursorPos(
        ImVec2(centerX - labelW * 0.5f, windowHeight * 0.38f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.5f, 0.8f, 1.0f, 1.0f));
    ImGui::Text("%s", label);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }
  ImGui::SetCursorPos(
      ImVec2(centerX - inputWidth * 0.5f, windowHeight * 0.42f));
  ImGui::SetNextItemWidth(inputWidth);
  ImGui::SetWindowFontScale(1.3f);
  ImGui::InputTextWithHint("##PlayerName", "Enter your name...", nameBuffer, sizeof(nameBuffer));
  ImGui::SetWindowFontScale(1.0f);

  // Player 2 label + input (multiplayer only)
  if (isMultiplayer) {
    const char* label2 = "Player 2";
    ImGui::SetWindowFontScale(1.1f);
    float labelW2 = ImGui::CalcTextSize(label2).x;
    ImGui::SetCursorPos(
        ImVec2(centerX - labelW2 * 0.5f, windowHeight * 0.50f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.7f, 0.3f, 1.0f));
    ImGui::Text("%s", label2);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);

    ImGui::SetCursorPos(
        ImVec2(centerX - inputWidth * 0.5f, windowHeight * 0.54f));
    ImGui::SetNextItemWidth(inputWidth);
    ImGui::SetWindowFontScale(1.3f);
    ImGui::InputTextWithHint("##PlayerName2", "Enter your name...", nameBuffer2, sizeof(nameBuffer2));
    ImGui::SetWindowFontScale(1.0f);
  }

  // Validation
  bool name1Empty = (std::strlen(nameBuffer) == 0);
  bool name2Empty = isMultiplayer && (std::strlen(nameBuffer2) == 0);
  bool namesSame = isMultiplayer && !name1Empty && !name2Empty
                   && (std::strcmp(nameBuffer, nameBuffer2) == 0);
  bool canProceed = !name1Empty && !name2Empty && !namesSame;

  // Error message if names are identical
  if (namesSame) {
    const char* errMsg = "Names must be different!";
    ImGui::SetWindowFontScale(1.0f);
    float errW = ImGui::CalcTextSize(errMsg).x;
    float errY = isMultiplayer ? windowHeight * 0.62f : windowHeight * 0.50f;
    ImGui::SetCursorPos(ImVec2(centerX - errW * 0.5f, errY));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.3f, 0.3f, 1.0f));
    ImGui::Text("%s", errMsg);
    ImGui::PopStyleColor();
  }

  ImVec2 buttonSize(280.0f, 52.0f);
  float spacing = 16.0f;
  float cursorY = isMultiplayer ? windowHeight * 0.68f : windowHeight * 0.55f;
  ImGui::SetWindowFontScale(1.15f);

  // Next (only enabled when validation passes)
  ImGui::SetCursorPosY(cursorY);
  if (!canProceed) {
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.4f);
  }
  PushButtonStyle(ImVec4(0.18f, 0.55f, 0.34f, 1.0f));
  if (CenteredButton("Next", buttonSize, centerX) && canProceed) {
    playerName = nameBuffer;
    if (isMultiplayer) {
      playerName2 = nameBuffer2;
    }
    characterChoice = CharacterChoice::None;
    characterChoice2 = CharacterChoice::None;
    currentState = GameState::SelectCharacter;
  }
  PopButtonStyle();
  if (!canProceed) {
    ImGui::PopStyleVar();
  }

  // Back
  cursorY += buttonSize.y + spacing;
  ImGui::SetCursorPosY(cursorY);
  PushButtonStyle(ImVec4(0.65f, 0.18f, 0.18f, 1.0f));
  if (CenteredButton("Back", buttonSize, centerX)) {
    currentState = GameState::ModeSelect;
  }
  PopButtonStyle();

  ImGui::SetWindowFontScale(1.0f);
  ImGui::End();
  ImGui::PopStyleColor(1);
  ImGui::PopStyleVar(3);
}

void MainMenu::DetectInputDevice() {
  bool gamepadConnected = false;
#ifdef _WIN32
  XINPUT_STATE state{};
  if (XInputGetState(0, &state) == ERROR_SUCCESS) {
    gamepadConnected = true;
  }
#endif
  detectedDevice = gamepadConnected ? "Gamepad" : "Keyboard + Mouse";
}

void MainMenu::UpdateSelectCharacter(float dt) {
  if (currentState != GameState::SelectCharacter)
    return;

  bool isMultiplayer = (gameMode == GameMode::Multiplayer);

  ImGuiIO& io = ImGui::GetIO();
  float windowWidth = io.DisplaySize.x;
  float windowHeight = io.DisplaySize.y;
  float centerX = windowWidth * 0.5f;

  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12.0f, 8.0f));
  ImGui::PushStyleColor(ImGuiCol_WindowBg,
                        ImVec4(0.05f, 0.05f, 0.08f, 0.92f));

  ImGui::SetNextWindowPos(ImVec2(0, 0));
  ImGui::SetNextWindowSize(ImVec2(windowWidth, windowHeight));
  ImGui::Begin("##SelectCharacter", nullptr,
               ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                   ImGuiWindowFlags_NoCollapse);

  // Title
  {
    const char* title = "Select Character";
    ImGui::SetWindowFontScale(2.5f);
    float titleWidth = ImGui::CalcTextSize(title).x;
    ImGui::SetCursorPos(
        ImVec2(centerX - titleWidth * 0.5f, windowHeight * 0.05f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.85f, 0.30f, 1.0f));
    ImGui::Text("%s", title);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }

  // Player info
  {
    char info[256];
    if (isMultiplayer) {
      snprintf(info, sizeof(info), "%s & %s | Device: %s",
               playerName.c_str(), playerName2.c_str(),
               detectedDevice.c_str());
    } else {
      snprintf(info, sizeof(info), "Player: %s | Device: %s",
               playerName.c_str(), detectedDevice.c_str());
    }
    ImGui::SetWindowFontScale(1.1f);
    float w = ImGui::CalcTextSize(info).x;
    ImGui::SetCursorPos(
        ImVec2(centerX - w * 0.5f, windowHeight * 0.14f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.7f, 0.7f, 0.75f, 1.0f));
    ImGui::Text("%s", info);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }

  float cardW = 220.0f;
  float cardH = 180.0f;
  float cardSpacing = 40.0f;
  float totalW = cardW * 2 + cardSpacing;
  float startX = centerX - totalW * 0.5f;

  // ---- Player 1 character selection ----
  {
    char p1Label[128];
    snprintf(p1Label, sizeof(p1Label), "%s - Choose Character:",
             playerName.c_str());
    ImGui::SetWindowFontScale(1.2f);
    float lw = ImGui::CalcTextSize(p1Label).x;
    ImGui::SetCursorPos(ImVec2(centerX - lw * 0.5f, windowHeight * 0.20f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.5f, 0.8f, 1.0f, 1.0f));
    ImGui::Text("%s", p1Label);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }

  float cardY1 = windowHeight * 0.25f;

  // Zeta card (P1)
  {
    ImGui::SetCursorPos(ImVec2(startX, cardY1));
    bool selected = (characterChoice == CharacterChoice::Zeta);
    ImVec4 bg = selected ? ImVec4(0.1f, 0.6f, 0.8f, 0.8f)
                         : ImVec4(0.12f, 0.12f, 0.18f, 0.8f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, bg);
    ImGui::BeginChild("##ZetaCardP1", ImVec2(cardW, cardH),
                      ImGuiChildFlags_Borders);
    ImGui::SetWindowFontScale(1.6f);
    float nameW = ImGui::CalcTextSize("Zeta").x;
    ImGui::SetCursorPos(ImVec2(cardW * 0.5f - nameW * 0.5f, 20.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.1f, 0.8f, 1.0f, 1.0f));
    ImGui::Text("Zeta");
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(0.95f);
    ImGui::SetCursorPosX(15.0f);
    ImGui::TextWrapped("Electric type\nDouble jump\nZap projectile\nCable "
                       "teleport");
    ImGui::SetWindowFontScale(1.0f);
    ImGui::EndChild();
    ImGui::PopStyleColor();
    if (ImGui::IsItemClicked()) {
      characterChoice = CharacterChoice::Zeta;
    }
  }

  // Theta card (P1)
  {
    ImGui::SetCursorPos(ImVec2(startX + cardW + cardSpacing, cardY1));
    bool selected = (characterChoice == CharacterChoice::Theta);
    ImVec4 bg = selected ? ImVec4(0.6f, 0.4f, 0.1f, 0.8f)
                         : ImVec4(0.12f, 0.12f, 0.18f, 0.8f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, bg);
    ImGui::BeginChild("##ThetaCardP1", ImVec2(cardW, cardH),
                      ImGuiChildFlags_Borders);
    ImGui::SetWindowFontScale(1.6f);
    float nameW = ImGui::CalcTextSize("Theta").x;
    ImGui::SetCursorPos(ImVec2(cardW * 0.5f - nameW * 0.5f, 20.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.9f, 0.6f, 0.2f, 1.0f));
    ImGui::Text("Theta");
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(0.95f);
    ImGui::SetCursorPosX(15.0f);
    ImGui::TextWrapped("Rock type\nGround slam\nLockdown mode\nPressure "
                       "plates");
    ImGui::SetWindowFontScale(1.0f);
    ImGui::EndChild();
    ImGui::PopStyleColor();
    if (ImGui::IsItemClicked()) {
      characterChoice = CharacterChoice::Theta;
    }
  }

  // ---- Player 2 character selection (multiplayer only) ----
  if (isMultiplayer) {
    {
      char p2Label[128];
      snprintf(p2Label, sizeof(p2Label), "%s - Choose Character:",
               playerName2.c_str());
      ImGui::SetWindowFontScale(1.2f);
      float lw = ImGui::CalcTextSize(p2Label).x;
      ImGui::SetCursorPos(ImVec2(centerX - lw * 0.5f, windowHeight * 0.50f));
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.7f, 0.3f, 1.0f));
      ImGui::Text("%s", p2Label);
      ImGui::PopStyleColor();
      ImGui::SetWindowFontScale(1.0f);
    }

    float cardY2 = windowHeight * 0.55f;

    // Zeta card (P2)
    {
      ImGui::SetCursorPos(ImVec2(startX, cardY2));
      bool selected = (characterChoice2 == CharacterChoice::Zeta);
      ImVec4 bg = selected ? ImVec4(0.1f, 0.6f, 0.8f, 0.8f)
                           : ImVec4(0.12f, 0.12f, 0.18f, 0.8f);
      ImGui::PushStyleColor(ImGuiCol_ChildBg, bg);
      ImGui::BeginChild("##ZetaCardP2", ImVec2(cardW, cardH),
                        ImGuiChildFlags_Borders);
      ImGui::SetWindowFontScale(1.6f);
      float nameW = ImGui::CalcTextSize("Zeta").x;
      ImGui::SetCursorPos(ImVec2(cardW * 0.5f - nameW * 0.5f, 20.0f));
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.1f, 0.8f, 1.0f, 1.0f));
      ImGui::Text("Zeta");
      ImGui::PopStyleColor();
      ImGui::SetWindowFontScale(0.95f);
      ImGui::SetCursorPosX(15.0f);
      ImGui::TextWrapped("Electric type\nDouble jump\nZap projectile\nCable "
                         "teleport");
      ImGui::SetWindowFontScale(1.0f);
      ImGui::EndChild();
      ImGui::PopStyleColor();
      if (ImGui::IsItemClicked()) {
        characterChoice2 = CharacterChoice::Zeta;
      }
    }

    // Theta card (P2)
    {
      ImGui::SetCursorPos(ImVec2(startX + cardW + cardSpacing, cardY2));
      bool selected = (characterChoice2 == CharacterChoice::Theta);
      ImVec4 bg = selected ? ImVec4(0.6f, 0.4f, 0.1f, 0.8f)
                           : ImVec4(0.12f, 0.12f, 0.18f, 0.8f);
      ImGui::PushStyleColor(ImGuiCol_ChildBg, bg);
      ImGui::BeginChild("##ThetaCardP2", ImVec2(cardW, cardH),
                        ImGuiChildFlags_Borders);
      ImGui::SetWindowFontScale(1.6f);
      float nameW = ImGui::CalcTextSize("Theta").x;
      ImGui::SetCursorPos(ImVec2(cardW * 0.5f - nameW * 0.5f, 20.0f));
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.9f, 0.6f, 0.2f, 1.0f));
      ImGui::Text("Theta");
      ImGui::PopStyleColor();
      ImGui::SetWindowFontScale(0.95f);
      ImGui::SetCursorPosX(15.0f);
      ImGui::TextWrapped("Rock type\nGround slam\nLockdown mode\nPressure "
                         "plates");
      ImGui::SetWindowFontScale(1.0f);
      ImGui::EndChild();
      ImGui::PopStyleColor();
      if (ImGui::IsItemClicked()) {
        characterChoice2 = CharacterChoice::Theta;
      }
    }
  }

  // Validation
  bool p1NoChoice = (characterChoice == CharacterChoice::None);
  bool p2NoChoice = isMultiplayer && (characterChoice2 == CharacterChoice::None);
  bool sameChoice = isMultiplayer && !p1NoChoice && !p2NoChoice
                    && (characterChoice == characterChoice2);
  bool canStart = !p1NoChoice && !p2NoChoice && !sameChoice;

  // Error message if same character chosen
  if (sameChoice) {
    const char* errMsg = "Players must choose different characters!";
    ImGui::SetWindowFontScale(1.0f);
    float errW = ImGui::CalcTextSize(errMsg).x;
    float errY = isMultiplayer ? windowHeight * 0.78f : windowHeight * 0.65f;
    ImGui::SetCursorPos(ImVec2(centerX - errW * 0.5f, errY));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.3f, 0.3f, 1.0f));
    ImGui::Text("%s", errMsg);
    ImGui::PopStyleColor();
  }

  ImVec2 buttonSize(280.0f, 52.0f);
  float spacing = 16.0f;
  float cursorY = isMultiplayer ? windowHeight * 0.82f : windowHeight * 0.72f;
  ImGui::SetWindowFontScale(1.15f);

  // Start Game
  ImGui::SetCursorPosY(cursorY);
  if (!canStart) {
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.4f);
  }
  PushButtonStyle(ImVec4(0.18f, 0.55f, 0.34f, 1.0f));
  if (CenteredButton("Start Game", buttonSize, centerX) && canStart) {
    currentState = GameState::Playing;
  }
  PopButtonStyle();
  if (!canStart) {
    ImGui::PopStyleVar();
  }

  // Back
  cursorY += buttonSize.y + spacing;
  ImGui::SetCursorPosY(cursorY);
  PushButtonStyle(ImVec4(0.65f, 0.18f, 0.18f, 1.0f));
  if (CenteredButton("Back", buttonSize, centerX)) {
    currentState = GameState::TypeName;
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
