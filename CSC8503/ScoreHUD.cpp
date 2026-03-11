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
  float screenW = io.DisplaySize.x;

  // Panel sizing
  constexpr float panelW    = 240.0f;
  constexpr float margin    = 16.0f;
  constexpr float padX      = 14.0f;
  constexpr float padY      = 10.0f;

  // Estimate panel height: header + current timer + paused label + completed levels
  float lineH      = ImGui::GetTextLineHeightWithSpacing();
  int   extraLines = static_cast<int>(history.size());
  int   pausedLine = paused ? 1 : 0;
  float panelH     = padY * 2.0f + lineH * (2 + pausedLine + extraLines) + 4.0f;

  float posX = screenW - panelW - margin;
  float posY = margin;

  // Semi-transparent background panel
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(padX, padY));
  ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.06f, 0.06f, 0.10f, 0.82f));

  ImGui::SetNextWindowPos(ImVec2(posX, posY));
  ImGui::SetNextWindowSize(ImVec2(panelW, panelH));
  ImGui::Begin("##ScoreHUD", nullptr,
               ImGuiWindowFlags_NoTitleBar  | ImGuiWindowFlags_NoResize |
               ImGuiWindowFlags_NoMove      | ImGuiWindowFlags_NoScrollbar |
               ImGuiWindowFlags_NoCollapse  | ImGuiWindowFlags_NoInputs |
               ImGuiWindowFlags_NoFocusOnAppearing |
               ImGuiWindowFlags_NoBringToFrontOnFocus);

  // ---- Header ----
  {
    const char* header = currentLevelName.empty() ? "SCORE" : currentLevelName.c_str();
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.85f, 0.30f, 1.0f));
    ImGui::SetWindowFontScale(1.3f);
    ImGui::Text("%s", header);
    ImGui::SetWindowFontScale(1.0f);
    ImGui::PopStyleColor();
  }

  ImGui::Separator();

  // ---- Current level timer (with glow effect) ----
  {
    // Advance glow animation clock
    glowElapsed += io.DeltaTime;

    char timeBuf[32];
    FormatTime(currentTime, timeBuf, sizeof(timeBuf));

    ImGui::SetWindowFontScale(1.8f);
    float textW = ImGui::CalcTextSize(timeBuf).x;
    float textH = ImGui::CalcTextSize(timeBuf).y;
    float textX = posX + panelW - padX - textW;
    // Record cursor Y for the timer row, then compute screen-space position
    float cursorY = ImGui::GetCursorPosY();
    float textY   = posY + cursorY;

    ImDrawList* drawList = ImGui::GetWindowDrawList();

    // --- Glow layers: draw text at offsets with fading, pulsing alpha ---
    // Pulse strength oscillates gently so the glow "breathes"
    float pulse = 0.6f + 0.4f * sinf(glowElapsed * 2.5f);

    // Gold-tinted glow colour matching the game's accent
    auto glowCol = [&](float alpha) -> ImU32 {
      return IM_COL32(240, 210, 80, static_cast<int>(alpha * pulse * 255));
    };

    ImFont* font = ImGui::GetFont();
    float   fontSize = ImGui::GetFontSize();

    // Outer ring (large offset, very faint)
    constexpr float offsets[][2] = {
      { 0, -2}, { 0,  2}, {-2,  0}, { 2,  0},
      {-1.5f, -1.5f}, { 1.5f, -1.5f}, {-1.5f, 1.5f}, { 1.5f, 1.5f},
      { 0, -3.5f}, { 0,  3.5f}, {-3.5f,  0}, { 3.5f,  0},
    };
    for (auto& off : offsets) {
      float dist = sqrtf(off[0] * off[0] + off[1] * off[1]);
      float a    = (dist < 2.5f) ? 0.35f : 0.15f;
      drawList->AddText(font, fontSize,
                        ImVec2(textX + off[0], textY + off[1]),
                        glowCol(a), timeBuf);
    }

    // Core text: bright white
    drawList->AddText(font, fontSize,
                      ImVec2(textX, textY),
                      IM_COL32(255, 255, 255, 255), timeBuf);

    // Advance ImGui cursor past this row so subsequent widgets don't overlap
    ImGui::SetCursorPosY(cursorY + textH + ImGui::GetStyle().ItemSpacing.y);
    ImGui::SetWindowFontScale(1.0f);

    // Show PAUSED indicator when timer is frozen
    if (paused) {
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.9f, 0.4f, 0.4f, 1.0f));
      float pauseW = ImGui::CalcTextSize("PAUSED").x;
      ImGui::SetCursorPosX(panelW - padX * 2.0f - pauseW);
      ImGui::Text("PAUSED");
      ImGui::PopStyleColor();
    }
  }

  // ---- Completed level history ----
  if (!history.empty()) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.65f, 0.65f, 0.70f, 1.0f));
    for (auto& rec : history) {
      char timeBuf[32];
      FormatTime(rec.time, timeBuf, sizeof(timeBuf));
      const char* label = rec.name.empty() ? "Level" : rec.name.c_str();

      // Label left, time right
      ImGui::Text("%s", label);
      ImGui::SameLine();
      float tw = ImGui::CalcTextSize(timeBuf).x;
      ImGui::SetCursorPosX(panelW - padX * 2.0f - tw);
      ImGui::Text("%s", timeBuf);
    }
    ImGui::PopStyleColor();
  }

  ImGui::End();
  ImGui::PopStyleColor();
  ImGui::PopStyleVar(2);
}
