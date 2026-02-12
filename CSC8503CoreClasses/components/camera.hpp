#pragma once

#include "Matrix.h"
#include "Sizes.h"
#include "ncl-logger.hpp"

namespace components {
  class Camera {
  public:
    struct Uniforms {
      NCL::Maths::Matrix4 projectionMatrix;
      NCL::Maths::Matrix4 viewMatrix;
      NCL::Maths::Matrix4 viewProjectionMatrix;

      NCL::Maths::Matrix4 invProjectionMatrix;
      NCL::Maths::Matrix4 invViewMatrix;
      NCL::Maths::Matrix4 invViewProjectionMatrix;
    };

    virtual void recalculateProjectionMatrix() = 0;

    [[nodiscard]] const NCL::Maths::Matrix4& getProjectionMatrix() const {
      return projectionMatrix;
    }

    NCL::Maths::Rect2D<float>& getViewport() { return viewport; }
    [[nodiscard]] const NCL::Maths::Rect2D<float>& getViewport() const {
      return viewport;
    }

    Camera& setViewport(const NCL::Maths::Rect2D<float>& newViewport) {
      viewport = newViewport;
      return *this;
    }

    virtual ~Camera() = default;

  protected:
    NCL::Maths::Matrix4 projectionMatrix{};
    NCL::Maths::Rect2D<float> viewport{
        .size =
            NCL::Maths::Size2D<float>{
                .x = NCL::Maths::Proportion<float>(1.f),
                .y = NCL::Maths::Proportion<float>(1.f),
            },
        .offset =
            NCL::Maths::Size2D<float>{
                .x = NCL::Maths::Pixel<float>(0.f),
                .y = NCL::Maths::Pixel<float>(0.f),
            },
    };
  };

  class PerspectiveCamera : public Camera {
  public:
    struct PerspectiveParams {
      /// FovY in degrees
      float fov = 60.f;
      /// Aspect ratio of the viewport (width / height)
      float aspect = 16.f / 9.f;
      /// Near plane distance
      float nearPlane = .1f;
      /// Far plane distance (ignored with infinite projection)
      float farPlane = 1000.f;
    };

    PerspectiveCamera() = default;
    PerspectiveCamera(const PerspectiveParams& params) : params(params) {}

  protected:
    PerspectiveParams params;
  };

  class PerspectiveCameraZO final : public PerspectiveCamera {
  public:
    PerspectiveCameraZO() = default;
    PerspectiveCameraZO(const PerspectiveParams& params)
        : PerspectiveCamera(params) {}

    void recalculateProjectionMatrix() final {
      // glm::perspectiveLH_ZO
      // https://github.com/g-truc/glm/blob/e7970a8b26732f1b0df9690f7180546f8c30e48e/glm/ext/matrix_clip_space.inl#L265
      NCL_ASSERT(abs(params.aspect - std::numeric_limits<float>::epsilon()) >
                     0.0f,
                 "Aspect ratio cannot be zero!");

      float tanHalfFov = tanf(NCL::Maths::DegreesToRadians(params.fov) / 2.0f);

      projectionMatrix = NCL::Maths::Matrix4{};
      projectionMatrix[0][0] = 1.f / (params.aspect * tanHalfFov);
      // -1 to flip Y axis, since I set glClipControl to top left.
      projectionMatrix[1][1] = -1.f / tanHalfFov;
      projectionMatrix[2][2] =
          params.farPlane / (params.farPlane - params.nearPlane);
      projectionMatrix[2][3] = 1.f;
      projectionMatrix[3][2] = -(params.nearPlane * params.farPlane) /
                               (params.farPlane - params.nearPlane);
    }
  };
} // namespace components
