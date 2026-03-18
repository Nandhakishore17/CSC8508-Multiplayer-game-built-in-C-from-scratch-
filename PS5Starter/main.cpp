#include "Window.h"

#include "GameClient.h"
#include "PhysicsSetup.h"
#include <iostream>

#ifdef _PS5
#include "AGCRenderer.h"
#include "PS5Window.h"
#include <ps5-logger.hpp>

size_t sceUserMainThreadStackSize = 2 * 1024 * 1024;
extern const char sceUserMainThreadName[] = "TeamProjectGameMain";
int sceUserMainThreadPriority = SCE_KERNEL_PRIO_FIFO_DEFAULT;
size_t sceLibcHeapSize = 256 * 1024 * 1024;
#endif

#ifndef _PS5
#include <Win32Window.h>
#include "../OpenGLRendering/OGLRenderer.h"
#endif

#include "GameTechRendererInterface.h"
#include "GameWorld.h"
#include "MainMenu.h"
#include "LoadingScreen.h"
#include "ScoreHUD.h"
#include "PhysicsSetup.h"
#include "PhysicsSystem.h"
#include "TestGame.h"
#include "TutorialGame.h"
#include "ZetaGame.h"
#include "scene.hpp"

#include "components/camera.hpp"
#include <memory>
#include <ncl-logger.hpp>

using namespace NCL;

#ifdef _PS5
using namespace PS5;
#endif

int main() {
  // TODO: Remove "FLOAT" in release, it only makes it play nice with my window
  // manager
  constexpr const char* const WINDOW_TITLE = "CSC8508 Team 4 (FLOAT)";
  constexpr int WINDOW_WIDTH = 1920;
  constexpr int WINDOW_HEIGHT = 1080;

#ifdef _WIN32
  Window& window = *Window::CreateGameWindow(WindowInitialisation{
      .width = WINDOW_WIDTH,
      .height = WINDOW_HEIGHT,
      .windowTitle = WINDOW_TITLE,
  });
#endif

  // Jolt Physics (used by all game modes)
  NCL::Physics::InitializeJolt();
  NCL::Physics::BPLayerInterfaceImpl bpLayerInterface;
  NCL::Physics::ObjectVsBroadPhaseLayerFilterImpl objVsBpFilter;
  NCL::Physics::ObjectLayerPairFilterImpl objVsObjFilter;
  JPH::PhysicsSystem* joltPhysics = NCL::Physics::CreatePhysicsSystem(
      {}, bpLayerInterface, objVsBpFilter, objVsObjFilter);

  NCL::Scene scene{};

  NCL::Rendering::RendererResourceInfo rendererInfo{

  };

#ifdef _PS5
  PS5_TRACE("Creating PS5 Window");
  PS5Window window{WINDOW_TITLE, WINDOW_WIDTH, WINDOW_HEIGHT};
  PS5_TRACE("Creating AGC Renderer");

  AGCRenderer renderer{window, scene};

  PS5_TRACE("Mapping controller inputs");
  PS5Controller* c = window.GetController();

  c->MapAxis(0, "LeftX");
  c->MapAxis(1, "LeftY");

  c->MapAxis(2, "RightX");
  c->MapAxis(3, "RightY");

  c->MapAxis(4, "DX");
  c->MapAxis(5, "DY");

  c->MapButton(0, "Triangle");
  c->MapButton(1, "Circle");
  c->MapButton(2, "Cross");
  c->MapButton(3, "Square");

  // These are the axis/button aliases the inbuilt camera class reads from:
  c->MapAxis(0, "XLook");
  c->MapAxis(1, "YLook");

  c->MapAxis(2, "Sidestep");
  c->MapAxis(3, "Forward");

  c->MapButton(0, "Up");
  c->MapButton(2, "Down");
#else
  NCL::Rendering::Renderer renderer{window, scene, rendererInfo};
#endif

  GameTechRendererInterface& rendererInterface = renderer;

  MainMenu menu;
  std::unique_ptr<TutorialGame> game = nullptr;
  std::unique_ptr<TestGame> testGame = nullptr;
  std::unique_ptr<ZetaGame> zetaGame = nullptr;

  bool lastLocalReady = false;

  const auto CharacterToString = [](CharacterChoice choice) -> const char* {
    switch (choice) {
      case CharacterChoice::Zeta:
        return "Zeta";
      case CharacterChoice::Theta:
        return "Theta";
      default:
        return "Test";
    }
  };

  const auto ResolvePlayerName = [&menu]() -> std::string {
    const std::string& name = menu.GetPlayerName();
    return name.empty() ? "Player" : name;
  };

  while (window.UpdateWindow()) {
    float dt = window.GetTimer().GetTimeDeltaSeconds();
    renderer.BeginFrame();

    auto state = menu.GetState();

    if (menu.ShouldExit()) {
      break;
    }

    // ESC behavior: open/close pause UI in gameplay, back to main menu in flow screens
    if (Window::GetKeyboard()->KeyPressed(KeyCodes::ESCAPE)) {
      switch (state) {
        case GameState::Playing:
          menu.TogglePause(GameState::Playing);
          if (menu.GetGameMode() == GameMode::Singleplayer) {
            ScoreHUD::Pause();
          }
          break;
        case GameState::Paused:
          menu.TogglePause(GameState::Paused);
          ScoreHUD::Resume();
          break;
        case GameState::TestMode:
        case GameState::GraphicDesign:
        case GameState::CharacterDesign:
        case GameState::TestLevel1:
        case GameState::TestLevel2:
        case GameState::TestLevel3:
          menu.TogglePause(state);
          ScoreHUD::Pause();
          break;
        case GameState::TestLevelSelect:
        case GameState::ModeSelect:
        case GameState::MultiplayerLobby:
        case GameState::TypeName:
        case GameState::SelectCharacter:
        case GameState::WaitingRoom:
          menu.ReturnToMainMenu();
          break;
        case GameState::Loading:
          LoadingScreen::Hide();
          menu.ReturnToMainMenu();
          break;
        default:
          break;
      }
    }

    // Background input device detection (hot-switching)
    menu.DetectInputDevice();

    // Re-read state after potential toggle
    state = menu.GetState();

    if (state == GameState::MainMenu) {
      // Destroy game instances when returning to menu
      game.reset();
      testGame.reset();
      zetaGame.reset();
      ScoreHUD::Reset();
      menu.Update(dt);
    } else if (state == GameState::TestLevelSelect) {
      // Show level selection UI
      game.reset();
      testGame.reset();
      zetaGame.reset();
      menu.UpdateLevelSelect(dt);
    } else if (state == GameState::ModeSelect) {
      game.reset();
      testGame.reset();
      zetaGame.reset();
      menu.UpdateModeSelect(dt);
    } else if (state == GameState::MultiplayerLobby) {
      game.reset();
      testGame.reset();
      zetaGame.reset();
      menu.UpdateMultiplayerLobby(dt);
    } else if (state == GameState::TypeName) {
      menu.UpdateTypeName(dt);
    } else if (state == GameState::SelectCharacter) {
      menu.UpdateSelectCharacter(dt);
    } else if (state == GameState::WaitingRoom) {
      menu.UpdateWaitingRoom(dt);
/*
        if (!lobbySession) {
            bool isHost = (menu.GetNetworkRole() == NetworkRole::Host);
            lastLocalReady = false;
            const int lobbyPort = menu.GetHostPort() + 1;
            lobbySession = std::make_unique<LobbySession>(isHost, lobbyPort, menu.GetHostIP());
            lobbySession->SendName(menu.GetPlayerName());
        }

        if (lobbySession) {
            lobbySession->Update();

            menu.SetRemoteReady(lobbySession->RemoteIsReady());
            menu.SetRemoteName(lobbySession->GetRemoteName());

            if (menu.IsLocalReady() != lastLocalReady) {
                lastLocalReady = menu.IsLocalReady();
                lobbySession->SendReady(lastLocalReady);
            }

            menu.UpdateWaitingRoom(dt);

            if (menu.GetNetworkRole() == NetworkRole::Host
                && menu.IsLocalReady()
                && lobbySession->RemoteIsReady()) {
                lobbySession->SendStart();
                lobbySession->Update();
            }

            if (lobbySession->WantsToStart()
                || (menu.GetNetworkRole() == NetworkRole::Host
                    && menu.IsLocalReady()
                    && lobbySession->RemoteIsReady())) {
                lobbySession.reset();
                menu.BeginLoading(GameState::Playing, "Entering Game...",
                                  "Both players connected!");
            }
        } else {
            menu.UpdateWaitingRoom(dt);
        }
*/
    } else if (state == GameState::Loading) {
      // Render the animated loading overlay
      LoadingScreen::Render(dt);
      menu.TickLoadingFrame();

      // After at least one visible frame, transition to the real target state
      if (menu.GetLoadingFrameCount() > 1) {
        LoadingScreen::Hide();
        // Transition to the target state set by BeginLoading()
        menu.SetToPlay();  // currently always Playing
      }
    } else if (state == GameState::Paused) {
      // Game is paused: render the scene but don't update game logic
      // Multiplayer timer keeps ticking (ScoreHUD::Update respects paused flag)
      ScoreHUD::Update(dt);
      menu.UpdatePauseMenu(dt);
    } else if (state == GameState::TestMode || state == GameState::GraphicDesign) {
      if (!testGame) {
        game.reset();
        zetaGame.reset();
        testGame =
            std::make_unique<TestGame>(scene, rendererInterface, *joltPhysics, state);
        ScoreHUD::SetPlayerInfo(ResolvePlayerName(),
                                CharacterToString(menu.GetCharacterChoice()));
      }
      testGame->UpdateGame(dt);
      ScoreHUD::Render();
    } else if (state == GameState::CharacterDesign) {
      if (!zetaGame) {
        game.reset();
        testGame.reset();
        zetaGame =
            std::make_unique<ZetaGame>(scene, rendererInterface, *joltPhysics);
      }
      zetaGame->UpdateGame(dt);
    } else if (state == GameState::TestLevel1 || state == GameState::TestLevel2 ||
               state == GameState::TestLevel3) {
      // TODO: create dedicated game instances per level
      if (!testGame) {
        game.reset();
        zetaGame.reset();
        testGame =
            std::make_unique<TestGame>(scene, rendererInterface, *joltPhysics, state);
        ScoreHUD::SetPlayerInfo(ResolvePlayerName(),
                                CharacterToString(menu.GetCharacterChoice()));
      }
      testGame->UpdateGame(dt);
      ScoreHUD::Render();
    } else {
      if (!game) {
        testGame.reset();
        zetaGame.reset();
        game = std::make_unique<TutorialGame>(scene, rendererInterface,
                                              *joltPhysics);
        ScoreHUD::Reset();
        ScoreHUD::BeginLevel("Start Game");
        ScoreHUD::SetPlayerInfo(ResolvePlayerName(),
                                CharacterToString(menu.GetCharacterChoice()));
      }
      game->UpdateGame(dt);
      ScoreHUD::Update(dt);
      ScoreHUD::Render();
    }

    renderer.Render();
    Debug::UpdateRenderables(dt);
  }

  NCL_DEBUG("Shutting Down");

  return 0;
}
