#pragma once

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
    Paused,
    ExitGame
  };

  enum class HostingMode {
      Singleplayer = 0,
      Host = 1,
      Join = 2
  };

  class MainMenu {
  public:
    MainMenu() = default;
    ~MainMenu() = default;

    void Update(float dt);
    void UpdateLevelSelect(float dt);
    void UpdatePauseMenu(float dt);

    GameState GetState() const { return currentState; }
    HostingMode GetMode() const { return mode; }
    void SetMode(HostingMode setSP) { mode = setSP; }

    bool ShouldExit() const { return currentState == GameState::ExitGame; }
    bool IsPaused() const { return currentState == GameState::Paused; }

    /// Call when ESC is pressed during gameplay to toggle pause
    void TogglePause(GameState returnState);

    /// Reset to main menu (e.g. when "Back" is pressed)
    void ReturnToMainMenu();

  private:
    GameState currentState = GameState::MainMenu;

    HostingMode mode = HostingMode::Singleplayer;
    /// The gameplay state to resume when un-pausing
    GameState stateBeforePause = GameState::TestMode;
  };

} // namespace NCL::CSC8503
