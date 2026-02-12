#include "Window.h"

#include "NetworkBase.h"
#include "GameServer.h"
#include "GameClient.h"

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
#include "PhysicsSystem.h"
#include "TutorialGame.h"
#include "scene.hpp"

using namespace NCL;

#ifdef _PS5
using namespace PS5;
#endif

class TestPacketReceiver : public PacketReceiver {
public:
	TestPacketReceiver(std::string name) {
		this->name = name;
	}

	void ReceivePacket(int type, GamePacket* payload, int source) {
          if (type == String_Message) {
            StringPacket* realPacket = (StringPacket*) payload;

			std::string msg = realPacket->GetStringFromData();

			std::cout << name << " - received message: " << msg << std::endl;
		  }
	}

protected:
	std::string name;
};

GameServer SetUpServer(TestPacketReceiver* serverReceiver) { 
	//NetworkBase::Initialise();

	int port = NetworkBase::GetDefaultPort();

	GameServer server = GameServer(port, 2);
    server.RegisterPacketHandler(String_Message, serverReceiver);

	return server;
}

GameClient SetUpClient(TestPacketReceiver* clientReceiver) { 
	//NetworkBase::Initialise();

	int port = NetworkBase::GetDefaultPort();

	GameClient client = GameClient();
    client.RegisterPacketHandler(String_Message, clientReceiver);

    bool canConnect = client.Connect(127, 0, 0, 1, port);

	return client;
}

void TestSetUpNetworking() { 
    NetworkBase::Initialise();
    
    TestPacketReceiver serverReceiver("Server");
    TestPacketReceiver clientReceiver("Client");

    GameServer server = SetUpServer(&serverReceiver);
    GameClient client = SetUpClient(&clientReceiver);

    for (int i = 0; i < 100; ++i) {
        StringPacket serverMsg("Server says hello!" + std::to_string(i));
        server.SendGlobalPacket(serverMsg);

        StringPacket clientMsg("Client says hello! " + std::to_string(i));
        client.SendPacket(clientMsg);

        server.UpdateServer();
        client.UpdateClient();

        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    NetworkBase::Destroy();
}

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

    StringPacket clientMsg("Client says hello! " + std::to_string(i));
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

  TutorialGame g(scene, rendererInterface, physics);

  TestSetUpNetworking();

  /*while (window->UpdateWindow()) {
    float dt = window->GetTimer().GetTimeDeltaSeconds();
    renderer.BeginFrame();
    g.UpdateGame(dt);
    renderer.Render();
    Debug::UpdateRenderables(dt);
  }*/

  return 0;
}
