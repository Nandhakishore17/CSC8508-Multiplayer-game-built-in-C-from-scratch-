#include "GameTimer.h"
#include "editor.hpp"

#include "MeshAnimation.h"
#include "MeshMaterial.h"
#include "MshLoader.h"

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
  using MD = NCL::Rendering::MeshData;
  using MM = NCL::Rendering::MeshMaterial;
#define S "Sanctum/inner_sanctum_max_"
  struct SanctumData {
    MD chair;
    MD straight;
    MD straightEndL;
    MD straightEndR;
    MD cornerInBoth;
    MD cornerInL;
    MD cornerInLOutR;
    MD cornerInLOutREnd;
    MD cornerInR;
    MD cornerInROutL;
    MD cornerInROutLEnd;
    MM chairMat{"Sanctum/InSanct_Max_Table_Big_Chair.mat"};
    MM wallMat{S "wall_straight_mid.mat"};
  } meshData;

  using ML = NCL::Rendering::MshLoader;

  ML::LoadMesh("Sanctum/InSanct_Max_Table_Big_Chair.msh", meshData.chair);
  ML::LoadMesh(S "wall_straight_mid.msh", meshData.straight);
  ML::LoadMesh(S "wall_straight_mid_end_L.msh", meshData.straightEndL);
  ML::LoadMesh(S "wall_straight_mid_end_R.msh", meshData.straightEndR);
  ML::LoadMesh(S "wall_corner_in_Both.msh", meshData.cornerInBoth);
  ML::LoadMesh(S "wall_corner_in_L.msh", meshData.cornerInL);
  ML::LoadMesh(S "Wall_Corner_In_L_Out_R.msh", meshData.cornerInLOutR);
  ML::LoadMesh(S "Wall_Corner_In_L_Out_R_end.msh", meshData.cornerInLOutREnd);
  ML::LoadMesh(S "wall_corner_in_R.msh", meshData.cornerInR);
  ML::LoadMesh(S "Wall_Corner_In_R_Out_L.msh", meshData.cornerInROutL);
  ML::LoadMesh(S "Wall_Corner_In_R_Out_L_end.msh", meshData.cornerInROutLEnd);

  using M = NCL::Rendering::Mesh;
  using Mat = NCL::Rendering::Material;
  struct Sanctum {
    M chair;
    M straight;
    M straightEndL;
    M straightEndR;
    M cornerInBoth;
    M cornerInL;
    M cornerInLOutR;
    M cornerInLOutREnd;
    M cornerInR;
    M cornerInROutL;
    M cornerInROutLEnd;
    Mat chairMat;
    Mat wallMat;
  } sMeshes;

  NCL::Rendering::MeshData roleT{};
  NCL::Rendering::MshLoader::LoadMesh("Role_T.msh", roleT);
  NCL::Rendering::MeshAnimation roleTAnimData("Role_T.anm");
  NCL::Rendering::MeshMaterial roleTMatData("Role_T.mat");

  auto mshes = renderer.LoadMeshes(
      {roleT, meshData.chair, meshData.cornerInBoth, meshData.cornerInL,
       meshData.cornerInLOutR, meshData.cornerInLOutREnd, meshData.cornerInR,
       meshData.cornerInROutL, meshData.cornerInROutLEnd, meshData.straight,
       meshData.straightEndL, meshData.straightEndR});
  auto roleTMsh = mshes[0];

  sMeshes.chair = mshes[1];
  sMeshes.cornerInBoth = mshes[2];
  sMeshes.cornerInL = mshes[3];
  sMeshes.cornerInLOutR = mshes[4];
  sMeshes.cornerInLOutREnd = mshes[5];
  sMeshes.cornerInR = mshes[6];
  sMeshes.cornerInROutL = mshes[7];
  sMeshes.cornerInROutLEnd = mshes[8];
  sMeshes.straight = mshes[9];
  sMeshes.straightEndL = mshes[10];
  sMeshes.straightEndR = mshes[11];

  sMeshes.chairMat = renderer.LoadMaterial(meshData.chairMat);
  sMeshes.wallMat = renderer.LoadMaterial(meshData.wallMat);

  sMeshes.chairMat.indices.push_back(
      sMeshes.chairMat.indices[0]); // Both submeshes use the same material

  auto roleTAnim = renderer.LoadAnimation(roleT, roleTAnimData);
  auto roleTMat = renderer.LoadMaterial(roleTMatData);

  renderer.setCubeMesh(cubeMesh).setSphereMesh(sphereMesh);

  {
    auto floor = scene.createEntity("Floor");
    auto& floorTransform = floor.addComponent<components::Transform>()
                               .getLocalMut()
                               .SetPosition({0, -5, 0})
                               .SetScale({100, 1, 100});
    floor.addComponent<components::Mesh>(cubeMesh);
    floor.addComponent<components::Color>(
        NCL::Maths::Vector4{0.2f, 0.5f, 0.2f, 1.f});

    auto pointLight = scene.createEntity("Point Light");
    auto& pointLightTransform = pointLight.addComponent<components::Transform>()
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

    auto chairEntity = scene.createEntity("Chair");
    chairEntity.addComponent<components::Transform>().getLocalMut().SetPosition(
        {-5, 0, 0});
    chairEntity.addComponent<components::Mesh>(sMeshes.chair);
    chairEntity.addComponent<components::Material>(sMeshes.chairMat);
    {
      auto e = scene.createEntity("Straight");
      e.addComponent<components::Transform>().getLocalMut().SetPosition(
          {5, 0, 0});
      e.addComponent<components::Mesh>(sMeshes.straight);
      e.addComponent<components::Material>(sMeshes.wallMat);
    }
    {
      auto e = scene.createEntity("Straight End L");
      e.addComponent<components::Transform>().getLocalMut().SetPosition(
          {10, 0, 0});
      e.addComponent<components::Mesh>(sMeshes.straightEndL);
      e.addComponent<components::Material>(sMeshes.wallMat);
    }
    {
      auto e = scene.createEntity("Straight End R");
      e.addComponent<components::Transform>().getLocalMut().SetPosition(
          {15, 0, 0});
      e.addComponent<components::Mesh>(sMeshes.straightEndR);
      e.addComponent<components::Material>(sMeshes.wallMat);
    }

    {
      auto e = scene.createEntity("Corner In Both");
      e.addComponent<components::Transform>().getLocalMut().SetPosition(
          {-10, 0, 0});
      e.addComponent<components::Mesh>(sMeshes.cornerInBoth);
      e.addComponent<components::Material>(sMeshes.wallMat);
    }
    {
      auto e = scene.createEntity("Corner In L");
      e.addComponent<components::Transform>().getLocalMut().SetPosition(
          {-15, 0, 0});
      e.addComponent<components::Mesh>(sMeshes.cornerInL);
      e.addComponent<components::Material>(sMeshes.wallMat);
    }
    {
      auto e = scene.createEntity("Corner In L Out R");
      e.addComponent<components::Transform>().getLocalMut().SetPosition(
          {-20, 0, 0});
      e.addComponent<components::Mesh>(sMeshes.cornerInLOutR);
      e.addComponent<components::Material>(sMeshes.wallMat);
    }
    {
      auto e = scene.createEntity("Corner In L Out R End");
      e.addComponent<components::Transform>().getLocalMut().SetPosition(
          {-25, 0, 0});
      e.addComponent<components::Mesh>(sMeshes.cornerInLOutREnd);
      e.addComponent<components::Material>(sMeshes.wallMat);
    }
    {
      auto e = scene.createEntity("Corner In R");
      e.addComponent<components::Transform>().getLocalMut().SetPosition(
          {-30, 0, 0});
      e.addComponent<components::Mesh>(sMeshes.cornerInR);
      e.addComponent<components::Material>(sMeshes.wallMat);
    }
    {
      auto e = scene.createEntity("Corner In R Out L");
      e.addComponent<components::Transform>().getLocalMut().SetPosition(
          {-35, 0, 0});
      e.addComponent<components::Mesh>(sMeshes.cornerInROutL);
      e.addComponent<components::Material>(sMeshes.wallMat);
    }
    {
      auto e = scene.createEntity("Corner In R Out L End");
      e.addComponent<components::Transform>().getLocalMut().SetPosition(
          {-40, 0, 0});
      e.addComponent<components::Mesh>(sMeshes.cornerInROutLEnd);
      e.addComponent<components::Material>(sMeshes.wallMat);
    }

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
