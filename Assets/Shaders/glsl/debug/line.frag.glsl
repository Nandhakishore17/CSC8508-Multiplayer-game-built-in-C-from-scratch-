#version 460

layout(location = 0) in V2F {
  vec4 color;
} v2f;

layout(location = 0) out vec4 frag;

void main() {
  frag = v2f.color;
}
