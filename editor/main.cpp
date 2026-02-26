#include "GameTimer.h"
#include "editor.hpp"

#include "components.hpp"

int main() {
  constexpr const char* const WINDOW_TITLE = "CSC8508 Team 4 Editor (FLOAT)";
  constexpr int WINDOW_WIDTH = 1920;
  constexpr int WINDOW_HEIGHT = 1080;

#ifdef _WIN32
  NCL::Window* window = NCL::Window::CreateGameWindow(NCL::WindowInitialisation{
      .width = WINDOW_WIDTH,
      .height = WINDOW_HEIGHT,
      .windowTitle = WINDOW_TITLE,
  });
#endif

  NCL::Scene scene{};

  NCL::Rendering::RendererResourceInfo rendererInfo{

  };

  NCL::Rendering::Renderer renderer{*window, scene, rendererInfo};

  auto cubeMesh = renderer.LoadMesh("cube.msh");
  auto sphereMesh = renderer.LoadMesh("sphere.msh");

  auto cesiumMan = renderer.LoadGltf("CesiumMan/CesiumMan.gltf");

  renderer.setCubeMesh(cubeMesh).setSphereMesh(sphereMesh);

  {
    auto floor = scene.createEntity("Floor");
    auto& floorTransform = floor.addComponent<components::Transform>();
    floorTransform.getLocalMut()
        .SetPosition({0, -20, 0})
        .SetScale({100, 1, 100});
    floor.addComponent<components::Mesh>(cubeMesh);
    floor.addComponent<components::Color>(
        NCL::Maths::Vector4{0.2f, 0.5f, 0.2f, 1.f});

    auto cube1 = scene.createEntity("Cube 1");
    auto& cube1Transform = cube1.addComponent<components::Transform>();
    cube1Transform.getLocalMut()
        .SetPosition({0, -5, 50})
        .SetScale({20.f, 20.f, 20.f});
    cube1.addComponent<components::PointLight>(components::PointLight{
        .color = {1.f, 1.0f, 1.0f},
        .intensity = 1.f,
        .radius = 30.f,
    });

    auto cesiumManEntity = scene.createEntity("Cesium Man");
    scene.addGltfScene(cesiumMan, cesiumManEntity);
  }

  Editor::initMeta();
  Editor editor(renderer, scene);

  while (window->UpdateWindow()) {
    float dt = window->GetTimer().GetTimeDeltaSeconds();
    renderer.BeginFrame();

    editor.onUpdate(dt);

    renderer.Render();
  }

  return 0;
}
