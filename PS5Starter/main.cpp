#include "Window.h"

#include "GameClient.h"
#include <iostream>
#include "PhysicsSetup.h"

#ifdef _PS5
#include "GameTechAGCRenderer.h"
#include "PS5Window.h"

size_t sceUserMainThreadStackSize = 2 * 1024 * 1024;
extern const char sceUserMainThreadName[] = "TeamProjectGameMain";
int sceUserMainThreadPriority = SCE_KERNEL_PRIO_FIFO_DEFAULT;
size_t sceLibcHeapSize = 256 * 1024 * 1024;

#elif defined(USEVULKAN)
#include "GameTechVulkanRenderer.h"
#else
#include "OGLRenderer.h"
#endif

#ifndef _PS5
#include <Win32Window.h>
#endif

#include "GameTechRendererInterface.h"
#include "GameWorld.h"
#include "MainMenu.h"
#include "TestGame.h"
#include "TutorialGame.h"
#include "scene.hpp"
#include "NetworkSync.h"

#include "components/camera.hpp"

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
  Window* window = Window::CreateGameWindow(WindowInitialisation{
      .width = WINDOW_WIDTH,
      .height = WINDOW_HEIGHT,
      .windowTitle = WINDOW_TITLE,
  });
#endif

  GameWorld world{};

  NCL::Physics::InitializeJolt();
  NCL::Physics::BPLayerInterfaceImpl bpLayerInterface;
  NCL::Physics::ObjectVsBroadPhaseLayerFilterImpl objVsBpFilter;
  NCL::Physics::ObjectLayerPairFilterImpl objVsObjFilter;
  JPH::PhysicsSystem* physics = NCL::Physics::CreatePhysicsSystem(
      {}, bpLayerInterface, objVsBpFilter, objVsObjFilter);

  NCL::Scene scene{};

  NCL::Rendering::RendererResourceInfo rendererInfo{

  };
  NetworkBase::Initialise();

  NetCodeSession netcode(scene, false, false);

#ifdef USEVULKAN
  GameTechVulkanRenderer renderer{world};
#elif defined(_PS5)
  std::unique_ptr<GameTechAGCRenderer> renderer =
      std::make_unique<GameTechAGCRenderer>(*world);

  std::unique_ptr<PS5Window> window =
      std::make_unique<PS5Window>("Hello!", 1920, 1080);

  PS5Controller* c = window->GetController();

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
  Renderer renderer{*window, scene, rendererInfo};
#endif

  GameTechRendererInterface& rendererInterface = renderer;

  MainMenu menu;
  std::unique_ptr<TutorialGame> game = nullptr;
  std::unique_ptr<TestGame> testGame = nullptr;

  while (window->UpdateWindow()) {
    float dt = window->GetTimer().GetTimeDeltaSeconds();
    renderer.BeginFrame();

    auto state = menu.GetState();

    if (menu.ShouldExit()) {
      break;
    }

    // ESC toggles pause when in gameplay
    if (Window::GetKeyboard()->KeyPressed(KeyCodes::ESCAPE)) {
      if (state == GameState::TestMode) {
        menu.TogglePause(GameState::TestMode);
      } else if (state == GameState::Playing) {
        menu.TogglePause(GameState::Playing);
      } else if (state == GameState::Paused) {
        menu.TogglePause(GameState::Paused);
      }
    }

    // Re-read state after potential toggle
    state = menu.GetState();

    if (state == GameState::MainMenu) {
      // Destroy game instances when returning to menu
      game.reset();
      testGame.reset();
      menu.Update(dt);
    } else if (state == GameState::Paused) {
      // Game is paused: render the scene but don't update game logic
      menu.UpdatePauseMenu(dt);
    } else if (state == GameState::TestMode) {
      if (!testGame) {
        game.reset();
        testGame =
            std::make_unique<TestGame>(scene, rendererInterface, *physics, netcode);
      }
      testGame->UpdateGame(dt);
    } else {
      if (!game) {
        testGame.reset();
        game =
            std::make_unique<TutorialGame>(scene, rendererInterface, *physics);
      }
      game->UpdateGame(dt);
    }

    renderer.Render();
    Debug::UpdateRenderables(dt);
  }

  return 0;
}
