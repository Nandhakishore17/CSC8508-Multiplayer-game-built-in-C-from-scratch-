#pragma once

#include <string>
#include <vector>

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
    ModeSelect,          // Singleplayer / Multiplayer
    MultiplayerLobby,    // Create Room / Join Room
    TypeName,            // Enter player name
    SelectCharacter,     // Choose Zeta or Theta
    WaitingRoom,         // Both players ready up before starting
    Loading,             // Animated loading screen before heavy init
    Paused,
    ExitGame
  };

  enum class GameMode { None, Singleplayer, Multiplayer };
  enum class CharacterChoice { None, Zeta, Theta };
  enum class NetworkRole { None, Host, Client };

  class MainMenu {
  public:
    MainMenu() = default;
    ~MainMenu() = default;

    void Update(float dt);
    void UpdateLevelSelect(float dt);
    void UpdateModeSelect(float dt);
    void UpdateMultiplayerLobby(float dt);
    void UpdateTypeName(float dt);
    void DetectInputDevice();
    void UpdateSelectCharacter(float dt);
    void UpdateWaitingRoom(float dt);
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
    NetworkRole GetNetworkRole() const { return networkRole; }
    int GetHostPort() const { return hostPort; }
    const std::string& GetHostIP() const { return hostIP; }
    bool IsLocalReady() const { return localReady; }
    bool IsRemoteReady() const { return remoteReady; }

    /// Set remote player's ready state (called by networking layer)
    void SetRemoteReady(bool ready) { remoteReady = ready; }

    /// Call when ESC is pressed during gameplay to toggle pause
    void TogglePause(GameState returnState);

    /// Reset to main menu (e.g. when "Back" is pressed)
    void ReturnToMainMenu();

    void SetToPlay() { currentState = GameState::Playing; } //TODO replace with being able to click the button

    /// Transition to the Loading screen, then automatically enter targetState.
    /// @param targetState  The state to enter after the loading frame (e.g. Playing).
    /// @param message      Text shown on the loading screen.
    /// @param tip          Optional hint / tip text.
    void BeginLoading(GameState targetState,
                      const std::string& message = "Loading...",
                      const std::string& tip = "");

    /// The state that Loading will transition to when the loading frame completes.
    GameState GetLoadingTarget() const { return loadingTarget; }

    /// How many frames the Loading state has been active (used by main loop).
    int  GetLoadingFrameCount() const { return loadingFrameCount; }
    void TickLoadingFrame()           { ++loadingFrameCount; }

  private:
    /// Detect local IP addresses (cached after first call)
    void RefreshLocalIPs();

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

    // Network multiplayer data
    NetworkRole networkRole = NetworkRole::None;
    char portBuffer[8] = "12345";
    char ipBuffer[64] = {};
    int hostPort = 12345;
    std::string hostIP;

    // Local IP detection (cached)
    std::vector<std::string> localIPs;
    bool localIPsDetected = false;

    // WaitingRoom ready states
    bool localReady = false;
    bool remoteReady = false;
    std::string remotePlayerName;

    // Loading screen state
    GameState loadingTarget = GameState::Playing;
    int       loadingFrameCount = 0;
  };

} // namespace NCL::CSC8503
