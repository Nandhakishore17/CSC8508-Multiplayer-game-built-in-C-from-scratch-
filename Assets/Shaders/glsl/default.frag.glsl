#version 460

layout(location = 0) in V2F {
  vec4 colour;
  vec2 uv;
  vec3 normal;
  vec4 tangent;
} v2f;

layout(location = 0) out vec4 colour;

void main() {
  colour = v2f.colour;
}
