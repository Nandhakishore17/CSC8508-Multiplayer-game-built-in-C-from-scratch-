#pragma once

#include "GLTFLoader.h"
#include <components/name.hpp>
#include <ecs/entity.hpp>

namespace NCL {
  class Scene {
  public:
    template <typename... Component> inline auto view() {
      return ecs.view<Component...>();
    }

    ecs::Ecs& getEcs() { return ecs; }
    [[nodiscard]] const ecs::Ecs& getEcs() const { return ecs; }

    ecs::Entity createEntity(const std::string& name = "") {
      ecs::Entity entity = {ecs.create(), ecs};
      if (!name.empty()) {
        entity.addComponent<components::Name>(name);
      }
      return entity;
    }

    void destroyEntity(ecs::Entity entity) { ecs.destroy(entity.getHandle()); }

    void useCamera(ecs::EntityHandle cameraEntity) {
      activeCamera = cameraEntity;
    }

    [[nodiscard]] ecs::Entity getActiveCamera() { return {activeCamera, ecs}; }

    template <typename Component, typename FRef>
    static void registerComponentFunctions(const char* functionName) {
      entt::meta_factory<Component>().template func<FRef>(
          entt::hashed_string(functionName));
    }

    void clear() { ecs.clear(); }

    void addGltfScene(const Rendering::LoadedGLTFScene& scene,
                      ecs::Entity parent = {});

  private:
    ecs::Ecs ecs{};
    ecs::EntityHandle activeCamera;
  };
} // namespace NCL
