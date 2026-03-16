#include "GameTimer.h"
#include "editor.hpp"

#include "MeshAnimation.h"
#include "MeshMaterial.h"
#include "MshLoader.h"

#include "components.hpp"

int main() {
  constexpr const char *const WINDOW_TITLE = "CSC8508 Team 4 Editor (FLOAT)";
  constexpr int WINDOW_WIDTH = 1920;
  constexpr int WINDOW_HEIGHT = 1080;

#ifdef _WIN32
  NCL::Window *window = NCL::Window::CreateGameWindow(NCL::WindowInitialisation{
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

  NCL::Rendering::MeshData roleT{};
  NCL::Rendering::MshLoader::LoadMesh("Role_T.msh", roleT);
  NCL::Rendering::MeshAnimation roleTAnimData("Role_T.anm");
  NCL::Rendering::MeshMaterial roleTMatData("Role_T.mat");

  auto roleTMsh = renderer.LoadMeshes({roleT})[0];
  auto roleTAnim = renderer.LoadAnimation(roleT, roleTAnimData);
  auto roleTMat = renderer.LoadMaterial(roleTMatData);

  renderer.setCubeMesh(cubeMesh).setSphereMesh(sphereMesh);

  {
    auto floor = scene.createEntity("Floor");
    auto &floorTransform = floor.addComponent<components::Transform>()
                               .getLocalMut()
                               .SetPosition({0, -5, 0})
                               .SetScale({100, 1, 100});
    floor.addComponent<components::Mesh>(cubeMesh);
    floor.addComponent<components::Color>(
        NCL::Maths::Vector4{0.2f, 0.5f, 0.2f, 1.f});

    auto pointLight = scene.createEntity("Point Light");
    auto &pointLightTransform = pointLight.addComponent<components::Transform>()
                                    .getLocalMut()
                                    .SetPosition({0, 10, 0});
    pointLight.addComponent<components::PointLight>(components::PointLight{
        .color = {1.f, 1.0f, 1.0f},
        .intensity = 5.f,
        .radius = 20.f,
    });

    auto cube = scene.createEntity("Cube");
    cube.addComponent<components::Transform>().getLocalMut().SetPosition(
        {0, 0, 0});
    cube.addComponent<components::Mesh>(cubeMesh);

    auto roleTEntity = scene.createEntity("Role_T");
    roleTEntity.addComponent<components::Transform>().getLocalMut().SetPosition(
        {0, 0, 0});
    roleTEntity.addComponent<components::Mesh>(roleTMsh);
    roleTEntity.addComponent<components::Animation>(roleTAnim);
    roleTEntity.addComponent<components::Material>(roleTMat);

    auto cesiumManEntity = scene.createEntity("Cesium Man");
    cesiumManEntity.addComponent<components::Transform>()
        .getLocalMut()
        .SetPosition({20, 0, 0});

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
