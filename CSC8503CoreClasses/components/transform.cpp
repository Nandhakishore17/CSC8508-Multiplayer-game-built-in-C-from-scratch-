#include "components/transform.hpp"

namespace components {

  bool Transform::recalculateGlobalTransform() {
    if (flags.has(Flags::Recalculated)) {
      return flags.has(Flags::WasDirty);
    }

    bool dirty = flags.has(Flags::Dirty);
    flags.clear(Flags::Dirty);

    bool hasParent = parent.isValid();

    Transform* parentTransform = nullptr;
    if (hasParent) {
      parentTransform = &parent.getComponents<Transform>();
      dirty |= parentTransform->recalculateGlobalTransform();
    }

    if (dirty) {
      local.UpdateMatrix();
      global = local.GetMatrix();

      if (hasParent)
        global = parentTransform->getGlobal() * global;
    }

    flags.set(Flags::Recalculated);
    if (dirty)
      flags.set(Flags::WasDirty);

    return dirty;
  }
} // namespace components
