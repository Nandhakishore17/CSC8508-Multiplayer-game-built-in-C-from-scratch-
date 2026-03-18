#pragma once

#include "Vector.h"

namespace components {
  struct PointLight {
    NCL::Maths::Vector3 color{1.f, 1.f, 1.f};
    float intensity = 5.f;
    float radius = 10.f;
  };

  struct DirectionalLight {
    NCL::Maths::Vector3 direction;
    NCL::Maths::Vector3 color;
    float intensity;
  };
} // namespace components
