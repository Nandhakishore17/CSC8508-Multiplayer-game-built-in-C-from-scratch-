#pragma once

namespace NCL::CSC8503 {

  enum class GameState {
    MainMenu,
    Playing,
    TestMode,
    ExitGame
  };

  class MainMenu {
  public:
    MainMenu() = default;
    ~MainMenu() = default;

    void Update(float dt);

    GameState GetState() const { return currentState; }
    bool ShouldExit() const { return currentState == GameState::ExitGame; }

  private:
    GameState currentState = GameState::MainMenu;
  };

} // namespace NCL::CSC8503
