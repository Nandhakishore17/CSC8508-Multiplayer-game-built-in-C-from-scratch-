#pragma once

#include <string>

namespace NCL::CSC8503 {

  enum class GameState {
    MainMenu,
    Playing,
    TestMode,
    TestLevelSelect,
    GraphicDesign,
    CharacterDesign,
    TestLevel1,
    TestLevel2,
    TestLevel3,
    // Start Game flow
    ModeSelect,        // Singleplayer / Multiplayer
    TypeName,          // Enter player name
    SelectCharacter,   // Choose Zeta or Theta
    Paused,
    ExitGame
  };

  enum class GameMode { None, Singleplayer, Multiplayer };
  enum class CharacterChoice { None, Zeta, Theta };

  class MainMenu {
  public:
    MainMenu() = default;
    ~MainMenu() = default;

    void Update(float dt);
    void UpdateLevelSelect(float dt);
    void UpdateModeSelect(float dt);
    void UpdateTypeName(float dt);
    void DetectInputDevice();
    void UpdateSelectCharacter(float dt);
    void UpdatePauseMenu(float dt);

    GameState GetState() const { return currentState; }
    bool ShouldExit() const { return currentState == GameState::ExitGame; }
    bool IsPaused() const { return currentState == GameState::Paused; }

    GameMode GetGameMode() const { return gameMode; }
    CharacterChoice GetCharacterChoice() const { return characterChoice; }
    CharacterChoice GetCharacterChoice2() const { return characterChoice2; }
    const std::string& GetPlayerName() const { return playerName; }
    const std::string& GetPlayerName2() const { return playerName2; }
    const std::string& GetDetectedDevice() const { return detectedDevice; }

    /// Call when ESC is pressed during gameplay to toggle pause
    void TogglePause(GameState returnState);

    /// Reset to main menu (e.g. when "Back" is pressed)
    void ReturnToMainMenu();

  private:
    GameState currentState = GameState::MainMenu;
    /// The gameplay state to resume when un-pausing
    GameState stateBeforePause = GameState::TestMode;

    // Start Game flow data
    GameMode gameMode = GameMode::None;
    CharacterChoice characterChoice = CharacterChoice::None;
    CharacterChoice characterChoice2 = CharacterChoice::None;
    char nameBuffer[64] = {};
    char nameBuffer2[64] = {};
    std::string playerName;
    std::string playerName2;
    std::string detectedDevice;
  };

} // namespace NCL::CSC8503
