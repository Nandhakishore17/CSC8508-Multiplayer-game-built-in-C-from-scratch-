#pragma once

#include <Jolt/Jolt.h>

#ifdef JPH_PLATFORM_BLUE
    #include "Jolt/Core/PlatformBlue.h" 
#endif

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
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayer.h>

#include "../CSC8503CoreClasses/scene.hpp"

#include "../CSC8503/MainMenu.h"

namespace NCL::Physics {

    // Layer definitions
    namespace Layers {
      static constexpr JPH::ObjectLayer NON_MOVING = 0;
      static constexpr JPH::ObjectLayer MOVING = 1;
      static constexpr JPH::ObjectLayer NUM_LAYERS = 2;
    } // namespace Layers

    // Object layer pair filter
    class ObjectLayerPairFilterImpl : public JPH::ObjectLayerPairFilter {
    public:
      bool ShouldCollide(JPH::ObjectLayer inObject1,
                         JPH::ObjectLayer inObject2) const override;
    };

    // Broadphase layer definitions
    namespace BroadPhaseLayers {
      static constexpr JPH::BroadPhaseLayer NON_MOVING(0);
      static constexpr JPH::BroadPhaseLayer MOVING(1);
      static constexpr JPH::uint NUM_LAYERS(2);
    } // namespace BroadPhaseLayers

    // Broadphase layer interface
    class BPLayerInterfaceImpl final : public JPH::BroadPhaseLayerInterface {
    public:
      BPLayerInterfaceImpl();
      JPH::uint GetNumBroadPhaseLayers() const override;
      JPH::BroadPhaseLayer
      GetBroadPhaseLayer(JPH::ObjectLayer inLayer) const override;

#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
      const char*
      GetBroadPhaseLayerName(JPH::BroadPhaseLayer inLayer) const override;
#endif

    private:
      JPH::BroadPhaseLayer mObjectToBroadPhase[Layers::NUM_LAYERS];
    };

    // Object vs broadphase filter
    class ObjectVsBroadPhaseLayerFilterImpl
        : public JPH::ObjectVsBroadPhaseLayerFilter {
    public:
      bool ShouldCollide(JPH::ObjectLayer inLayer1,
                         JPH::BroadPhaseLayer inLayer2) const override;
    };

    // Configuration for physics initialization
    struct PhysicsConfig {
      JPH::uint maxBodies = 1024;
      JPH::uint numBodyMutexes = 0;
      JPH::uint maxBodyPairs = 1024;
      JPH::uint maxContactConstraints = 1024;
    };

    // Initialize Jolt Physics system
    void InitializeJolt();

    // Create and configure a PhysicsSystem
  JPH::PhysicsSystem* CreatePhysicsSystem(const PhysicsConfig& config,
                        BPLayerInterfaceImpl& bpLayerInterface,
                        ObjectVsBroadPhaseLayerFilterImpl& objVsBpFilter,
                        ObjectLayerPairFilterImpl& objVsObjFilter);

  void SyncPhysicsToTransforms(float currentAccumulator, Scene& scene, JPH::PhysicsSystem& physics, NCL::CSC8503::NetworkRole mode);
} // namespace NCL::Physics