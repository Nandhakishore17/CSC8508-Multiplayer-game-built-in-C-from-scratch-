#pragma once

#include <string>
#include <vector>

namespace NCL::CSC8503 {

/// Per-level score / timer HUD displayed in the top-right corner.
///
/// Usage — entering game:
///   ScoreHUD::Reset();
///   ScoreHUD::BeginLevel("Level 1");
///
/// Usage — level transition:
///   float elapsed = ScoreHUD::EndLevel();   // stops & records the time
///   ScoreHUD::BeginLevel("Level 2");        // restarts for next level
///
/// Every frame while playing:
///   ScoreHUD::Update(dt);
///   ScoreHUD::Render();
class ScoreHUD {
public:
  /// Reset all state (call when starting a new game session).
  static void Reset();

  /// Start timing a new level.  Resets the current level timer to zero.
  /// @param levelName  Label shown in the HUD (e.g. "Level 1").
  static void BeginLevel(const std::string& levelName = "");

  /// Stop the current level timer and push the result onto the history.
  /// @return elapsed seconds for the level that just ended.
  static float EndLevel();

  /// Accumulate time (call once per frame with frame delta).
  /// Respects paused state — will not tick while paused.
  static void Update(float dt);

  /// Draw the score overlay in the top-right corner (ImGui).
  static void Render();

  /// Pause the timer (singleplayer ESC menu).
  static void Pause();

  /// Resume the timer after pause.
  static void Resume();

  /// Current level elapsed seconds (keeps ticking while running).
  static float GetElapsedTime();

  /// Sum of all completed-level times.
  static float GetTotalScore();

  /// Whether the timer is currently running.
  static bool IsRunning();

  /// Set player context shown in the top-right score format:
  /// "<Character> <PlayerName> 3000-n".
  static void SetPlayerInfo(const std::string& playerName,
                            const std::string& characterName,
                            int initialScore = 3000);

  /// Set the current health values for Zeta and Theta (call each frame).
  static void SetPlayerHealths(float zetaHealth, float zetaMax, float thetaHealth, float thetaMax);

private:
  struct LevelRecord {
    std::string name;
    float       time;   // seconds
  };

  static bool                    running;
  static bool                    paused;
  static float                   currentTime;
  static float                   glowElapsed;  // drives glow animation
  static std::string             currentLevelName;
  static std::string             playerName;
  static std::string             characterName;
  static int                     initialScore;
  static std::vector<LevelRecord> history;

  // Health display (for multiplayer / both characters)
  static float zetaHealth;
  static float zetaMaxHealth;
  static float thetaHealth;
  static float thetaMaxHealth;
};

} // namespace NCL::CSC8503
