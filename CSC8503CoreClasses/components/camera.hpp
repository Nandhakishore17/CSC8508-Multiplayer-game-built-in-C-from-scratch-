#pragma once

#include "Matrix.h"
#include "Sizes.h"
#include "Texture.h"
#include "ncl-logger.hpp"
#include <memory>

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
      NCL::Maths::Vector2 viewportSize;
      NCL::Maths::Vector2 viewportOffset;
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

    NCL::Rendering::SharedTexture& getSkybox() { return skybox; }
    [[nodiscard]] const NCL::Rendering::SharedTexture& getSkybox() const {
      return skybox;
    }

    void setSkybox(const NCL::Rendering::SharedTexture& newSkybox) {
      skybox = newSkybox;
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
    NCL::Rendering::SharedTexture skybox{};
  };

  class PerspectiveCamera : public Camera {
  public:
    struct Params {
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
    PerspectiveCamera(const Params& params) : params(params) {}

    [[nodiscard]] const Params& getParams() const { return params; }
    virtual void setParams(const Params& newParams) {
      params = newParams;
      recalculateProjectionMatrix();
    }

  protected:
    Params params;
  };

  class PerspectiveCameraZO final : public PerspectiveCamera {
  public:
    PerspectiveCameraZO() = default;
    PerspectiveCameraZO(const Params& params) : PerspectiveCamera(params) {}

    void recalculateProjectionMatrix() final {
      projectionMatrix = NCL::Maths::Matrix::PerspectiveLH_ZO(
          params.nearPlane, params.farPlane, params.aspect, params.fov);
    }
  };
} // namespace components
