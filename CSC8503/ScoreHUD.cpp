#include "ScoreHUD.h"
#include "imgui.h"
#include <cmath>
#include <cstdio>

using namespace NCL::CSC8503;

// -- static storage ----------------------------------------------------------
bool                              ScoreHUD::running          = false;
bool                              ScoreHUD::paused           = false;
float                             ScoreHUD::currentTime      = 0.0f;
float                             ScoreHUD::glowElapsed      = 0.0f;
std::string                       ScoreHUD::currentLevelName = "";
std::string                       ScoreHUD::playerName       = "Player";
std::string                       ScoreHUD::characterName    = "Character";
int                               ScoreHUD::initialScore     = 3000;
std::vector<ScoreHUD::LevelRecord> ScoreHUD::history         = {};

// -- public API --------------------------------------------------------------

void ScoreHUD::Reset() {
  running          = false;
  paused           = false;
  currentTime      = 0.0f;
  glowElapsed      = 0.0f;
  currentLevelName.clear();
  history.clear();
}

void ScoreHUD::SetPlayerInfo(const std::string& inPlayerName,
                             const std::string& inCharacterName,
                             int inInitialScore) {
  playerName = inPlayerName.empty() ? "Player" : inPlayerName;
  characterName = inCharacterName.empty() ? "Character" : inCharacterName;
  initialScore = inInitialScore;
}

void ScoreHUD::BeginLevel(const std::string& levelName) {
  currentLevelName = levelName;
  currentTime      = 0.0f;
  paused           = false;
  running          = true;
}

float ScoreHUD::EndLevel() {
  running = false;
  float elapsed = currentTime;
  history.push_back({currentLevelName, elapsed});
  return elapsed;
}

void ScoreHUD::Update(float dt) {
  if (running && !paused) {
    currentTime += dt;
  }
}

void ScoreHUD::Pause() {
  paused = true;
}

void ScoreHUD::Resume() {
  paused = false;
}

float ScoreHUD::GetElapsedTime() {
  return currentTime;
}

float ScoreHUD::GetTotalScore() {
  float total = 0.0f;
  for (auto& r : history) total += r.time;
  if (running) total += currentTime;
  return total;
}

bool ScoreHUD::IsRunning() {
  return running;
}

// -- rendering ---------------------------------------------------------------

namespace {
  void FormatTime(float seconds, char* buf, size_t bufSize) {
    int mins = static_cast<int>(seconds) / 60;
    int secs = static_cast<int>(seconds) % 60;
    int ms   = static_cast<int>((seconds - static_cast<int>(seconds)) * 100);
    snprintf(buf, bufSize, "%02d:%02d.%02d", mins, secs, ms);
  }
} // namespace

void ScoreHUD::Render() {
  if (!running && !paused && history.empty()) return;

  ImGuiIO& io = ImGui::GetIO();
  constexpr float panelW = 420.0f * 0.75f;
  constexpr float panelH = 120.0f * 0.75f;
  constexpr float margin = 16.0f;

  ImGui::SetNextWindowPos(ImVec2(margin, margin));
  ImGui::SetNextWindowSize(ImVec2(panelW, panelH));

  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 10.0f));
  ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.06f, 0.06f, 0.10f, 0.82f));

  ImGui::Begin("##ScoreHUD", nullptr,
               ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                   ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoInputs |
                   ImGuiWindowFlags_NoFocusOnAppearing |
                   ImGuiWindowFlags_NoBringToFrontOnFocus);

  ImGui::SetWindowFontScale(1.2f);

  const char* header = currentLevelName.empty() ? "SCORE" : currentLevelName.c_str();
  ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.85f, 0.30f, 1.0f));
  ImGui::TextUnformatted(header);
  ImGui::PopStyleColor();
  ImGui::Separator();

  int elapsedSeconds = static_cast<int>(currentTime);
  int scoreValue = initialScore - elapsedSeconds;
  char scoreLine[256];
  snprintf(scoreLine, sizeof(scoreLine), "%s %s %d", characterName.c_str(),
           playerName.c_str(), scoreValue);
  ImGui::TextUnformatted(scoreLine);

  char timeBuf[32];
  FormatTime(currentTime, timeBuf, sizeof(timeBuf));
  ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.f, 1.f, 1.f, 1.f));
  ImGui::Text("Time: %s", timeBuf);
  ImGui::PopStyleColor();

  if (paused) {
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.9f, 0.4f, 0.4f, 1.0f));
    ImGui::TextUnformatted("PAUSED");
    ImGui::PopStyleColor();
  }

  ImGui::SetWindowFontScale(1.0f);

  ImGui::End();
  ImGui::PopStyleColor();
  ImGui::PopStyleVar(2);
}
