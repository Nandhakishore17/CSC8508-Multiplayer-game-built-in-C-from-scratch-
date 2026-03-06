#version 460 core

#include "glsl/bindings.h"

layout (triangles) in;

layout (triangle_strip, max_vertices = 18) out;

struct PointLightData {
  vec3 position;
  float radius;
  vec3 color;
  uint shadowMatrixIndex;
  uint shadowMapIndex;
};

layout(std430, binding = POINT_LIGHT_BIND_POINT) readonly buffer IData {
  PointLightData lights[];
};

layout(binding = SHADOW_MATRIX_BIND_POINT) readonly buffer ShadowMatrixBuffer {
  mat4 shadowMatrices[];
};

layout(location = 1) uniform uint pointLightIndex;

layout(location = 0) out V2F {
    vec4 fragPos;
    flat vec3 lightPos;
    flat float radius;
} OUT;

void main() {
  PointLightData light = lights[pointLightIndex];
  for (int face = 0; face < 6; ++face) {
    gl_Layer = face;

    for (int vertex = 0; vertex < 3; ++vertex) {
      OUT.fragPos = gl_in[vertex].gl_Position;
      OUT.lightPos = light.position;
      OUT.radius = light.radius;
      gl_Position = shadowMatrices[light.shadowMatrixIndex + face] * OUT.fragPos;
      EmitVertex();
    }
    EndPrimitive();
  }
}
