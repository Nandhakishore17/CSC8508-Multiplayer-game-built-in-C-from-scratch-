#include "editor.hpp"

#include "Window.h"
#include "components.hpp"
#include "imgui/imgui.h"
#include "imgui_internal.h"
#include "scene.hpp"
#include <filesystem>
#include <fstream>
#include <imgui/misc/cpp/imgui_stdlib.h>

#include <spdlog/fmt/bundled/format.h>

template <typename... Ts> struct overloaded : Ts... {
  using Ts::operator()...;
};

template <>
struct fmt::formatter<Editor::ActiveDebugView>
    : fmt::formatter<std::string_view> {
  template <typename FormatContext>
  auto format(const Editor::ActiveDebugView& view, FormatContext& ctx) const {
    std::string_view name = "";
    switch (view) {
    case Editor::ActiveDebugView::Albedo:
      name = "Albedo";
      break;
    case Editor::ActiveDebugView::Normals:
      name = "Normals";
      break;
    case Editor::ActiveDebugView::EmissionAo:
      name = "EmissionAO";
      break;
    case Editor::ActiveDebugView::MetallicRoughness:
      name = "MetallicRoughness";
      break;
    case Editor::ActiveDebugView::Depth:
      name = "Depth";
      break;
    case Editor::ActiveDebugView::Final:
      name = "Final";
      break;
    case Editor::ActiveDebugView::Diffuse:
      name = "Diffuse";
      break;
    case Editor::ActiveDebugView::Specular:
      name = "Specular";
      break;
    case Editor::ActiveDebugView::Combined:
      name = "Combined";
      break;
    }
    return formatter<std::string_view>::format(name, ctx);
  }
};

namespace {
  template <typename Comp> void metaFunc() {
    ecs::MetaFactory<Comp>() // NOLINT
        .template func<&forwardCompInspectorUi<Comp>>(
            entt::hashed_string("inspectorUi"));
  }
} // namespace

void Editor::initMeta() {
  metaFunc<components::Mesh>();
  metaFunc<components::Material>();
  metaFunc<components::PerspectiveCameraZO>();
  metaFunc<components::PointLight>();
}

namespace {
  using Directory = Editor::Directory;
  using File = Editor::File;
  Editor::Directory parseDirectory(const std::filesystem::path& path) {
    Directory dir;

    dir.name = path.filename().string();

    for (const auto& entry : std::filesystem::directory_iterator(path)) {
      if (entry.is_directory()) {
        dir.directories.push_back(parseDirectory(entry.path()));
      } else if (entry.is_regular_file()) {
        File file;
        file.name = entry.path().filename().string();
        auto ext = entry.path().extension().string();
        if (ext == ".png" || ext == ".jpg" || ext == ".jpeg") {
          file.type = Editor::FileType::Image;
        } else if (ext == ".glb" || ext == ".gltf") {
          file.type = Editor::FileType::Mesh;
        } else {
          file.type = Editor::FileType::Unknown;
        }
        dir.files.push_back(file);
      }
    }

    return dir;
  }
} // namespace

Editor::Editor(NCL::Rendering::Renderer& renderer, NCL::Scene& scene)
    : renderer(renderer), scene(scene),
      camera(scene.createEntity("Editor Camera")) {
  auto winSize = renderer.GetWindowSize();
  onWindowResize(winSize.x, winSize.y);

  auto& camComp = camera.addComponent<components::PerspectiveCameraZO>(
      components::PerspectiveCamera::Params{
          .fov = 90.f,
          .aspect =
              static_cast<float>(winSize.x) / static_cast<float>(winSize.y),
      });
  auto& camTransform = camera.addComponent<components::Transform>();
  camTransform.getLocalMut().SetPosition({0, 0, -5});

  auto skyboxCubemap = renderer.LoadCubemap(
      "Cubemap/skyrender0004.png", "Cubemap/skyrender0001.png",
      "Cubemap/skyrender0003.png", "Cubemap/skyrender0006.png",
      "Cubemap/skyrender0002.png", "Cubemap/skyrender0005.png");
  skyboxCubemap->label("Skybox cubemap");
  camComp.setSkybox(skyboxCubemap);
}

void Editor::onWindowResize(int w, int h) {}

void Editor::onUpdate(float ts) {
  auto& keyboard = *NCL::Window::GetKeyboard();
  auto& mouse = *NCL::Window::GetMouse();

  if (mouse.ButtonDown(NCL::MouseButtons::Right)) {
    NCL::Window::GetWindow()->LockMouseToWindow(true);
    auto camBaseSpeed = 5.f;
    auto camSpeed = camBaseSpeed;

    auto mouseSensitivity = 0.1f;

    if (keyboard.KeyDown(NCL::KeyCodes::SHIFT)) {
      camSpeed *= 5.f;
    }

    camSpeed *= ts;

    const Vector3 GLOBAL_FORWARD = {0, 0, 1};
    const Vector3 GLOBAL_UP = {0, 1, 0};

    auto [camTransform, camComp] =
        camera.getComponents<components::Transform,
                             components::PerspectiveCameraZO>();

    auto camForward = camTransform.getLocal().GetOrientation() * GLOBAL_FORWARD;
    auto camRight = camTransform.getLocal().GetOrientation() * Vector3{1, 0, 0};

    if (keyboard.KeyDown(NCL::KeyCodes::W)) {
      camTransform.getLocalMut().SetPosition(
          camTransform.getLocal().GetPosition() + camForward * camSpeed);
    }
    if (keyboard.KeyDown(NCL::KeyCodes::S)) {
      camTransform.getLocalMut().SetPosition(
          camTransform.getLocal().GetPosition() - camForward * camSpeed);
    }
    if (keyboard.KeyDown(NCL::KeyCodes::A)) {
      camTransform.getLocalMut().SetPosition(
          camTransform.getLocal().GetPosition() - camRight * camSpeed);
    }
    if (keyboard.KeyDown(NCL::KeyCodes::D)) {
      camTransform.getLocalMut().SetPosition(
          camTransform.getLocal().GetPosition() + camRight * camSpeed);
    }
    if (keyboard.KeyDown(NCL::KeyCodes::Q)) {
      camTransform.getLocalMut().SetPosition(
          camTransform.getLocal().GetPosition() - GLOBAL_UP * camSpeed);
    }
    if (keyboard.KeyDown(NCL::KeyCodes::E)) {
      camTransform.getLocalMut().SetPosition(
          camTransform.getLocal().GetPosition() + GLOBAL_UP * camSpeed);
    }

    const auto& rot = camTransform.getLocal().GetOrientation();

    auto euler = rot.ToEuler();

    euler.y += mouse.GetRelativePosition().x * mouseSensitivity;
    euler.x += mouse.GetRelativePosition().y * mouseSensitivity;

    if (euler.x > 89.f) {
      euler.x = 89.f;
    } else if (euler.x < -89.f) {
      euler.x = -89.f;
    }

    if (euler.y > 360.f) {
      euler.y -= 360.f;
    } else if (euler.y < 0.f) {
      euler.y += 360.f;
    }

    camTransform.getLocalMut().SetOrientation(
        Quaternion::EulerAnglesToQuaternion(euler.x, euler.y, euler.z));
  } else {
    NCL::Window::GetWindow()->LockMouseToWindow(false);
  }

  drawGui();
}

void Editor::initDocks() {
  ImGuiID dockspace_id = ImGui::GetID("Editor Dock");
  ImGuiViewport* viewport = ImGui::GetMainViewport();

  // Create settings
  if (ImGui::DockBuilderGetNode(dockspace_id) == nullptr) {
    ImGui::DockBuilderAddNode(dockspace_id, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockspace_id, viewport->Size);
    ImGuiID dock_id_left = 0;
    ImGuiID dock_id_right = 0;
    ImGuiID dock_id_bottom = 0;
    ImGuiID dock_id_toolbar = 0;
    ImGuiID dock_id_main = dockspace_id;
    ImGui::DockBuilderSplitNode(dock_id_main, ImGuiDir_Right, 0.20f,
                                &dock_id_right, &dock_id_main);
    ImGui::DockBuilderSplitNode(dock_id_main, ImGuiDir_Down, 0.20f,
                                &dock_id_bottom, &dock_id_main);
    ImGui::DockBuilderSplitNode(dock_id_main, ImGuiDir_Left, 0.20f,
                                &dock_id_left, &dock_id_main);
    ImGui::DockBuilderSplitNode(dock_id_main, ImGuiDir_Up, 0.05f,
                                &dock_id_toolbar, &dock_id_main);
    ImGui::DockBuilderSetNodeSize(
        dock_id_toolbar, ImVec2(viewport->Size.x, ImGui::GetFontSize() * 2.5f));

    ImGui::DockBuilderDockWindow("Toolbar", dock_id_toolbar);
    ImGui::DockBuilderDockWindow("Game", dock_id_main);
    ImGui::DockBuilderDockWindow("Scene Tree", dock_id_left);
    ImGui::DockBuilderDockWindow("Properties", dock_id_right);
    ImGui::DockBuilderDockWindow("Loaded Assets", dock_id_bottom);
    ImGui::DockBuilderFinish(dockspace_id);
  }

  ImGui::DockSpaceOverViewport(dockspace_id, viewport,
                               ImGuiDockNodeFlags_PassthruCentralNode);
}

void Editor::drawGui() {
  initDocks();

  drawViewport();
  drawToolbar();
  drawSceneTree();
  drawSelectedProperties();
  drawLoadedAssetsPanel();
}

void Editor::drawViewport() {
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
  ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(1.f, 0.0f, 1.0f, 1.0f));
  auto gamePanel =
      gui::Frame("Game", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoScrollbar);
  ImGui::PopStyleVar(2);
  ImGui::PopStyleColor(1);

  if (!gamePanel.isOpen()) {
    return;
  }

  if (ImGui::IsWindowHovered()) {
    auto& io = ImGui::GetIO();
    io.WantCaptureMouse = false;
    ImGui::SetNextFrameWantCaptureMouse(false);
  }

  ImVec2 size = ImGui::GetContentRegionAvail();

  switch (activeDebugView) {
  case ActiveDebugView::Final:
#ifndef NDEBUG
    ImGui::Image(
        (ImTextureID)(intptr_t)renderer.getFinalOutBuffer().texture.id(), size,
        {0, 1}, {1, 0});
    break;
#endif
  case ActiveDebugView::Albedo:
    ImGui::Image((ImTextureID)(intptr_t)renderer.getGBuffer().albedo.id(), size,
                 {0, 1}, {1, 0});
    break;
  case ActiveDebugView::Normals:
    ImGui::Image((ImTextureID)(intptr_t)renderer.getGBuffer().normal.id(), size,
                 {0, 1}, {1, 0});
    break;

  case ActiveDebugView::EmissionAo:
    ImGui::Image((ImTextureID)(intptr_t)renderer.getGBuffer().emissionAo.id(),
                 size, {0, 1}, {1, 0});
    break;
  case ActiveDebugView::MetallicRoughness:
    ImGui::Image(
        (ImTextureID)(intptr_t)renderer.getGBuffer().metallicRoughness.id(),
        size, {0, 1}, {1, 0});
    break;
  case ActiveDebugView::Depth:
    ImGui::Image((ImTextureID)(intptr_t)renderer.getGBuffer().depth.id(), size,
                 {0, 1}, {1, 0});
    break;
  case ActiveDebugView::Diffuse:
    ImGui::Image((ImTextureID)(intptr_t)renderer.getLightBuffer().diffuse.id(),
                 size, {0, 1}, {1, 0});
    break;
  case ActiveDebugView::Specular:
    ImGui::Image((ImTextureID)(intptr_t)renderer.getLightBuffer().specular.id(),
                 size, {0, 1}, {1, 0});
    break;
  case ActiveDebugView::Combined:
    ImGui::Image(
        (ImTextureID)(intptr_t)renderer.getLightCombineBuffer().texture.id(),
        size, {0, 1}, {1, 0});
    break;
  }
}

void Editor::drawToolbar() {
  ImGuiWindowClass window_class;
  window_class.DockingAllowUnclassed = true;
  window_class.DockNodeFlagsOverrideSet |=
      ImGuiDockNodeFlags_NoCloseButton | ImGuiDockNodeFlags_HiddenTabBar |
      ImGuiDockNodeFlags_NoDockingOverMe |
      ImGuiDockNodeFlags_NoDockingOverOther | ImGuiDockNodeFlags_NoResizeY |
      ImGuiDockNodeFlags_NoResizeX;
  ImGui::SetNextWindowClass(&window_class);
  auto toolbarPanel = ::gui::Frame(
      "Toolbar", nullptr,
      ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
          ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar |
          ImGuiWindowFlags_NoScrollbar);

  if (!toolbarPanel.isOpen())
    return;

  std::string debugViewStr = fmt::format("{}", activeDebugView);
  auto combo = toolbarPanel.combo("Debug View", debugViewStr.c_str());
  if (combo.item("Final", activeDebugView == ActiveDebugView::Final)) {
    activeDebugView = ActiveDebugView::Final;
  }
  if (combo.item("Albedo", activeDebugView == ActiveDebugView::Albedo)) {
    activeDebugView = ActiveDebugView::Albedo;
  }
  if (combo.item("Normals", activeDebugView == ActiveDebugView::Normals)) {
    activeDebugView = ActiveDebugView::Normals;
  }
  if (combo.item("EmissionAO",
                 activeDebugView == ActiveDebugView::EmissionAo)) {
    activeDebugView = ActiveDebugView::EmissionAo;
  }
  if (combo.item("MetallicRoughness",
                 activeDebugView == ActiveDebugView::MetallicRoughness)) {
    activeDebugView = ActiveDebugView::MetallicRoughness;
  }
  if (combo.item("Depth", activeDebugView == ActiveDebugView::Depth)) {
    activeDebugView = ActiveDebugView::Depth;
  }
  if (combo.item("Diffuse", activeDebugView == ActiveDebugView::Diffuse)) {
    activeDebugView = ActiveDebugView::Diffuse;
  }
  if (combo.item("Specular", activeDebugView == ActiveDebugView::Specular)) {
    activeDebugView = ActiveDebugView::Specular;
  }
  if (combo.item("Combined", activeDebugView == ActiveDebugView::Combined)) {
    activeDebugView = ActiveDebugView::Combined;
  }
}

void Editor::addNodeToList(
    ecs::EntityHandle entity, ::components::Name& name,
    std::vector<std::unique_ptr<Editor::SceneNode>>& roots,
    std::unordered_map<ecs::EntityHandle, Editor::SceneNode*>& nodeMap) {
  if (nodeMap.find(entity) != nodeMap.end())
    return;

  std::unique_ptr node = std::make_unique<Editor::SceneNode>(
      Editor::SceneNode{.id = entity, .name = &name.name});
  nodeMap.emplace(entity, node.get());

  auto transform = scene.getEcs().try_get<components::Transform>(entity);
  if (transform != nullptr &&
      transform->getParent().getHandle() != ecs::INVALID_ENTITY_HANDLE) {
    auto parentId = transform->getParent().getHandle();

    if (nodeMap.find(parentId) == nodeMap.end()) {
      auto& nameComp = scene.getEcs().get<components::Name>(parentId);
      addNodeToList(parentId, nameComp, roots, nodeMap);
    }

    node->parent = nodeMap[parentId];

    nodeMap[parentId]->children.push_back(std::move(node));
  } else {
    roots.push_back(std::move(node));
  }
}

void Editor::drawSceneNodeInTree(SceneNode& node) {
  ImGui::PushID(node.name);
  bool hasChildren = !node.children.empty();

  ImGuiTreeNodeFlags flags =
      ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanFullWidth;
  if (!hasChildren)
    flags |= ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_Leaf;

  if (selectedItem.index() == 1) {
    ::ecs::EntityHandle selectedEntity =
        std::get<::ecs::EntityHandle>(selectedItem);
    if (selectedEntity == node.id)
      flags |= ImGuiTreeNodeFlags_Selected;
  }

  if (node.hasChildSelected) {
    ImGui::SetNextItemOpen(true, ImGuiCond_Always);
  }
  auto open = ImGui::TreeNodeEx(node.name->c_str(), flags);
  if (ImGui::IsItemClicked()) {
    selectedItem = node.id;
  }

  if (drawSceneTreeEntityContextMenu(node)) {
    if (open && hasChildren) {
      ImGui::TreePop();
    }
    ImGui::PopID();
    return;
  }

  if (open && hasChildren) {
    for (auto& child : node.children) {
      drawSceneNodeInTree(*child);
    }
    ImGui::TreePop();
  }

  ImGui::PopID();
}

bool Editor::drawSceneTreeEntityContextMenu(SceneNode& node) {
  // Need to double buffer the string, since ImGui uses the name as the
  // widget ID. If the label changes, the ID changes, and the popup closes
  // immediately - i.e. whenever you'd type.
  struct RenameBuffer {
    ::ecs::EntityHandle entity;
    std::string newName;
  };

  static std::optional<RenameBuffer> renameBuffer;

  if (ImGui::BeginPopupContextItem(nullptr, ImGuiPopupFlags_MouseButtonRight |
                                                ImGuiPopupFlags_NoReopen)) {
    if (!renameBuffer.has_value() || renameBuffer->entity != node.id) {
      renameBuffer = RenameBuffer{
          .entity = node.id,
          .newName = *node.name,
      };
    }
    if (ImGui::InputText("Rename", &renameBuffer->newName,
                         ImGuiInputTextFlags_EnterReturnsTrue)) {
      node.name->assign(renameBuffer->newName);
    }

    if (ImGui::Button("Create Child")) {
      auto thisEntity = ::ecs::Entity(node.id, scene.getEcs());

      if (!thisEntity.hasAllComponents<::components::Transform>()) {
        thisEntity.addComponent<::components::Transform>();
      }

      auto child = scene.createEntity("Unnamed Entity");
      auto& transform = child.addComponent<::components::Transform>();
      transform.setParent(::ecs::Entity(node.id, scene.getEcs()));
      selectedItem = child.getHandle();
      ImGui::CloseCurrentPopup();
    }

    if (ImGui::Button("Create Sibling")) {
      auto sibling = scene.createEntity("Unnamed Entity");
      if (node.parent != nullptr) {
        auto& transform = sibling.addComponent<::components::Transform>();
        transform.setParent(::ecs::Entity(node.parent->id, scene.getEcs()));
      }
      selectedItem = sibling.getHandle();
      ImGui::CloseCurrentPopup();
    }

    if (ImGui::Button("Delete")) {
      ::ecs::Entity(node.id, scene.getEcs()).destroy();
      if (selectedItem.index() == 1) {
        ::ecs::EntityHandle selectedEntity =
            std::get<::ecs::EntityHandle>(selectedItem);
        if (selectedEntity == node.id) {
          selectedItem = std::monostate{};
        }
      }
      for (auto& child : node.children) {
        auto e = ::ecs::Entity(child->id, scene.getEcs());
        auto& transform = e.getComponents<::components::Transform>();
        transform.setParent(::ecs::Entity{});
      }
      renameBuffer.reset();
      ImGui::EndPopup();
      return true;
    }

    ImGui::EndPopup();
  } else if (renameBuffer.has_value() && renameBuffer->entity == node.id) {
    renameBuffer.reset();
  }
  return false;
}

void Editor::drawSceneTree() {
  auto scenePanel =
      ::gui::Frame("Scene Tree", nullptr,
                   ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
  if (!scenePanel.isOpen())
    return;

  if (ImGui::BeginPopupContextWindow()) {

    if (ImGui::Button("New Entity")) {
      scene.createEntity("Unnamed Entity");
      ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
  }

  std::vector<std::unique_ptr<SceneNode>> roots;
  {
    std::unordered_map<::ecs::EntityHandle, SceneNode*> nodeMap;

    auto view = scene.getEcs().view<::components::Name>();
    for (auto [entity, name] : view.each()) {
      addNodeToList(entity, name, roots, nodeMap);
    }

    if (selectedItem.index() == 1) {
      ::ecs::EntityHandle selectedEntity =
          std::get<::ecs::EntityHandle>(selectedItem);
      auto it = nodeMap.find(selectedEntity);
      if (it != nodeMap.end()) {
        SceneNode* node = it->second;
        while (node->parent != nullptr) {
          node->parent->hasChildSelected = true;
          node = node->parent;
        }
      }
    }
  }

  for (auto& root : roots) {
    drawSceneNodeInTree(*root);
  }
}

void Editor::drawSelectedProperties() {
  auto propertiesPanel =
      ::gui::Frame("Properties", nullptr,
                   ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
  if (!propertiesPanel.isOpen())
    return;

  std::visit(overloaded{[&](std::monostate) {},
                        [&](::ecs::EntityHandle entity) {
                          drawEntityProperties(propertiesPanel, entity);
                        },
                        [&](NCL::Rendering::Mesh& mesh) {
                          propertiesPanel.separatorText("Mesh");
                          inspectorUi(propertiesPanel, mesh);
                        }},
             selectedItem);
}

void Editor::drawEntityProperties(::gui::Frame& propertiesPanel,
                                  ::ecs::EntityHandle selectedEntity) {
  auto& ecs = scene.getEcs();
  auto entity = ::ecs::Entity(selectedEntity, ecs);

  auto transform = entity.getEcs().try_get<::components::Transform>(entity);
  if (transform != nullptr) {
    propertiesPanel.separatorText("Transform");

    auto pos = transform->getLocal().GetPosition();
    auto rot = transform->getLocal().GetOrientation();
    auto scale = transform->getLocal().GetScale();
    auto euler = rot.ToEuler();

    if (propertiesPanel.inputFloat3("Pos:", &pos.x, "%.3f")) {
      transform->getLocalMut().SetPosition(pos);
    }
    if (propertiesPanel.inputFloat3("Rot:", &euler.x, "%.3f")) {
      transform->getLocalMut().SetOrientation(
          Quaternion::EulerAnglesToQuaternion(euler.x, euler.y, euler.z));
    }
    if (propertiesPanel.inputFloat3("Scl:", &scale.x, "%.3f")) {
      transform->getLocalMut().SetScale(scale);
    }
  }

  for (auto [id, storage] : ecs.storage()) {
    auto type = entt::resolve(storage.info());

    auto func = type.func(entt::hashed_string("inspectorUi"));
    if (func) {
      if (storage.contains(entity.getHandle())) {
        func.invoke({}, this, &propertiesPanel, entity.getHandle());
      }
    }
  }
  ImGui::Separator();

  ImGui::Button("Add Component");

  if (ImGui::BeginPopupContextItem(nullptr, ImGuiPopupFlags_MouseButtonLeft |
                                                ImGuiPopupFlags_NoReopen)) {

    if (!entity.hasAllComponents<::components::Transform>()) {
      if (ImGui::Button("Transform")) {
        entity.addComponent<::components::Transform>();
        ImGui::CloseCurrentPopup();
      }
    }

    ImGui::EndPopup();
  }
}

void Editor::drawLoadedAssetsPanel() {
  auto loadedAssetsPanel =
      ::gui::Frame("Loaded Assets", nullptr,
                   ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
  if (!loadedAssetsPanel.isOpen())
    return;

  enum class AssetType : uint8_t { Mesh, Material, Texture };
  static AssetType activeAssetType = AssetType::Mesh;

  ImVec2 textSize = ImGui::CalcTextSize("Materials");

  {
    auto child = loadedAssetsPanel.child("Asset Type Selector",
                                         ImVec2(textSize.x + 10.f, 0));
    if (child.selectable("Meshes", activeAssetType == AssetType::Mesh)) {
      activeAssetType = AssetType::Mesh;
    }
    if (child.selectable("Materials", activeAssetType == AssetType::Material)) {
      activeAssetType = AssetType::Material;
    }
    if (child.selectable("Textures", activeAssetType == AssetType::Texture)) {
      activeAssetType = AssetType::Texture;
    }
  }
  {
    loadedAssetsPanel.sameLine();
    auto child = loadedAssetsPanel.child("Asset List");

    auto winSize = ImGui::GetContentRegionAvail();

    int cols = std::clamp(static_cast<int>(winSize.x / 80.f), 1, 511);

    if (ImGui::BeginTable("Assets Table", cols, 0, {0, 0}, 5.f)) {
      switch (activeAssetType) {
      case AssetType::Mesh:
      case AssetType::Material:
      case AssetType::Texture:
        break;
      }
      ImGui::EndTable();
    }
  }
}

void Editor::inspectorUi(::gui::Frame& frame, NCL::Rendering::Mesh& mesh) {
  frame.separatorText("Mesh");
}

void Editor::inspectorUi(::gui::Frame& frame, components::Material& material) {
  frame.separatorText("Material");

  auto layersArrayStr = fmt::format("[{}]", fmt::join(material.indices, ", "));

  frame.text("Layers: %s", layersArrayStr.c_str());
}

void Editor::inspectorUi(::gui::Frame& frame,
                         ::components::PerspectiveCameraZO& cam) {
  frame.separatorText("Perspective Camera 0-1");

  components::PerspectiveCamera::Params params = cam.getParams();
  if (frame.inputFloat("FOV", params.fov, 1.f, 5.f, "%.1f")) {
    cam.setParams(params);
  }
  if (frame.inputFloat("Near Clip", params.nearPlane, 0.01f, 1.f, "%.2f")) {
    cam.setParams(params);
  }
  if (frame.inputFloat("Far Clip", params.farPlane, 1.f, 1000.f, "%.1f")) {
    cam.setParams(params);
  }

  if (cam.getSkybox()) {
    char buf[256];
    NCL::OGLTexture* skyboxTex =
        static_cast<NCL::OGLTexture*>(cam.getSkybox().get());
    glGetObjectLabel(GL_TEXTURE, skyboxTex->GetObjectID(), sizeof(buf), nullptr,
                     buf);
    frame.text("Skybox: %s", buf);
  }
}

void Editor::inspectorUi(gui::Frame& frame, components::PointLight& light) {
  frame.separatorText("Point Light");

  ImGui::ColorEdit3("Color", &light.color.x);
  ImGui::DragFloat("Intensity", &light.intensity, 0.1f, 0.f, 100.f);
  ImGui::DragFloat("Radius", &light.radius, 0.1f, 0.f, 1000.f);
}
