#version 460

#include "glsl/camMats.glsl"

const vec2 positions[3] = vec2[](
    vec2(-1.0, -1.0),
    vec2(3.0, -1.0),
    vec2(-1.0, 3.0)
  );

layout(location = 0) out V2F {
  vec2 uv;
  vec3 viewDir;
} v2f;

void main() {
  gl_Position = vec4(positions[gl_VertexID], 0.0, 1.0);

  v2f.uv = (positions[gl_VertexID] + 1.0) * 0.5;
  v2f.uv.y = 1.0 - v2f.uv.y;

  Camera cam = getCamera();

  v2f.viewDir = mat3(cam.invViewMatrix) * (cam.invProjectionMatrix * gl_Position).xyz;
}
