#pragma once

#include "Mesh.h"
#include "OGLRenderer.h"
#include "components.hpp"
#include "ecs/entity.hpp"
#include "gui.hpp"
#include "scene.hpp"
#include <string>
#include <variant>

class Editor {
public:
  using SelectedItem =
      std::variant<std::monostate, ecs::EntityHandle, NCL::Rendering::Mesh>;

  enum class ActiveDebugView : uint8_t {
    Albedo,
    Normals,
    EmissionAo,
    MetallicRoughness,
    Depth,
    Diffuse,
    Specular,
    Combined,
    Final
  };

  Editor(NCL::Rendering::Renderer& renderer, NCL::Scene& scene);

  static void initMeta();

  NCL::Scene& getScene() { return scene; }

  void onUpdate(float dt);
  void onWindowResize(int w, int h);

  void inspectorUi(gui::Frame& frame, components::Mesh& ro);
  void inspectorUi(gui::Frame& frame, components::Material& material);
  void inspectorUi(gui::Frame& frame, components::PerspectiveCameraZO& camera);
  void inspectorUi(gui::Frame& frame, components::PointLight& light);

  struct SceneNode {
    ecs::EntityHandle id;
    std::string* name;
    SceneNode* parent = nullptr;
    std::vector<std::unique_ptr<SceneNode>> children{};
    bool hasChildSelected = false;
  };

  enum class FileType : uint8_t {
    Unknown,
    Image,
    Mesh,
  };

  struct File {
    std::string name;
    FileType type;
  };

  struct Directory {
    std::string name;
    std::vector<File> files;
    std::vector<Directory> directories;
  };

private:
  void initDocks();
  void drawGui();
  void drawViewport();
  void drawToolbar();
  void drawSceneTree();
  void addNodeToList(
      ecs::EntityHandle entity, components::Name& name,
      std::vector<std::unique_ptr<Editor::SceneNode>>& roots,
      std::unordered_map<ecs::EntityHandle, Editor::SceneNode*>& nodeMap);
  void drawSceneNodeInTree(SceneNode& node);
  /// Returns true if the node was deleted
  bool drawSceneTreeEntityContextMenu(SceneNode& node);

  void drawSelectedProperties();
  void drawEntityProperties(gui::Frame& frame, ecs::EntityHandle entity);
  void drawLoadedAssetsPanel();

  NCL::Rendering::Renderer& renderer;
  NCL::Scene& scene;

  SelectedItem selectedItem = std::monostate{};

  std::vector<NCL::Rendering::Mesh> loadedMeshes{};

  Directory assetsRootDir;

  ActiveDebugView activeDebugView = ActiveDebugView::Final;

  ecs::Entity camera;
};

template <typename Comp>
void forwardCompInspectorUi(Editor* layer, gui::Frame* frame,
                            ecs::EntityHandle entity) {
  auto& comp = layer->getScene().getEcs().get<Comp>(entity);
  layer->inspectorUi(*frame, comp);
}
