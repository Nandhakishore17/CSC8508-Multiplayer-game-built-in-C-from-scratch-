#include "MainMenu.h"
#include "LoadingScreen.h"
#include "ScoreHUD.h"
#include "Window.h"
#include "imgui.h"

#include "settings/HudSettings.hpp"

#include <iostream>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

#ifdef _WIN32
#include "Windows.h"
#include <Xinput.h>
#endif

#ifdef _PS5
#include "../PS5Core/PS5Window.h"
#include <pad.h>
#include <scebase.h>
#include <user_service.h>
#endif

using namespace NCL::CSC8503;

void MainMenu::ToggleCharacterChoice() {
  if (characterChoice == CharacterChoice::Zeta) {
    characterChoice = CharacterChoice::Theta;
  } else if (characterChoice == CharacterChoice::Theta) {
    characterChoice = CharacterChoice::Zeta;
  } else {
    characterChoice = CharacterChoice::Zeta;
  }
}

void MainMenu::RefreshLocalIPs() {
  if (localIPsDetected)
    return;
  localIPsDetected = true;
  localIPs.clear();

#ifdef _WIN32
  // Use ipconfig to detect local IPv4 addresses (avoids winsock header
  // conflicts)
  FILE* pipe = _popen("ipconfig", "r");
  if (pipe) {
    char line[512];
    while (fgets(line, sizeof(line), pipe)) {
      std::string s(line);
      // Look for "IPv4 Address" lines
      if (s.find("IPv4") != std::string::npos ||
          s.find("IPv4") != std::string::npos) {
        auto colon = s.find(':');
        if (colon != std::string::npos) {
          std::string ip = s.substr(colon + 1);
          // Trim whitespace
          while (!ip.empty() && (ip.front() == ' ' || ip.front() == '\t'))
            ip.erase(ip.begin());
          while (!ip.empty() &&
                 (ip.back() == ' ' || ip.back() == '\n' || ip.back() == '\r'))
            ip.pop_back();
          if (!ip.empty() && ip != "127.0.0.1") {
            localIPs.push_back(ip);
          }
        }
      }
    }
    _pclose(pipe);
  }
#endif

  if (localIPs.empty()) {
    localIPs.push_back("127.0.0.1");
  }
}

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
                   ImGuiWindowFlags_NoCollapse |
                   ImGuiWindowFlags_NoBringToFrontOnFocus);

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
  if (CenteredButton("Sandbox Mode", buttonSize, centerX)) {
    currentState = GameState::TestLevelSelect;
  }
  PopButtonStyle();

  // Exit Game
#ifndef _PS5
  cursorY += buttonSize.y + spacing;
  ImGui::SetCursorPosY(cursorY);
  PushButtonStyle(ImVec4(0.65f, 0.18f, 0.18f, 1.0f));
  if (CenteredButton("Exit Game", buttonSize, centerX)) {
    currentState = GameState::ExitGame;
  }
  PopButtonStyle();
#endif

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
  ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.05f, 0.05f, 0.08f, 0.92f));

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
    ImGui::SetCursorPos(ImVec2(centerX - w * 0.5f, windowHeight * 0.28f));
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
    networkRole = NetworkRole::None;
    std::memset(nameBuffer, 0, sizeof(nameBuffer));
    std::memset(nameBuffer2, 0, sizeof(nameBuffer2));
    currentState = GameState::TypeName;
  }
  PopButtonStyle();

  // Multiplayer
#ifndef _PS5
  cursorY += buttonSize.y + spacing;
  ImGui::SetCursorPosY(cursorY);
  PushButtonStyle(ImVec4(0.20f, 0.40f, 0.65f, 1.0f));
  if (CenteredButton("Multiplayer", buttonSize, centerX)) {
    gameMode = GameMode::Multiplayer;
    networkRole = NetworkRole::None;
    currentState = GameState::MultiplayerLobby;
  }
  PopButtonStyle();
#endif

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

void MainMenu::UpdateMultiplayerLobby(float dt) {
  if (currentState != GameState::MultiplayerLobby)
    return;

  ImGuiIO& io = ImGui::GetIO();
  float windowWidth = io.DisplaySize.x;
  float windowHeight = io.DisplaySize.y;
  float centerX = windowWidth * 0.5f;

  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12.0f, 8.0f));
  ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.05f, 0.05f, 0.08f, 0.92f));

  ImGui::SetNextWindowPos(ImVec2(0, 0));
  ImGui::SetNextWindowSize(ImVec2(windowWidth, windowHeight));
  ImGui::Begin("##MultiplayerLobby", nullptr,
               ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                   ImGuiWindowFlags_NoCollapse);

  // Title
  {
    const char* title = "Multiplayer";
    ImGui::SetWindowFontScale(2.5f);
    float titleWidth = ImGui::CalcTextSize(title).x;
    ImGui::SetCursorPos(
        ImVec2(centerX - titleWidth * 0.5f, windowHeight * 0.08f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.85f, 0.30f, 1.0f));
    ImGui::Text("%s", title);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }

  // Subtitle
  {
    const char* subtitle = "Create or join a game room";
    ImGui::SetWindowFontScale(1.3f);
    float w = ImGui::CalcTextSize(subtitle).x;
    ImGui::SetCursorPos(ImVec2(centerX - w * 0.5f, windowHeight * 0.17f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.7f, 0.7f, 0.75f, 1.0f));
    ImGui::Text("%s", subtitle);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }

  // --- Two selection cards ---
  float cardW = 260.0f;
  float cardH = 160.0f;
  float cardSpacing = 50.0f;
  float totalW = cardW * 2 + cardSpacing;
  float startX = centerX - totalW * 0.5f;
  float cardY = windowHeight * 0.24f;

  // Create Room card
  {
    ImGui::SetCursorPos(ImVec2(startX, cardY));
    bool selected = (networkRole == NetworkRole::Host);
    ImVec4 bg = selected ? ImVec4(0.12f, 0.50f, 0.30f, 0.85f)
                         : ImVec4(0.12f, 0.12f, 0.18f, 0.8f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, bg);
    ImGui::BeginChild("##CreateRoomCard", ImVec2(cardW, cardH)
#ifndef _PS5
                                              ,
                      ImGuiChildFlags_Borders
#endif
    );

    ImGui::SetWindowFontScale(1.8f);
    float nameW = ImGui::CalcTextSize("Create Room").x;
    ImGui::SetCursorPos(ImVec2(cardW * 0.5f - nameW * 0.5f, 18.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.3f, 1.0f, 0.5f, 1.0f));
    ImGui::Text("Create Room");
    ImGui::PopStyleColor();

    ImGui::SetWindowFontScale(1.0f);
    ImGui::SetCursorPosX(20.0f);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.75f, 0.75f, 0.8f, 1.0f));
    ImGui::TextWrapped("Host a new game session.\nOther players can "
                       "join\nusing your IP and port.");
    ImGui::PopStyleColor();

    if (selected) {
      float chkW = ImGui::CalcTextSize("[SELECTED]").x;
      ImGui::SetCursorPos(ImVec2(cardW * 0.5f - chkW * 0.5f, cardH - 28.0f));
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.3f, 1.0f, 0.5f, 1.0f));
      ImGui::Text("[SELECTED]");
      ImGui::PopStyleColor();
    }

    ImGui::SetWindowFontScale(1.0f);
    ImGui::EndChild();
    ImGui::PopStyleColor();
    if (ImGui::IsItemClicked()) {
      networkRole = NetworkRole::Host;
    }
  }

  // Join Room card
  {
    ImGui::SetCursorPos(ImVec2(startX + cardW + cardSpacing, cardY));
    bool selected = (networkRole == NetworkRole::Client);
    ImVec4 bg = selected ? ImVec4(0.15f, 0.35f, 0.60f, 0.85f)
                         : ImVec4(0.12f, 0.12f, 0.18f, 0.8f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, bg);
    ImGui::BeginChild("##JoinRoomCard", ImVec2(cardW, cardH)
#ifndef _PS5
                                            ,
                      ImGuiChildFlags_Borders
#endif
    );

    ImGui::SetWindowFontScale(1.8f);
    float nameW = ImGui::CalcTextSize("Join Room").x;
    ImGui::SetCursorPos(ImVec2(cardW * 0.5f - nameW * 0.5f, 18.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.4f, 0.7f, 1.0f, 1.0f));
    ImGui::Text("Join Room");
    ImGui::PopStyleColor();

    ImGui::SetWindowFontScale(1.0f);
    ImGui::SetCursorPosX(20.0f);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.75f, 0.75f, 0.8f, 1.0f));
    ImGui::TextWrapped(
        "Connect to an existing\ngame room using the\nhost's IP and port.");
    ImGui::PopStyleColor();

    if (selected) {
      float chkW = ImGui::CalcTextSize("[SELECTED]").x;
      ImGui::SetCursorPos(ImVec2(cardW * 0.5f - chkW * 0.5f, cardH - 28.0f));
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.4f, 0.7f, 1.0f, 1.0f));
      ImGui::Text("[SELECTED]");
      ImGui::PopStyleColor();
    }

    ImGui::SetWindowFontScale(1.0f);
    ImGui::EndChild();
    ImGui::PopStyleColor();
    if (ImGui::IsItemClicked()) {
      networkRole = NetworkRole::Client;
    }
  }

  // --- Connection details section ---
  float detailsY = cardY + cardH + 30.0f;
  float inputWidth = 320.0f;

  if (networkRole == NetworkRole::Host) {
    // Detect local IPs on first frame
    RefreshLocalIPs();

    // Display local IP addresses in a highlighted box
    {
      const char* label = "Your IP Address (share with friends)";
      ImGui::SetWindowFontScale(1.1f);
      float labelW = ImGui::CalcTextSize(label).x;
      ImGui::SetCursorPos(ImVec2(centerX - labelW * 0.5f, detailsY));
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.3f, 1.0f, 0.5f, 1.0f));
      ImGui::Text("%s", label);
      ImGui::PopStyleColor();
      ImGui::SetWindowFontScale(1.0f);
    }

    // IP address display panel
    {
      float panelW = 380.0f;
      float panelH = 24.0f + 26.0f * (float)localIPs.size();
      ImGui::SetCursorPos(ImVec2(centerX - panelW * 0.5f, detailsY + 26.0f));
      ImGui::PushStyleColor(ImGuiCol_ChildBg,
                            ImVec4(0.08f, 0.20f, 0.12f, 0.9f));
      ImGui::BeginChild("##IPPanel", ImVec2(panelW, panelH)
#ifndef _PS5
                                         ,
                        ImGuiChildFlags_Borders
#endif
      );
      ImGui::SetWindowFontScale(1.4f);
      for (size_t i = 0; i < localIPs.size(); ++i) {
        float ipW = ImGui::CalcTextSize(localIPs[i].c_str()).x;
        ImGui::SetCursorPosX(panelW * 0.5f - ipW * 0.5f);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.4f, 1.0f, 0.6f, 1.0f));
        ImGui::Text("%s", localIPs[i].c_str());
        ImGui::PopStyleColor();
      }
      ImGui::SetWindowFontScale(1.0f);
      ImGui::EndChild();
      ImGui::PopStyleColor();
    }

    float ipPanelBottom =
        detailsY + 26.0f + 24.0f + 26.0f * (float)localIPs.size() + 8.0f;

    // Host: port input
    {
      const char* portLabel = "Server Port";
      ImGui::SetWindowFontScale(1.1f);
      float labelW = ImGui::CalcTextSize(portLabel).x;
      ImGui::SetCursorPos(ImVec2(centerX - labelW * 0.5f, ipPanelBottom));
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.3f, 1.0f, 0.5f, 1.0f));
      ImGui::Text("%s", portLabel);
      ImGui::PopStyleColor();
      ImGui::SetWindowFontScale(1.0f);
    }
    ImGui::SetCursorPos(
        ImVec2(centerX - inputWidth * 0.5f, ipPanelBottom + 28.0f));
    ImGui::SetWindowFontScale(1.3f);
#ifndef _PS5
    ImGui::SetNextItemWidth(inputWidth);
    ImGui::InputTextWithHint("##HostPort", "12345", portBuffer,
                             sizeof(portBuffer),
                             ImGuiInputTextFlags_CharsDecimal);
#else
    ImGui::InputText("##HostPort", portBuffer, sizeof(portBuffer),
                     ImGuiInputTextFlags_CharsDecimal);
#endif

    ImGui::SetWindowFontScale(1.0f);
  } else if (networkRole == NetworkRole::Client) {
    // Client: IP + port input
    {
      const char* label = "Host IP Address";
      ImGui::SetWindowFontScale(1.1f);
      float labelW = ImGui::CalcTextSize(label).x;
      ImGui::SetCursorPos(ImVec2(centerX - labelW * 0.5f, detailsY));
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.4f, 0.7f, 1.0f, 1.0f));
      ImGui::Text("%s", label);
      ImGui::PopStyleColor();
      ImGui::SetWindowFontScale(1.0f);
    }
    ImGui::SetCursorPos(ImVec2(centerX - inputWidth * 0.5f, detailsY + 28.0f));
    ImGui::SetWindowFontScale(1.3f);
#ifndef _PS5
    ImGui::SetNextItemWidth(inputWidth);
    ImGui::InputTextWithHint("##JoinIP", "e.g. 192.168.1.100", ipBuffer,
                             sizeof(ipBuffer));
#else
    ImGui::InputText("##JoinIP", ipBuffer, sizeof(ipBuffer));
#endif
    ImGui::SetWindowFontScale(1.0f);

    {
      const char* label2 = "Port";
      ImGui::SetWindowFontScale(1.1f);
      float labelW2 = ImGui::CalcTextSize(label2).x;
      ImGui::SetCursorPos(ImVec2(centerX - labelW2 * 0.5f, detailsY + 68.0f));
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.4f, 0.7f, 1.0f, 1.0f));
      ImGui::Text("%s", label2);
      ImGui::PopStyleColor();
      ImGui::SetWindowFontScale(1.0f);
    }
    ImGui::SetCursorPos(ImVec2(centerX - inputWidth * 0.5f, detailsY + 96.0f));
    ImGui::SetWindowFontScale(1.3f);
#ifndef _PS5
    ImGui::SetNextItemWidth(inputWidth);
    ImGui::InputTextWithHint("##JoinPort", "12345", portBuffer,
                             sizeof(portBuffer),
                             ImGuiInputTextFlags_CharsDecimal);
#else
    ImGui::InputText("##JoinPort", portBuffer, sizeof(portBuffer),
                     ImGuiInputTextFlags_CharsDecimal);
#endif
    ImGui::SetWindowFontScale(1.0f);
  }

  // --- Buttons ---
  ImVec2 buttonSize(280.0f, 52.0f);
  float spacing = 16.0f;
  float cursorY = windowHeight * 0.78f;
  ImGui::SetWindowFontScale(1.15f);

  // Validation
  bool portEmpty = (std::strlen(portBuffer) == 0);
  bool ipEmpty =
      (networkRole == NetworkRole::Client) && (std::strlen(ipBuffer) == 0);
  bool canProceed =
      (networkRole != NetworkRole::None) && !portEmpty && !ipEmpty;

  // Next button
  ImGui::SetCursorPosY(cursorY);
  if (!canProceed) {
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.4f);
  }
  PushButtonStyle(ImVec4(0.18f, 0.55f, 0.34f, 1.0f));
  if (CenteredButton("Next", buttonSize, centerX) && canProceed) {
    hostPort = std::atoi(portBuffer);
    if (networkRole == NetworkRole::Client) {
      hostIP = ipBuffer;
    }
    std::memset(nameBuffer, 0, sizeof(nameBuffer));
    currentState = GameState::TypeName;
  }
  PopButtonStyle();
  if (!canProceed) {
    ImGui::PopStyleVar();
  }

  // Error hint when nothing selected
  if (networkRole == NetworkRole::None) {
    const char* hint = "Select Create Room or Join Room to continue";
    ImGui::SetWindowFontScale(0.95f);
    float hintW = ImGui::CalcTextSize(hint).x;
    ImGui::SetCursorPos(ImVec2(centerX - hintW * 0.5f, cursorY - 30.0f));
    float alpha = 0.5f + 0.3f * sinf((float)ImGui::GetTime() * 2.0f);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.8f, 0.8f, 0.4f, alpha));
    ImGui::Text("%s", hint);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.15f);
  }

  // Back button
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

void MainMenu::UpdateTypeName(float dt) {
  if (currentState != GameState::TypeName)
    return;

#ifdef _PS5
  static bool nameFetched = false;
  if (!nameFetched) {
    nameFetched = true;

    SceUserServiceUserId userId = SCE_USER_SERVICE_USER_ID_INVALID;
    SceUserServiceInitializeParams params{};
    params.priority = SCE_KERNEL_PRIO_FIFO_DEFAULT;
    sceUserServiceInitialize(&params);
    sceUserServiceGetInitialUser(&userId);

    if (userId != SCE_USER_SERVICE_USER_ID_INVALID) {
      SceUserServiceLoginUserIdList loggedInUsers{};
      char accountName[SCE_USER_SERVICE_MAX_USER_NAME_LENGTH + 1]{};
      if (sceUserServiceGetUserName(userId, accountName, sizeof(accountName)) ==
          SCE_OK) {
        playerName = accountName;
      }
    }
    if (playerName.empty()) {
      static const char kChars[] =
          "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
      static bool seeded = false;
      if (!seeded) {
        std::srand((unsigned)std::time(nullptr));
        seeded = true;
      }
      std::string randomName = "Player_";
      for (int i = 0; i < 5; ++i)
        randomName += kChars[std::rand() % (sizeof(kChars) - 1)];
      playerName = randomName;
    }
  }

  if (gameMode == GameMode::Multiplayer) {
    characterChoice = (networkRole == NetworkRole::Host)
                          ? CharacterChoice::Zeta
                          : CharacterChoice::Theta;
    localReady = false;
    remoteReady = false;
    currentState = GameState::WaitingRoom;
  } else {
    characterChoice = CharacterChoice::None;
    currentState = GameState::SelectCharacter;
  }
  return;
#endif

  ImGuiIO& io = ImGui::GetIO();
  float windowWidth = io.DisplaySize.x;
  float windowHeight = io.DisplaySize.y;
  float centerX = windowWidth * 0.5f;

  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12.0f, 8.0f));
  ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.05f, 0.05f, 0.08f, 0.92f));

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
    const char* modeStr;
    if (gameMode == GameMode::Singleplayer) {
      modeStr = "Mode: Singleplayer";
    } else if (networkRole == NetworkRole::Host) {
      modeStr = "Mode: Multiplayer (Host)";
    } else {
      modeStr = "Mode: Multiplayer (Client)";
    }
    ImGui::SetWindowFontScale(1.3f);
    float w = ImGui::CalcTextSize(modeStr).x;
    ImGui::SetCursorPos(ImVec2(centerX - w * 0.5f, windowHeight * 0.28f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.7f, 0.7f, 0.75f, 1.0f));
    ImGui::Text("%s", modeStr);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }

  // Name input fields
  float inputWidth = 320.0f;

  // Single name input (both singleplayer and network multiplayer)
  {
    const char* label = "Player";
    ImGui::SetWindowFontScale(1.1f);
    float labelW = ImGui::CalcTextSize(label).x;
    ImGui::SetCursorPos(ImVec2(centerX - labelW * 0.5f, windowHeight * 0.38f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.5f, 0.8f, 1.0f, 1.0f));
    ImGui::Text("%s", label);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }
  ImGui::SetCursorPos(
      ImVec2(centerX - inputWidth * 0.5f, windowHeight * 0.42f));
  ImGui::SetWindowFontScale(1.3f);
#ifndef _PS5
  ImGui::SetNextItemWidth(inputWidth);
  ImGui::InputTextWithHint("##PlayerName", "Enter your name...", nameBuffer,
                           sizeof(nameBuffer));
#else
  ImGui::InputText("##PlayerName", nameBuffer, sizeof(nameBuffer));
#endif
  ImGui::SetWindowFontScale(1.0f);

  // Validation
  bool name1Empty = (std::strlen(nameBuffer) == 0);
  bool canProceed = !name1Empty;

  ImVec2 buttonSize(280.0f, 52.0f);
  float spacing = 16.0f;
  float cursorY = windowHeight * 0.55f;
  ImGui::SetWindowFontScale(1.15f);

  // Next (only enabled when validation passes)

  ImGui::SetCursorPosY(cursorY);
  if (!canProceed) {
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.4f);
  }
  PushButtonStyle(ImVec4(0.18f, 0.55f, 0.34f, 1.0f));
  if (CenteredButton("Next", buttonSize, centerX) && canProceed) {
    playerName = nameBuffer;

    if (gameMode == GameMode::Multiplayer) {
      characterChoice = (networkRole == NetworkRole::Host)
                            ? CharacterChoice::Zeta
                            : CharacterChoice::Theta;
      localReady = false;
      remoteReady = false;
      // Use loading screen instead of direct transition
      std::string message = (networkRole == NetworkRole::Host)
                                ? "Starting Game Server..."
                                : "Connecting to Server...";
      std::string tip = "Initializing multiplayer connection";
      BeginLoading(GameState::WaitingRoom, message, tip);
    } else {
      characterChoice = CharacterChoice::None;
      currentState = GameState::SelectCharacter;
    }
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
    localReady = false;
    remoteReady = false;

    if (gameMode == GameMode::Multiplayer) {
      currentState = GameState::MultiplayerLobby;
    } else {
      currentState = GameState::ModeSelect;
    }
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

  if (XInputGetState(0, &state) == 0) {
    gamepadConnected = true;
  }
#endif

#ifdef _PS5
  // Ask the PS5 window's controller if a pad is connected
  auto win = static_cast<NCL::PS5::PS5Window*>(NCL::Window::GetWindow());
  if (win && win->GetController()) {
    ScePadData padData;
    int ret = scePadReadState(win->GetController()->GetPadHandle(), &padData);
#ifdef SCE_OK
    if (ret == SCE_OK && padData.connected) {
#else
    if (ret == 0 && padData.connected) {
#endif
      gamepadConnected = true;
    }
  }
#endif

  detectedDevice = gamepadConnected ? "Gamepad" : "Keyboard + Mouse";
}

void MainMenu::UpdateSelectCharacter(float dt) {
  if (currentState != GameState::SelectCharacter)
    return;

#ifdef _WIN32
  XINPUT_STATE state{};
  if (XInputGetState(0, &state) == ERROR_SUCCESS) {
    WORD buttons = state.Gamepad.wButtons;

    bool yDown = (buttons & XINPUT_GAMEPAD_Y) != 0;
    bool yPressed = yDown && !yButtonWasDown;
    yButtonWasDown = yDown;

    if (yPressed) {
      ToggleCharacterChoice();
    }
  } else {
    yButtonWasDown = false;
  }
#endif
#ifdef _PS5
  ScePadData padData;

  auto win = static_cast<NCL::PS5::PS5Window*>(NCL::Window::GetWindow());
  if (win && win->GetController()) {
    int ret = scePadReadState(win->GetController()->GetPadHandle(), &padData);
#ifdef SCE_OK
    if (ret == SCE_OK && padData.connected) {
#else
    if (ret == 0 && padData.connected) {
#endif
      bool triangleDown = (padData.buttons & SCE_PAD_BUTTON_TRIANGLE) != 0;
      bool trianglePressed = triangleDown && !yButtonWasDown;
      yButtonWasDown = triangleDown;

      if (trianglePressed) {
        ToggleCharacterChoice();
      }
    } else {
      yButtonWasDown = false;
    }
  }
  if (characterChoice == CharacterChoice::None) {
    characterChoice = CharacterChoice::Zeta;
  }
#endif

  bool isMultiplayer = (gameMode == GameMode::Multiplayer);

  ImGuiIO& io = ImGui::GetIO();
  float windowWidth = io.DisplaySize.x;
  float windowHeight = io.DisplaySize.y;
  float centerX = windowWidth * 0.5f;

  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12.0f, 8.0f));
  ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.05f, 0.05f, 0.08f, 0.92f));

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
        ImVec2(centerX - titleWidth * 0.5f, windowHeight * 0.08f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.85f, 0.30f, 1.0f));
    ImGui::Text("%s", title);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }

  // Player info
  {
    char info[256];
    if (isMultiplayer) {
      const char* roleStr =
          (networkRole == NetworkRole::Host) ? "Host" : "Client";
      snprintf(info, sizeof(info), "Player: %s | %s | Port: %d",
               playerName.c_str(), roleStr, hostPort);
    } else {
      snprintf(info, sizeof(info), "Player: %s | Device: %s",
               playerName.c_str(), detectedDevice.c_str());
    }
    ImGui::SetWindowFontScale(1.1f);
    float w = ImGui::CalcTextSize(info).x;
    ImGui::SetCursorPos(ImVec2(centerX - w * 0.5f, windowHeight * 0.18f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.7f, 0.7f, 0.75f, 1.0f));
    ImGui::Text("%s", info);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }
#ifndef _PS5
  float cardW = 260.0f;
  float cardH = 220.0f;
#endif
#ifdef _PS5
  float cardW = 400.0f;
  float cardH = 400.0f;
#endif
  float cardSpacing = 50.0f;
  float totalW = cardW * 2 + cardSpacing;
  float startX = centerX - totalW * 0.5f;

  // Character selection label
  {
    char label[128];
    snprintf(label, sizeof(label),
             "%s - Choose Your Character:", playerName.c_str());
    ImGui::SetWindowFontScale(1.2f);
    float lw = ImGui::CalcTextSize(label).x;
    ImGui::SetCursorPos(ImVec2(centerX - lw * 0.5f, windowHeight * 0.25f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.5f, 0.8f, 1.0f, 1.0f));
    ImGui::Text("%s", label);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }

  float cardY = windowHeight * 0.31f;

  // Zeta card
  {
    ImGui::SetCursorPos(ImVec2(startX, cardY));
    bool selected = (characterChoice == CharacterChoice::Zeta);
    ImVec4 bg = selected ? ImVec4(0.1f, 0.6f, 0.8f, 0.8f)
                         : ImVec4(0.12f, 0.12f, 0.18f, 0.8f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, bg);
    ImGui::BeginChild("##ZetaCard", ImVec2(cardW, cardH)
#ifndef _PS5
                                        ,
                      ImGuiChildFlags_Borders
#endif
                      ,
                      ImGuiWindowFlags_NoScrollbar |
                          ImGuiWindowFlags_NoScrollWithMouse);

    ImGui::SetWindowFontScale(1.8f);
    float nameW = ImGui::CalcTextSize("Zeta").x;
    ImGui::SetCursorPos(ImVec2(cardW * 0.5f - nameW * 0.5f, 20.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.1f, 0.8f, 1.0f, 1.0f));
    ImGui::Text("Zeta");
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
    ImGui::SetCursorPosX(20.0f);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.75f, 0.75f, 0.8f, 1.0f));
    ImGui::TextWrapped(
        "Electric type\nDouble jump\nZap projectile\nCable teleport");
    ImGui::PopStyleColor();
    if (selected) {
      float chkW = ImGui::CalcTextSize("[SELECTED]").x;
      ImGui::SetCursorPos(ImVec2(cardW * 0.5f - chkW * 0.5f, cardH - 30.0f));
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.1f, 0.8f, 1.0f, 1.0f));
      ImGui::Text("[SELECTED]");
      ImGui::PopStyleColor();
    }

#ifndef _PS5
    if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) &&
        ImGui::IsMouseClicked(0)) {
      characterChoice = CharacterChoice::Zeta;
    }
#endif

    ImGui::SetWindowFontScale(1.0f);
    ImGui::EndChild();
    ImGui::PopStyleColor();
  }

  // Theta card
  {
    ImGui::SetCursorPos(ImVec2(startX + cardW + cardSpacing, cardY));
    bool selected = (characterChoice == CharacterChoice::Theta);
    ImVec4 bg = selected ? ImVec4(0.6f, 0.4f, 0.1f, 0.8f)
                         : ImVec4(0.12f, 0.12f, 0.18f, 0.8f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, bg);
    ImGui::BeginChild("##ThetaCard", ImVec2(cardW, cardH)
#ifndef _PS5
                                         ,
                      ImGuiChildFlags_Borders
#endif
                      ,
                      ImGuiWindowFlags_NoScrollbar |
                          ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::SetWindowFontScale(1.8f);
    float nameW = ImGui::CalcTextSize("Theta").x;
    ImGui::SetCursorPos(ImVec2(cardW * 0.5f - nameW * 0.5f, 20.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.9f, 0.6f, 0.2f, 1.0f));
    ImGui::Text("Theta");
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
    ImGui::SetCursorPosX(20.0f);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.75f, 0.75f, 0.8f, 1.0f));
    ImGui::TextWrapped(
        "Rock type\nGround slam\nLockdown mode\nPressure plates");
    ImGui::PopStyleColor();
    if (selected) {
      float chkW = ImGui::CalcTextSize("[SELECTED]").x;
      ImGui::SetCursorPos(ImVec2(cardW * 0.5f - chkW * 0.5f, cardH - 30.0f));
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.9f, 0.6f, 0.2f, 1.0f));
      ImGui::Text("[SELECTED]");
      ImGui::PopStyleColor();
    }

#ifndef _PS5
    if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) &&
        ImGui::IsMouseClicked(0)) {
      characterChoice = CharacterChoice::Theta;
    }
#endif

    ImGui::SetWindowFontScale(1.0f);
    ImGui::EndChild();
    ImGui::PopStyleColor();
  }

  // Validation
  bool noChoice = (characterChoice == CharacterChoice::None);
  bool canStart = !noChoice;

  ImVec2 buttonSize(280.0f, 52.0f);
  float spacing = 16.0f;
  float cursorY = windowHeight * 0.78f;
  ImGui::SetWindowFontScale(1.15f);

  // Start Game / Enter Lobby
  ImGui::SetCursorPosY(cursorY);
  if (!canStart) {
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.4f);
  }
  PushButtonStyle(ImVec4(0.18f, 0.55f, 0.34f, 1.0f));
  const char* goLabel = isMultiplayer ? "Enter Lobby" : "Start Game";
  if (CenteredButton(goLabel, buttonSize, centerX) && canStart) {
    if (isMultiplayer) {
      localReady = false;
      remoteReady = false;
      currentState = GameState::WaitingRoom;
    } else {
      BeginLoading(GameState::Playing, "Entering Game...",
                   "Prepare for adventure!");
    }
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

void MainMenu::UpdateWaitingRoom(float dt) {
  if (currentState != GameState::WaitingRoom)
    return;

  ImGuiIO& io = ImGui::GetIO();
  float windowWidth = io.DisplaySize.x;
  float windowHeight = io.DisplaySize.y;
  float centerX = windowWidth * 0.5f;

  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12.0f, 8.0f));
  ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.05f, 0.05f, 0.08f, 0.92f));

  ImGui::SetNextWindowPos(ImVec2(0, 0));
  ImGui::SetNextWindowSize(ImVec2(windowWidth, windowHeight));
  ImGui::Begin("##WaitingRoom", nullptr,
               ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                   ImGuiWindowFlags_NoCollapse);

  // Title
  {
    const char* title = "Game Lobby";
    ImGui::SetWindowFontScale(2.5f);
    float titleWidth = ImGui::CalcTextSize(title).x;
    ImGui::SetCursorPos(
        ImVec2(centerX - titleWidth * 0.5f, windowHeight * 0.05f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.85f, 0.30f, 1.0f));
    ImGui::Text("%s", title);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }

  // Connection info bar
  {
    char connInfo[256];
    if (networkRole == NetworkRole::Host) {
      RefreshLocalIPs();
      const char* ip = localIPs.empty() ? "127.0.0.1" : localIPs[0].c_str();
      snprintf(connInfo, sizeof(connInfo), "Hosting on  %s : %d", ip, hostPort);
    } else {
      snprintf(connInfo, sizeof(connInfo), "Connecting to  %s : %d",
               hostIP.c_str(), hostPort);
    }
    ImGui::SetWindowFontScale(1.15f);
    float w = ImGui::CalcTextSize(connInfo).x;
    ImGui::SetCursorPos(ImVec2(centerX - w * 0.5f, windowHeight * 0.13f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.5f, 0.9f, 0.7f, 1.0f));
    ImGui::Text("%s", connInfo);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);
  }

  // --- Two player panels ---
  float panelW = 280.0f;
  float panelH = 260.0f;
  float panelSpacing = 40.0f;
  float totalW = panelW * 2 + panelSpacing;
  float panelStartX = centerX - totalW * 0.5f;
  float panelY = windowHeight * 0.22f;

  const char* charName = (characterChoice == CharacterChoice::Zeta)    ? "Zeta"
                         : (characterChoice == CharacterChoice::Theta) ? "Theta"
                                                                       : "None";
  ImVec4 charColor = (characterChoice == CharacterChoice::Zeta)
                         ? ImVec4(0.1f, 0.8f, 1.0f, 1.0f)
                         : ImVec4(0.9f, 0.6f, 0.2f, 1.0f);

  // --- Local Player panel ---
  {
    ImGui::SetCursorPos(ImVec2(panelStartX, panelY));
    ImVec4 bg = localReady ? ImVec4(0.08f, 0.30f, 0.15f, 0.9f)
                           : ImVec4(0.12f, 0.12f, 0.18f, 0.85f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, bg);
    ImGui::BeginChild("##LocalPlayer", ImVec2(panelW, panelH)
#ifndef _PS5
                                           ,
                      ImGuiChildFlags_Borders
#endif
    );

    // "You" label
    {
      const char* youLabel =
          (networkRole == NetworkRole::Host) ? "You (Host)" : "You (Client)";
      ImGui::SetWindowFontScale(1.5f);
      float lw = ImGui::CalcTextSize(youLabel).x;
      ImGui::SetCursorPos(ImVec2(panelW * 0.5f - lw * 0.5f, 12.0f));
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.85f, 0.30f, 1.0f));
      ImGui::Text("%s", youLabel);
      ImGui::PopStyleColor();
      ImGui::SetWindowFontScale(1.0f);
    }

    // Separator line
    ImGui::SetCursorPos(ImVec2(15.0f, 48.0f));
    ImGui::PushStyleColor(ImGuiCol_Separator, ImVec4(0.4f, 0.4f, 0.5f, 0.5f));
    ImGui::Separator();
    ImGui::PopStyleColor();

    // Player name
    {
      char nameLabel[128];
      snprintf(nameLabel, sizeof(nameLabel), "Name: %s", playerName.c_str());
      ImGui::SetWindowFontScale(1.15f);
      ImGui::SetCursorPos(ImVec2(20.0f, 62.0f));
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.85f, 0.85f, 0.9f, 1.0f));
      ImGui::Text("%s", nameLabel);
      ImGui::PopStyleColor();
      ImGui::SetWindowFontScale(1.0f);
    }

    // Character
    {
      ImGui::SetWindowFontScale(1.15f);
      ImGui::SetCursorPos(ImVec2(20.0f, 92.0f));
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.7f, 0.7f, 0.75f, 1.0f));
      ImGui::Text("Character:");
      ImGui::PopStyleColor();

      ImGui::SameLine();
      ImGui::PushStyleColor(ImGuiCol_Text, charColor);
      ImGui::Text("%s", charName);
      ImGui::PopStyleColor();
      ImGui::SetWindowFontScale(1.0f);
    }

    // Device
    {
      char devLabel[128];
      snprintf(devLabel, sizeof(devLabel), "Device: %s",
               detectedDevice.c_str());
      ImGui::SetWindowFontScale(1.0f);
      ImGui::SetCursorPos(ImVec2(20.0f, 122.0f));
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.6f, 0.6f, 0.65f, 1.0f));
      ImGui::Text("%s", devLabel);
      ImGui::PopStyleColor();
    }

    // Ready status
    {
      ImGui::SetCursorPos(ImVec2(20.0f, panelH - 55.0f));
      ImGui::SetWindowFontScale(1.4f);
      if (localReady) {
        float rw = ImGui::CalcTextSize("READY").x;
        ImGui::SetCursorPosX(panelW * 0.5f - rw * 0.5f);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.2f, 1.0f, 0.4f, 1.0f));
        ImGui::Text("READY");
        ImGui::PopStyleColor();
      } else {
        float rw = ImGui::CalcTextSize("NOT READY").x;
        ImGui::SetCursorPosX(panelW * 0.5f - rw * 0.5f);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.7f, 0.7f, 0.3f, 1.0f));
        ImGui::Text("NOT READY");
        ImGui::PopStyleColor();
      }
      ImGui::SetWindowFontScale(1.0f);
    }

    ImGui::EndChild();
    ImGui::PopStyleColor();
  }

  // --- Remote Player panel ---
  {
    ImGui::SetCursorPos(ImVec2(panelStartX + panelW + panelSpacing, panelY));
    ImVec4 bg = remoteReady ? ImVec4(0.08f, 0.30f, 0.15f, 0.9f)
                            : ImVec4(0.12f, 0.12f, 0.18f, 0.85f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, bg);
    ImGui::BeginChild("##RemotePlayer", ImVec2(panelW, panelH)
#ifndef _PS5
                                            ,
                      ImGuiChildFlags_Borders
#endif
    );

    // "Opponent" label
    {
      const char* oppLabel = (networkRole == NetworkRole::Host)
                                 ? "Player 2 (Client)"
                                 : "Player 1 (Host)";
      ImGui::SetWindowFontScale(1.5f);
      float lw = ImGui::CalcTextSize(oppLabel).x;
      ImGui::SetCursorPos(ImVec2(panelW * 0.5f - lw * 0.5f, 12.0f));
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.85f, 0.30f, 1.0f));
      ImGui::Text("%s", oppLabel);
      ImGui::PopStyleColor();
      ImGui::SetWindowFontScale(1.0f);
    }

    // Separator
    ImGui::SetCursorPos(ImVec2(15.0f, 48.0f));
    ImGui::PushStyleColor(ImGuiCol_Separator, ImVec4(0.4f, 0.4f, 0.5f, 0.5f));
    ImGui::Separator();
    ImGui::PopStyleColor();

    // Waiting for connection message (placeholder until networking is
    // integrated)
    {
      ImGui::SetWindowFontScale(1.1f);
      ImGui::SetCursorPos(ImVec2(20.0f, 62.0f));
      if (!remotePlayerName.empty()) {
        char nameLabel[128];
        snprintf(nameLabel, sizeof(nameLabel), "Name: %s",
                 remotePlayerName.c_str());
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.85f, 0.85f, 0.9f, 1.0f));
        ImGui::Text("%s", nameLabel);
        ImGui::PopStyleColor();
      } else {
        float dotTime = (float)ImGui::GetTime();
        int dotCount = ((int)(dotTime * 2.0f)) % 4;
        char waitMsg[64];
        snprintf(waitMsg, sizeof(waitMsg), "Waiting for player%.*s", dotCount,
                 "...");
        float mw = ImGui::CalcTextSize(waitMsg).x;
        ImGui::SetCursorPos(ImVec2(panelW * 0.5f - mw * 0.5f, 90.0f));
        float alpha = 0.5f + 0.3f * sinf(dotTime * 2.5f);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.6f, 0.6f, 0.7f, alpha));
        ImGui::Text("%s", waitMsg);
        ImGui::PopStyleColor();
      }
      ImGui::SetWindowFontScale(1.0f);
    }

    // Remote ready status
    {
      ImGui::SetCursorPos(ImVec2(20.0f, panelH - 55.0f));
      ImGui::SetWindowFontScale(1.4f);
      if (remoteReady) {
        float rw = ImGui::CalcTextSize("READY").x;
        ImGui::SetCursorPosX(panelW * 0.5f - rw * 0.5f);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.2f, 1.0f, 0.4f, 1.0f));
        ImGui::Text("READY");
        ImGui::PopStyleColor();
      } else {
        float rw = ImGui::CalcTextSize("NOT READY").x;
        ImGui::SetCursorPosX(panelW * 0.5f - rw * 0.5f);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.6f, 0.3f, 0.3f, 1.0f));
        ImGui::Text("NOT READY");
        ImGui::PopStyleColor();
      }
      ImGui::SetWindowFontScale(1.0f);
    }

    ImGui::EndChild();
    ImGui::PopStyleColor();
  }

  // --- Buttons ---
  ImVec2 buttonSize(280.0f, 52.0f);
  float spacing = 16.0f;
  float cursorY = windowHeight * 0.68f;
  ImGui::SetWindowFontScale(1.15f);

  // Ready / Cancel Ready toggle
  ImGui::SetCursorPosY(cursorY);
  if (localReady) {
    PushButtonStyle(ImVec4(0.55f, 0.45f, 0.12f, 1.0f));
    if (CenteredButton("Cancel Ready", buttonSize, centerX)) {
      localReady = false;
    }
    PopButtonStyle();
  } else {
    PushButtonStyle(ImVec4(0.18f, 0.65f, 0.34f, 1.0f));
    if (CenteredButton("Ready", buttonSize, centerX)) {
      localReady = true;
    }
    PopButtonStyle();
  }

  // Start Game (requires BOTH ready)
  bool bothReady = localReady && remoteReady;
  cursorY += buttonSize.y + spacing;
  ImGui::SetCursorPosY(cursorY);
  if (!bothReady) {
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.35f);
  }
  PushButtonStyle(ImVec4(0.18f, 0.55f, 0.34f, 1.0f));
  if (CenteredButton("Start Game", buttonSize, centerX) && bothReady) {
    currentState = GameState::Playing;
  }
  PopButtonStyle();
  if (!bothReady) {
    ImGui::PopStyleVar();
  }

  // Status hint when not both ready
  if (!bothReady) {
    const char* hint = "Both players must be READY to start";
    ImGui::SetWindowFontScale(0.95f);
    float hintW = ImGui::CalcTextSize(hint).x;
    ImGui::SetCursorPos(
        ImVec2(centerX - hintW * 0.5f, cursorY + buttonSize.y + 6.0f));
    float alpha = 0.4f + 0.3f * sinf((float)ImGui::GetTime() * 2.0f);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.8f, 0.6f, 0.3f, alpha));
    ImGui::Text("%s", hint);
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.15f);
  }

  // Back button
  cursorY += buttonSize.y + spacing + 20.0f;
  ImGui::SetCursorPosY(cursorY);
  PushButtonStyle(ImVec4(0.65f, 0.18f, 0.18f, 1.0f));
  if (CenteredButton("Back", buttonSize, centerX)) {
    localReady = false;
    remoteReady = false;
    currentState = GameState::SelectCharacter;
  }
  PopButtonStyle();

  ImGui::SetWindowFontScale(1.0f);
  ImGui::End();
  ImGui::PopStyleColor(1);
  ImGui::PopStyleVar(3);
}

void MainMenu::TogglePause(GameState returnState) {
  if (currentState == GameState::Paused) {
    ScoreHUD::Resume();
    currentState = stateBeforePause;
  } else {
    stateBeforePause = returnState;
    ScoreHUD::Pause();
    currentState = GameState::Paused;
  }
}

void MainMenu::ReturnToMainMenu() {
  gameMode = GameMode::Singleplayer;
  networkRole = NetworkRole::None;
  std::memset(nameBuffer, 0, sizeof(nameBuffer));
  std::memset(nameBuffer2, 0, sizeof(nameBuffer2));
  currentState = GameState::MainMenu;
}

void MainMenu::BeginLoading(GameState targetState, const std::string& message,
                            const std::string& tip) {
  loadingTarget = targetState;
  loadingFrameCount = 0;
  currentState = GameState::Loading;

  LoadingScreen::Show(message, tip);
}

void MainMenu::UpdateLoading(float dt) {
  if (currentState != GameState::Loading) {
    return;
  }

  LoadingScreen::Render(dt);

  ++loadingFrameCount;
  if (loadingFrameCount >= 60) {
    LoadingScreen::Hide();
    currentState = loadingTarget;
  }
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
  ImGui::PushStyleColor(ImGuiCol_WindowBg,
                        ImVec4(settings::Hud::PanelBgR, settings::Hud::PanelBgG,
                               settings::Hud::PanelBgB,
                               settings::Hud::PanelBgA));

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
        ImVec2(centerX - titleW * 0.5f, panelH * settings::Hud::TitleOffsetY));
    ImGui::PushStyleColor(ImGuiCol_Text,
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
  PushButtonStyle(ImVec4(settings::Hud::BackBtnR, settings::Hud::BackBtnG,
                         settings::Hud::BackBtnB, 1.0f));
  if (CenteredButton("Back", btnSize, centerX)) {
    currentState = GameState::MainMenu;
  }
  PopButtonStyle();

  ImGui::SetWindowFontScale(1.0f);
  ImGui::End();
  ImGui::PopStyleColor(1);
  ImGui::PopStyleVar(3);

  // Show score/timer overlay in the top-right corner while paused
  ScoreHUD::Render();
}

void MainMenu::RenderNotifications(float dt) {
  for (auto& n : globalNotifications) {
    n.timeRemaining -= dt;
  }
  std::erase_if(globalNotifications,
                [](const Notification& n) { return n.timeRemaining <= 0.0f; });

  if (globalNotifications.empty())
    return;

  const float padding = 10.0f;
  Vector2i viewportSize = Window::GetWindow()->GetScreenSize();
  float yOffset = padding;

  for (size_t i = 0; i < globalNotifications.size(); ++i) {
    auto& n = globalNotifications[i];
    float alpha = std::min(n.timeRemaining, 1.0f); // fade out in last second

    ImGui::SetNextWindowPos(ImVec2(viewportSize.x - padding, yOffset),
                            ImGuiCond_Always, ImVec2(1.0f, 0.0f));
    ImGui::SetNextWindowBgAlpha(1.f * alpha);

    std::string windowName = "##notification_" + std::to_string(i);
    ImGui::Begin(windowName.c_str(), nullptr,
                 ImGuiWindowFlags_NoDecoration |
                     ImGuiWindowFlags_AlwaysAutoResize |
                     ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoFocusOnAppearing |
                     ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove);

    ImGui::PushStyleColor(ImGuiCol_Text,
                          ImVec4(n.colour.x, n.colour.y, n.colour.z, alpha));
    ImGui::TextUnformatted(n.message.c_str());
    ImGui::PopStyleColor();

    yOffset += ImGui::GetWindowHeight() + 4.0f;
    ImGui::End();
  }
}