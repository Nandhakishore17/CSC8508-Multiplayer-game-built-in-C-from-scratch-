#include "Window.h"

#include "GameClient.h"
#include "GameServer.h"
#include "NetworkBase.h"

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
#include "PhysicsSystem.h"
#include "PhysicsSetup.h"
#include "TestGame.h"
#include "TutorialGame.h"
#include "ZetaGame.h"
#include "scene.hpp"

#include "components/camera.hpp"

using namespace NCL;

#ifdef _PS5
using namespace PS5;
#endif

class TestPacketReceiver : public PacketReceiver {
public:
  TestPacketReceiver(std::string name) { this->name = name; }

  void ReceivePacket(int type, GamePacket* payload, int source) {
    if (type == String_Message) {
      StringPacket* realPacket = (StringPacket*)payload;

      std::string msg;

      std::cout << name << " received mssage: " << msg << std::endl;
    }
  }

protected:
  std::string name;
};

void TestNetworking() {
  NetworkBase::Initialise();

  TestPacketReceiver serverReceiver("Server");
  TestPacketReceiver clientReceiver("Client");

  int port = NetworkBase::GetDefaultPort();

  GameServer* server = new GameServer(port, 1);
  GameClient* client = new GameClient();

  server->RegisterPacketHandler(String_Message, &serverReceiver);
  client->RegisterPacketHandler(String_Message, &clientReceiver);

  bool canConnect = client->Connect(127, 0, 0, 1, port);

  for (int i = 0; i < 100; ++i) {
    StringPacket serverMsg("Server says hello!" + std::to_string(i));
    server->SendGlobalPacket(serverMsg);

    StringPacket clientMsg(
        StringPacket("Client says hello! " + std::to_string(i)));
    client->SendPacket(clientMsg);

    server->UpdateServer();
    client->UpdateClient();

    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  NetworkBase::Destroy();
}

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
  PhysicsSystem physics{world};

  // Jolt Physics (used by ZetaGame / Level 2)
  NCL::Physics::InitializeJolt();
  NCL::Physics::BPLayerInterfaceImpl bpLayerInterface;
  NCL::Physics::ObjectVsBroadPhaseLayerFilterImpl objVsBpFilter;
  NCL::Physics::ObjectLayerPairFilterImpl objVsObjFilter;
  JPH::PhysicsSystem* joltPhysics = NCL::Physics::CreatePhysicsSystem(
      {}, bpLayerInterface, objVsBpFilter, objVsObjFilter);

  NCL::Scene scene{};

  NCL::Rendering::RendererResourceInfo rendererInfo{

  };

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
  std::unique_ptr<ZetaGame> zetaGame = nullptr;

  while (window->UpdateWindow()) {
    float dt = window->GetTimer().GetTimeDeltaSeconds();
    renderer.BeginFrame();

    auto state = menu.GetState();

    if (menu.ShouldExit()) {
      break;
    }

    // ESC toggles pause when in gameplay
    if (Window::GetKeyboard()->KeyPressed(KeyCodes::ESCAPE)) {
      if (state == GameState::TestMode || state == GameState::TestLevel1 ||
          state == GameState::TestLevel2) {
        menu.TogglePause(state);
      } else if (state == GameState::Playing) {
        menu.TogglePause(GameState::Playing);
      } else if (state == GameState::Paused) {
        menu.TogglePause(GameState::Paused);
      } else if (state == GameState::TestLevelSelect) {
        menu.ReturnToMainMenu();
      }
    }

    // Re-read state after potential toggle
    state = menu.GetState();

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
    } else if (state == GameState::Paused) {
      // Game is paused: render the scene but don't update game logic
      menu.UpdatePauseMenu(dt);
    } else if (state == GameState::TestMode || state == GameState::TestLevel1) {
      if (!testGame) {
        game.reset();
        zetaGame.reset();
        testGame =
            std::make_unique<TestGame>(scene, rendererInterface, physics);
      }
      testGame->UpdateGame(dt);
    } else if (state == GameState::TestLevel2) {
      if (!zetaGame) {
        game.reset();
        testGame.reset();
        zetaGame =
            std::make_unique<ZetaGame>(scene, rendererInterface, *joltPhysics);
      }
      zetaGame->UpdateGame(dt);
    } else {
      if (!game) {
        testGame.reset();
        zetaGame.reset();
        game =
            std::make_unique<TutorialGame>(scene, rendererInterface, physics);
      }
      game->UpdateGame(dt);
    }

    renderer.Render();
    Debug::UpdateRenderables(dt);
  }

  return 0;
}
