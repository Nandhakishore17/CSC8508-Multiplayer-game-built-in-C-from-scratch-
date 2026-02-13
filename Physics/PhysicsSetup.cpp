#include "PhysicsSetup.h"

#include <iostream>
#include <cstdarg>
#include <thread>

namespace NCL::Physics {

  static void TraceImpl(const char* inFMT, ...) {
    va_list list;
    va_start(list, inFMT);
    char buffer[1024];
    vsnprintf(buffer, sizeof(buffer), inFMT, list);
    va_end(list);
    std::cout << buffer << std::endl;
  }

#ifdef JPH_ENABLE_ASSERTS
  static bool AssertFailedImpl(const char* inExpression, const char* inMessage,
                               const char* inFile, JPH::uint inLine) {
    std::cout << inFile << ":" << inLine << ": (" << inExpression << ") "
              << (inMessage != nullptr ? inMessage : "") << std::endl;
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

} // namespace NCL::Physics