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
#include "TutorialGame.h"
#include "scene.hpp"

#include <Jolt/Jolt.h>

#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyActivationListener.h>

#include "components/camera.hpp"

using namespace NCL;

#ifdef _PS5
using namespace PS5;
#endif

static void TraceImpl(const char* inFMT, ...) {
  // Format the message
  va_list list;
  va_start(list, inFMT);
  char buffer[1024];
  vsnprintf(buffer, sizeof(buffer), inFMT, list);
  va_end(list);

  // Print to the TTY
  cout << buffer << endl;
}

#ifdef JPH_ENABLE_ASSERTS

// Callback for asserts, connect this to your own assert handler if you have one
static bool AssertFailedImpl(const char* inExpression, const char* inMessage,
                             const char* inFile, uint inLine) {
  // Print to the TTY
  cout << inFile << ":" << inLine << ": (" << inExpression << ") "
       << (inMessage != nullptr ? inMessage : "") << endl;

  // Breakpoint
  return true;
};

#endif // JPH_ENABLE_ASSERTS

// Layer that objects can be in, determines which other objects it can collide
// with Typically you at least want to have 1 layer for moving bodies and 1
// layer for static bodies, but you can have more layers if you want. E.g. you
// could have a layer for high detail collision (which is not used by the
// physics simulation but only if you do collision testing).
namespace Layers {
  static constexpr ObjectLayer NON_MOVING = 0;
  static constexpr ObjectLayer MOVING = 1;
  static constexpr ObjectLayer NUM_LAYERS = 2;
}; // namespace Layers

/// Class that determines if two object layers can collide
class ObjectLayerPairFilterImpl : public ObjectLayerPairFilter {
public:
  virtual bool ShouldCollide(ObjectLayer inObject1,
                             ObjectLayer inObject2) const override {
    switch (inObject1) {
    case Layers::NON_MOVING:
      return inObject2 ==
             Layers::MOVING; // Non moving only collides with moving
    case Layers::MOVING:
      return true; // Moving collides with everything
    default:
      JPH_ASSERT(false);
      return false;
    }
  }
};

// Each broadphase layer results in a separate bounding volume tree in the broad
// phase. You at least want to have a layer for non-moving and moving objects to
// avoid having to update a tree full of static objects every frame. You can
// have a 1-on-1 mapping between object layers and broadphase layers (like in
// this case) but if you have many object layers you'll be creating many broad
// phase trees, which is not efficient. If you want to fine tune your broadphase
// layers define JPH_TRACK_BROADPHASE_STATS and look at the stats reported on
// the TTY.
namespace BroadPhaseLayers {
  static constexpr BroadPhaseLayer NON_MOVING(0);
  static constexpr BroadPhaseLayer MOVING(1);
  static constexpr uint NUM_LAYERS(2);
}; // namespace BroadPhaseLayers

// BroadPhaseLayerInterface implementation
// This defines a mapping between object and broadphase layers.
class BPLayerInterfaceImpl final : public BroadPhaseLayerInterface {
public:
  BPLayerInterfaceImpl() {
    // Create a mapping table from object to broad phase layer
    mObjectToBroadPhase[Layers::NON_MOVING] = BroadPhaseLayers::NON_MOVING;
    mObjectToBroadPhase[Layers::MOVING] = BroadPhaseLayers::MOVING;
  }

  virtual uint GetNumBroadPhaseLayers() const override {
    return BroadPhaseLayers::NUM_LAYERS;
  }

  virtual BroadPhaseLayer
  GetBroadPhaseLayer(ObjectLayer inLayer) const override {
    JPH_ASSERT(inLayer < Layers::NUM_LAYERS);
    return mObjectToBroadPhase[inLayer];
  }

#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
  virtual const char*
  GetBroadPhaseLayerName(BroadPhaseLayer inLayer) const override {
    switch ((BroadPhaseLayer::Type)inLayer) {
    case (BroadPhaseLayer::Type)BroadPhaseLayers::NON_MOVING:
      return "NON_MOVING";
    case (BroadPhaseLayer::Type)BroadPhaseLayers::MOVING:
      return "MOVING";
    default:
      JPH_ASSERT(false);
      return "INVALID";
    }
  }
#endif // JPH_EXTERNAL_PROFILE || JPH_PROFILE_ENABLED

private:
  BroadPhaseLayer mObjectToBroadPhase[Layers::NUM_LAYERS];
};

/// Class that determines if an object layer can collide with a broadphase layer
class ObjectVsBroadPhaseLayerFilterImpl : public ObjectVsBroadPhaseLayerFilter {
public:
  virtual bool ShouldCollide(ObjectLayer inLayer1,
                             BroadPhaseLayer inLayer2) const override {
    switch (inLayer1) {
    case Layers::NON_MOVING:
      return inLayer2 == BroadPhaseLayers::MOVING;
    case Layers::MOVING:
      return true;
    default:
      JPH_ASSERT(false);
      return false;
    }
  }
};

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

  RegisterDefaultAllocator();

  Trace = TraceImpl;
  JPH_IF_ENABLE_ASSERTS(AssertFailed = AssertFailedImpl;)

  Factory::sInstance = new Factory();

  RegisterTypes();

  const uint cMaxBodies = 1024;

  const uint cNumBodyMutexes = 0;

  const uint cMaxBodyPairs = 1024;

  const uint cMaxContactConstraints = 1024;

  BPLayerInterfaceImpl broad_phase_layer_interface;

  ObjectVsBroadPhaseLayerFilterImpl object_vs_broadphase_layer_filter;

  ObjectLayerPairFilterImpl object_vs_object_layer_filter;

  PhysicsSystem physics;

  physics.Init(cMaxBodies, cNumBodyMutexes, cMaxBodyPairs,
                      cMaxContactConstraints, broad_phase_layer_interface,
                      object_vs_broadphase_layer_filter,
                      object_vs_object_layer_filter);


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

  while (window->UpdateWindow()) {
    float dt = window->GetTimer().GetTimeDeltaSeconds();
    renderer.BeginFrame();
    g.UpdateGame(dt);
    renderer.Render();
    Debug::UpdateRenderables(dt);
  }

  return 0;
}
