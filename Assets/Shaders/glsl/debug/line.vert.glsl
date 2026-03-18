#version 460

#include "glsl/camMats.glsl"

layout(location = 0) in vec4 color;
layout(location = 1) in vec3 position;

layout(location = 0) out V2F {
  vec4 color;
} v2f;

void main() {
  Camera cam = getCamera();
  gl_Position = cam.viewProjectionMatrix * vec4(position, 1.0);

  v2f.color = color;
}
