#pragma once

#include "GLTFLoader.h"
#include <components/name.hpp>
#include <ecs/entity.hpp>

#ifdef JPH_PLATFORM_BLUE
#include "Jolt/Core/PlatformBlue.h" 
#endif

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyInterface.h>

namespace NCL {
  class Scene {
  public:
    template <typename... Component> inline decltype(auto) view() {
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
    
    void enablePhysicsCleanup(JPH::BodyInterface& bi) {
        bodyInterface = &bi;
		ecs.on_destroy<JPH::BodyID>().connect<&Scene::onBodyDestroyed>(*this);
    }

  private:
    ecs::Ecs ecs{};
    ecs::EntityHandle activeCamera;

    void onBodyDestroyed(ecs::Ecs& registry, ecs::EntityHandle entity) {
        if (bodyInterface) {
            JPH::BodyID bodyId = registry.get<JPH::BodyID>(entity);
            bodyInterface->RemoveBody(bodyId);
            bodyInterface->DestroyBody(bodyId);
        }
    }

	JPH::BodyInterface* bodyInterface = nullptr;
  };
} // namespace NCL
