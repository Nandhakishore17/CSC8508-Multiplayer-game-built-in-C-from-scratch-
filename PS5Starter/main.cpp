#include "Window.h"

#include "GameClient.h"
#include <iostream>
#include <thread>

#ifdef _PS5
#include "AGCRenderer.h"
#include "PS5Window.h"
#include <ps5-logger.hpp>

size_t sceUserMainThreadStackSize = 2 * 1024 * 1024;
size_t sceLibcStdThreadStackSize = 2 * 1024 * 1024;
extern const char sceUserMainThreadName[] = "TeamProjectGameMain";
int sceUserMainThreadPriority = SCE_KERNEL_PRIO_FIFO_DEFAULT;
size_t sceLibcHeapSize = 128 * 1024 * 1024;
#endif

#ifndef _PS5
#include "../OpenGLRendering/OGLRenderer.h"
#include <Win32Window.h>
#endif

#include "GameTechRendererInterface.h"
#include "LobbySession.h"
#include "MainMenu.h"
#include "NetworkSync.h"
#include "PhysicsSetup.h"
#include "TestGame.h"
#include "TutorialGame.h"
#include "ZetaGame.h"
#include "scene.hpp"

#include "Debug.h"
#include "components/camera.hpp"
#include <memory>
#include <ncl-logger.hpp>

#include "fmod.hpp"

#include "AudioManager.h"

#include "Assets.h"

using namespace NCL;
using namespace CSC8503;

#ifdef _PS5
using namespace PS5;
#endif

int main() {
#ifdef _PS5
  int res;
  auto libcHandle = sceKernelLoadStartModule(PRX_DIR "/sce/libc.prx", 0,
                                             nullptr, 0, nullptr, &res);
  auto libfmodHandle = sceKernelLoadStartModule(PRX_DIR "/fmod/libfmod.prx", 0,
                                                nullptr, 0, nullptr, &res);
  auto libfmodStudioHandle = sceKernelLoadStartModule(
      PRX_DIR "/fmod/libfmodstudio.prx", 0, nullptr, 0, nullptr, &res);
#endif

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
  JPH::TempAllocatorImpl tempAllocator{10 * 1024 * 1024};

  unsigned hw = std::thread::hardware_concurrency();

  int workerCount = (hw <= 1) ? 0 : static_cast<int>(hw - 1);

  JPH::JobSystemThreadPool jobSystem{JPH::cMaxPhysicsJobs,
                                     JPH::cMaxPhysicsBarriers, workerCount};

  AudioManager::Instance().Initialise();

  FMOD::System* audioSystem = AudioManager::Instance().GetAudioSystem();

  FMOD::Channel* channel;

  NetworkBase::Initialise();

  NCL::Scene scene{};

  scene.enablePhysicsCleanup(joltPhysics->GetBodyInterface());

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
  Renderer renderer{window, scene, rendererInfo};

#endif

  GameTechRendererInterface& rendererInterface = renderer;

  MainMenu menu;

  std::unique_ptr<LobbySession> lobbySession = nullptr;
  std::unique_ptr<TutorialGame> game = nullptr;
  std::unique_ptr<TestGame> testGame = nullptr;
  std::unique_ptr<ZetaGame> zetaGame = nullptr;

  bool lastLocalReady = true;

  FMOD::Sound* sound;
  audioSystem->createSound((Assets::SOUNDSDIR + "menu_music.wav").c_str(),
                           FMOD_LOOP_NORMAL, nullptr, &sound);
  audioSystem->playSound(sound, nullptr, false, &channel);
  while (window.UpdateWindow()) {
    float dt = window.GetTimer().GetTimeDeltaSeconds();
    renderer.BeginFrame();

    auto state = menu.GetState();

    if (menu.ShouldExit()) {
      break;
    }

    bool escapePressed = Window::GetKeyboard()->KeyPressed(KeyCodes::ESCAPE);

#ifdef _PS5
    {
      auto win = static_cast<NCL::PS5::PS5Window*>(NCL::Window::GetWindow());
      static bool s_optionsWasDown = false;
      if (win && win->GetController()) {
        ScePadData padData;
        int ret =
            scePadReadState(win->GetController()->GetPadHandle(), &padData);
#ifdef SCE_OK
        if (ret == SCE_OK && padData.connected) {
#else
        if (ret == 0 && padData.connected) {
#endif
          bool optionsDown = false;
#ifdef SCE_PAD_BUTTON_OPTIONS
          optionsDown = (padData.buttons & SCE_PAD_BUTTON_OPTIONS) != 0;
#elif defined(SCE_PAD_BUTTON_START)
          optionsDown = (padData.buttons & SCE_PAD_BUTTON_START) != 0;
#else
        optionsDown = (padData.buttons & SCE_PAD_BUTTON_CIRCLE) != 0;
#endif
          bool optionsPressed = optionsDown && !s_optionsWasDown;
          s_optionsWasDown = optionsDown;
          escapePressed = escapePressed || optionsPressed;
        } else {
          s_optionsWasDown = false;
        }
      }
    }
#endif

    if (escapePressed) {
      switch (state) {
      case GameState::Playing:
        menu.TogglePause(GameState::Playing);
        break;
      case GameState::Paused:
        menu.TogglePause(GameState::Paused);
        break;
      case GameState::TestLevelSelect:
        menu.ReturnToMainMenu();
        break;
      case GameState::ModeSelect:
        menu.ReturnToMainMenu();
        break;
      case GameState::MultiplayerLobby:
        menu.ReturnToMainMenu();
        break;
      case GameState::TypeName:
        menu.ReturnToMainMenu();
        break;
      case GameState::SelectCharacter:
        menu.ReturnToMainMenu();
        break;
      case GameState::WaitingRoom:
        menu.ReturnToMainMenu();
        break;
      default: // TestMode, GraphicsDesign, CharacterDesign, TestLevel1,
        // TestLevel2, testLevel3
        menu.TogglePause(state);
        break;
      }
    }

    // Background input device detection (hot-switching)
    menu.DetectInputDevice();
    if (Window::GetKeyboard()->KeyPressed(KeyCodes::M)) {
      AudioManager::Instance().ToggleMute();
    }

    // Re-read state after potential toggle
    state = menu.GetState();
    if (state == GameState::Playing || state == GameState::GraphicDesign ||
        state == GameState::CharacterDesign || state == GameState::TestLevel1 ||
        state == GameState::TestLevel2 || state == GameState::TestLevel3) {
      channel->setPaused(true);
    } else {
      channel->setPaused(false);
    }

    if (state == GameState::Playing || state == GameState::GraphicDesign ||
        state == GameState::CharacterDesign || state == GameState::TestLevel1 ||
        state == GameState::TestLevel2 || state == GameState::TestLevel3) {
      channel->setPaused(true);
    } else {
      channel->setPaused(false);
    }

    if (state == GameState::MainMenu) {
      // Destroy game instances when returning to menu
      game.reset();
      testGame.reset();
      zetaGame.reset();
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
      if (!lobbySession) {
        bool isHost = (menu.GetNetworkRole() == NetworkRole::Host);
        lastLocalReady = false;
        const int lobbyPort = menu.GetHostPort() + 1;
        lobbySession =
            std::make_unique<LobbySession>(isHost, lobbyPort, menu.GetHostIP());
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

        if (menu.GetNetworkRole() == NetworkRole::Host && menu.IsLocalReady() &&
            lobbySession->RemoteIsReady()) {
          lobbySession->SendStart();
          lobbySession->Update();
        }

        if (lobbySession->WantsToStart() ||
            (menu.GetNetworkRole() == NetworkRole::Host &&
             menu.IsLocalReady() && lobbySession->RemoteIsReady())) {
          lobbySession.reset();
          menu.SetToPlay();
        }
      } else {
        menu.UpdateWaitingRoom(dt);
      }
    } else if (state == GameState::Loading) {
      game.reset();
      testGame.reset();
      zetaGame.reset();
      menu.UpdateLoading(dt);
    } else if (state == GameState::Paused) {
      menu.UpdatePauseMenu(dt);

      if (zetaGame && menu.IsPaused() &&
          zetaGame->IsNetworkValid()) { // needs to keep updating per tech reqs
        if (zetaGame->HasServerShutdown()) {
          zetaGame.reset();
          menu.ReturnToMainMenu();
        } else {
          zetaGame->UpdateGame(dt);
          zetaGame->ReturnNotifications(menu.ReferenceGlobalNotifications());
        }
      }
    } else if (state == GameState::TestMode ||
               state == GameState::GraphicDesign) {
      if (!zetaGame) {
        game.reset();
        testGame.reset();
        zetaGame = std::make_unique<ZetaGame>(scene, rendererInterface,
                                              *joltPhysics, menu);
      }
      zetaGame->UpdateGame(dt);

    } else if (state == GameState::Playing) {
      if (!testGame) {
        lobbySession.reset();
        game.reset();
        zetaGame.reset();
        testGame =
            std::make_unique<TestGame>(scene, rendererInterface, *joltPhysics,
                                       tempAllocator, jobSystem, menu);

        if (!testGame->IsNetworkValid()) {
          testGame.reset();
          menu.ReturnToMainMenu();
        }
      }
      if (testGame) {
        if (testGame->HasServerShutdown()) {
          testGame->ReturnNotifications(menu.ReferenceGlobalNotifications());
          menu.AddNotification({"Server has closed down.", 5.0f,
                                ImVec4(1.0f, 0.3f, 0.3f, 1.0f)});
          testGame.reset();
          menu.ReturnToMainMenu();

        } else {
          testGame->UpdateGame(dt);
          testGame->ReturnNotifications(menu.ReferenceGlobalNotifications());

          GameState next = testGame->GetNextStateRequest();
          if (next != GameState::Playing) {
            testGame.reset();
            menu.SetState(next);
          }
        }
      }
    } else if (state == GameState::TestLevel1 ||
               state == GameState::TestLevel2 ||
               state == GameState::TestLevel3) {
      if (!testGame) {
        game.reset();
        zetaGame.reset();
        testGame =
            std::make_unique<TestGame>(scene, rendererInterface, *joltPhysics,
                                       tempAllocator, jobSystem, menu, state);
      }
      testGame->UpdateGame(dt);
    } else {
      if (!game) {
        testGame.reset();
        zetaGame.reset();
        game = std::make_unique<TutorialGame>(scene, rendererInterface,
                                              *joltPhysics);
      }
      game->UpdateGame(dt);
    }

    menu.RenderNotifications(dt);
    renderer.Render();
    Debug::UpdateRenderables(dt);
  }
  NetworkBase::Destroy();

  delete Factory::sInstance;
  Factory::sInstance = nullptr;

#ifdef _PS5
  sceKernelStopUnloadModule(libfmodStudioHandle, 0, nullptr, 0, nullptr,
                            nullptr);
  sceKernelStopUnloadModule(libfmodHandle, 0, nullptr, 0, nullptr, nullptr);
  sceKernelStopUnloadModule(libcHandle, 0, nullptr, 0, nullptr, nullptr);
#endif

  NCL_DEBUG("Shutting Down");

  AudioManager::Instance().Shutdown();

  return 0;
}
