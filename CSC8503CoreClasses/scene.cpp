#include "scene.hpp"

#include "components.hpp"

namespace NCL {

  namespace {
    bool processNode(Scene& scene, const Rendering::LoadedGLTFNode& node,
                     ecs::Entity parent = {}) {
      auto entity =
          scene.createEntity(node.name.empty() ? "Unnamed Entity" : node.name);
      auto& transform = entity.addComponent<components::Transform>();

      NCL::Maths::Vector3 position = node.localMatrix.GetColumn(3);
      NCL::Maths::Vector3 scale{};
      scale.x = NCL::Maths::Vector::Length(node.localMatrix.GetColumn(0));
      scale.y = NCL::Maths::Vector::Length(node.localMatrix.GetColumn(1));
      scale.z = NCL::Maths::Vector::Length(node.localMatrix.GetColumn(2));

      NCL::Maths::Matrix3 rotationMatrix{};
      rotationMatrix.SetColumn(0, node.localMatrix.GetColumn(0) / scale.x);
      rotationMatrix.SetColumn(1, node.localMatrix.GetColumn(1) / scale.y);
      rotationMatrix.SetColumn(2, node.localMatrix.GetColumn(2) / scale.z);

      NCL::Maths::Quaternion rotation = NCL::Maths::Quaternion(rotationMatrix);

      transform.getLocalMut()
          .SetPosition(position)
          .SetOrientation(rotation)
          .SetScale(scale);

      if (parent.isValid()) {
        transform.setParent(parent);
      }

      bool useful = false;

      if (node.mesh) {
        entity.addComponent<components::Mesh>(*node.mesh);
        useful = true;
      }

      if (node.material) {
        entity.addComponent<components::Material>(*node.material);
        useful = true;
      }

      for (const auto& child : node.children) {
        useful |= processNode(scene, child, entity);
      }

      if (!useful) {
        scene.destroyEntity(entity);
      }

      return useful;
    }
  } // namespace

  void Scene::addGltfScene(const NCL::Rendering::LoadedGLTFScene& scene,
                           ecs::Entity parent) {
    if (parent.isValid() && !parent.hasAllComponents<components::Transform>()) {
      parent.addComponent<components::Transform>();
    }
    for (const auto& node : scene.nodes) {
      processNode(*this, node, parent);
    }
  }
} // namespace NCL
