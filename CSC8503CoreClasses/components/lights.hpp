#pragma once

#include "Vector.h"

namespace components {
  struct PointLight {
    NCL::Maths::Vector3 color;
    float intensity;
    float radius;
  };

  struct DirectionalLight {
    NCL::Maths::Vector3 direction;
    NCL::Maths::Vector3 color;
    float intensity;
  };
} // namespace components
