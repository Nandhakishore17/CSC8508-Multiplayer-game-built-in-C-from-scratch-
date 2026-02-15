#version 460

layout(location = 0) in V2F {
  vec4 colour;
  vec2 uv;
  vec3 normal;
  vec4 tangent;
} v2f;

layout(location = 0) out vec4 colour;

layout(location = 4) uniform vec4 color = vec4(1.f, 1.f, 1.f, 1.f);

void main() {
  colour = v2f.color * color;
}
