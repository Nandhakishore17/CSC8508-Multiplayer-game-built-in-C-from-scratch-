#version 460

layout(location = 0) in vec3 position;
layout(location = 1) in float u;
layout(location = 2) in vec4 color;
layout(location = 3) in vec3 normal;
layout(location = 4) in float v;
layout(location = 5) in vec4 tangent;
layout(location = 6) in vec4 skinWeight;
layout(location = 7) in ivec4 skinIndex;

layout(location = 0) uniform mat4 model;
layout(location = 1) uniform mat4 projection;
layout(location = 2) uniform mat4 view;
layout(location = 3) uniform mat4 viewProjection;

layout(location = 0) out V2F {
  vec4 color;
  vec2 uv;
  vec3 normal;
  vec4 tangent;
} v2f;

void main() {
  vec4 worldPosition = model * vec4(position, 1.0);

  gl_Position = viewProjection * worldPosition;

  v2f.color = color;
  v2f.uv = vec2(u, v);
  v2f.normal = normalMatrix * normal;
  v2f.tangent = tangent;
}
