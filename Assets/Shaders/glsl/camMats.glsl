#include "glsl/bindings.h"

layout(location = 0) uniform uint camIndex = 0;

struct Camera {
  mat4 projectionMatrix;
  mat4 viewMatrix;
  mat4 viewProjectionMatrix;

  mat4 invProjectionMatrix;
  mat4 invViewMatrix;
  mat4 invViewProjectionMatrix;
  vec2 viewportSize;
  vec2 viewportOffset;
};

layout(std430, binding = CAMERA_BIND_POINT) readonly buffer CameraUniforms {
  Camera cameras[];
};

Camera getCamera() {
  return cameras[camIndex];
}

Camera getCamera(uint index) {
  return cameras[index];
}
