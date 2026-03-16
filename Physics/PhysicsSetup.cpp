#include "PhysicsSetup.h"

#include "phys-logger.hpp"
#include <cstdarg>
#include <thread>
#include <unordered_map>
#include "../CSC8503CoreClasses/scene.hpp"
#include "../CSC8503CoreClasses/components/transform.hpp"
#include "../CSC8503CoreClasses/components/networkObj.hpp"
#include "../ecs/include/ecs/entity.hpp"

#ifdef JPH_PLATFORM_BLUE
#include "Jolt/Core/PlatformBlue.h" 
#endif

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyLockMulti.h>

#include "NetworkSync.h"
#include "../CSC8503/MainMenu.h"

namespace NCL::Physics {

    using NCL::CSC8503::NetworkRole;

  static void TraceImpl(const char* inFMT, ...) {
    va_list list;
    va_start(list, inFMT);
    char buffer[1024];
    vsnprintf(buffer, sizeof(buffer), inFMT, list);
    va_end(list);
    PHYS_TRACE("{}", buffer);
  }

#ifdef JPH_ENABLE_ASSERTS
  static bool AssertFailedImpl(const char* inExpression, const char* inMessage,
                               const char* inFile, JPH::uint inLine) {
    PHYS_CRITICAL("{}:{}:({}) ", inFile, inLine, inExpression,
                  inMessage != nullptr ? inMessage : "");
    return true;
  }
#endif

  // ObjectLayerPairFilterImpl
  bool
  ObjectLayerPairFilterImpl::ShouldCollide(JPH::ObjectLayer inObject1,
                                           JPH::ObjectLayer inObject2) const {
    switch (inObject1) {
    case Layers::NON_MOVING:
      return inObject2 == Layers::MOVING;
    case Layers::MOVING:
      return true;
    default:
      JPH_ASSERT(false);
      return false;
    }
  }

  // BPLayerInterfaceImpl
  BPLayerInterfaceImpl::BPLayerInterfaceImpl() {
    mObjectToBroadPhase[Layers::NON_MOVING] = BroadPhaseLayers::NON_MOVING;
    mObjectToBroadPhase[Layers::MOVING] = BroadPhaseLayers::MOVING;
  }

  JPH::uint BPLayerInterfaceImpl::GetNumBroadPhaseLayers() const {
    return BroadPhaseLayers::NUM_LAYERS;
  }

  JPH::BroadPhaseLayer
  BPLayerInterfaceImpl::GetBroadPhaseLayer(JPH::ObjectLayer inLayer) const {
    JPH_ASSERT(inLayer < Layers::NUM_LAYERS);
    return mObjectToBroadPhase[inLayer];
  }

#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
  const char* BPLayerInterfaceImpl::GetBroadPhaseLayerName(
      JPH::BroadPhaseLayer inLayer) const {
    switch ((JPH::BroadPhaseLayer::Type)inLayer) {
    case (JPH::BroadPhaseLayer::Type)BroadPhaseLayers::NON_MOVING:
      return "NON_MOVING";
    case (JPH::BroadPhaseLayer::Type)BroadPhaseLayers::MOVING:
      return "MOVING";
    default:
      JPH_ASSERT(false);
      return "INVALID";
    }
  }
#endif

  // ObjectVsBroadPhaseLayerFilterImpl
  bool ObjectVsBroadPhaseLayerFilterImpl::ShouldCollide(
      JPH::ObjectLayer inLayer1, JPH::BroadPhaseLayer inLayer2) const {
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

  void InitializeJolt() {
    JPH::RegisterDefaultAllocator();
    JPH::Trace = TraceImpl;
    JPH_IF_ENABLE_ASSERTS(JPH::AssertFailed = AssertFailedImpl;)
    JPH::Factory::sInstance = new JPH::Factory();
    JPH::RegisterTypes();
  }

  JPH::PhysicsSystem*
  CreatePhysicsSystem(const PhysicsConfig& config,
                      BPLayerInterfaceImpl& bpLayerInterface,
                      ObjectVsBroadPhaseLayerFilterImpl& objVsBpFilter,
                      ObjectLayerPairFilterImpl& objVsObjFilter) {
    auto* physics = new JPH::PhysicsSystem();
    physics->Init(config.maxBodies, config.numBodyMutexes, config.maxBodyPairs,
                  config.maxContactConstraints, bpLayerInterface, objVsBpFilter,
                  objVsObjFilter);
    return physics;
  }

  // iterate ECS entities with a Jolt BodyID
  void SyncPhysicsToTransforms(float currentAccumulator, Scene& scene, JPH::PhysicsSystem& physics, NetworkRole mode) {
      ecs::Ecs& registry = scene.getEcs();
      auto view = registry.view<JPH::BodyID, components::Transform>();

      static std::vector<JPH::BodyID> bodyIds;
      static std::vector<components::Transform*> transforms;

	  bodyIds.clear();
	  transforms.clear();

	  const size_t sizeHint = view.size_hint();
	  bodyIds.reserve(sizeHint);
	  transforms.reserve(sizeHint);

      view.each([&](entt::entity e, JPH::BodyID& bodyId, components::Transform& transform) {
          if (mode == NetworkRole::Client && registry.all_of<components::NetworkObj>(e)) {
              auto& netObj = registry.get<components::NetworkObj>(e);
              if (netObj.networkID != -1) {
                  return;
              }
          }
          bodyIds.push_back(bodyId);
          transforms.push_back(&transform);
      });

      if (bodyIds.empty())
          return;

      JPH::BodyLockMultiRead lock(physics.GetBodyLockInterface(), bodyIds.data(),
          static_cast<int>(bodyIds.size()));

      std::unordered_map<size_t, Matrix4> parentInverseCache;
	  parentInverseCache.reserve(bodyIds.size());

      for (size_t i = 0; i < bodyIds.size(); ++i) {

          const JPH::Body* body = lock.GetBody(static_cast<int>(i));
          if (!body || !body->IsActive())
              continue;

          auto& compTransform = transforms[i];

          JPH::Vec3 jPos = body->GetPosition();
          JPH::Vec3 jVel = body->GetLinearVelocity();

          JPH::Vec3 interpolatedPos = jPos + jVel * currentAccumulator;

          JPH::Quat jRot = body->GetRotation();
		  JPH::Vec3 jAngVel = body->GetAngularVelocity();

		  JPH::Quat interpolatedRot;

          float angSpeed = jAngVel.Length();
          if (angSpeed > 0.0001f) {
              JPH::Quat deltaRot = JPH::Quat::sRotation(jAngVel.Normalized(), angSpeed * currentAccumulator);
              interpolatedRot = deltaRot * jRot;
          }
          else {
              interpolatedRot = jRot;
          }

          Vector3 worldPos(interpolatedPos.GetX(), interpolatedPos.GetY(),
              interpolatedPos.GetZ());
          Quaternion worldRot(interpolatedRot.GetX(), interpolatedRot.GetY(), interpolatedRot.GetZ(), interpolatedRot.GetW());

          ecs::Entity parentEntity = compTransform->getParent();

          if (parentEntity.isValid() && parentEntity.hasAllComponents<components::Transform>()) {
              size_t parentKey = static_cast<size_t>(parentEntity.getHandle());
              auto it = parentInverseCache.find(parentKey);
              if (it == parentInverseCache.end()) {
                  const Matrix4& parentGlobal =
                      parentEntity.getComponents<components::Transform>().getGlobal();
                  Matrix4 parentInverse = Matrix::Inverse(parentGlobal);
                  auto res = parentInverseCache.emplace(parentKey, std::move(parentInverse));
                  it = res.first;
              }
              const Matrix4& parentInverse = it->second;

              Vector4 localPos4 =
                  parentInverse * Vector4(worldPos.x, worldPos.y, worldPos.z, 1.0f);

              compTransform->getLocalMut()
                  .SetPosition(Vector3(localPos4.x, localPos4.y, localPos4.z))
                  .SetOrientation(
                      worldRot);
          }
          else {
              compTransform->getLocalMut().SetPosition(worldPos).SetOrientation(worldRot);
          }
      }
  }

} // namespace NCL::Physics
