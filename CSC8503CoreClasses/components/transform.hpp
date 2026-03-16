#pragma once

#include "Transform.h"
#include "bitflag.hpp"
#include "ecs/entity.hpp"
#include "macros.hpp"

namespace components {
  class Transform {
  public:
    bool recalculateGlobalTransform();

    void resetFrameFlags() {
      flags.clear(Flags::Recalculated);
      flags.clear(Flags::WasDirty);
    }

    [[nodiscard]] bool isDirty() const { return flags.has(Flags::Dirty); }

    void setParent(const ecs::Entity newParent) {
      if (parent != newParent) {
        parent = newParent;
        flags.set(Flags::Dirty);
      }
    }

    [[nodiscard]] const NCL::CSC8503::Transform& getLocal() const {
      return local;
    }
    [[nodiscard]] const Matrix4& getGlobal() const { return global; }

    NCL::CSC8503::Transform& getLocalMut() {
      flags.set(Flags::Dirty);
      return local;
    }

    [[nodiscard]] ecs::Entity getParent() const { return parent; }

  private:
    enum class Flags : uint8_t {
      Dirty = BIT(0),
      Recalculated = BIT(1),
      WasDirty = BIT(2),
    };

    NCL::CSC8503::Transform local;
    Matrix4 global;
    ecs::Entity parent = ecs::Entity{};
    Bitflag<Flags> flags = Flags::Dirty;
  };
} // namespace components
