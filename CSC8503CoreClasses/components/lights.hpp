#pragma once

#include "Vector.h"

namespace components {
  struct PointLight {
    NCL::Maths::Vector3 color;
    float intensity;
    float radius;
  };
} // namespace components
