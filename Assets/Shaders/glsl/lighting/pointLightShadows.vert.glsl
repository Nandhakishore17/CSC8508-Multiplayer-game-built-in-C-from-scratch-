#version 460

layout(location = 0) in vec3 position;
layout(location = 1) in float u;
layout(location = 2) in vec4 color;
layout(location = 3) in vec3 normal;
layout(location = 4) in float v;
layout(location = 5) in vec4 tangent;
layout(location = 6) in vec4 skinWeight;
layout(location = 7) in ivec4 skinIndex;

layout(location = 8) in vec4 icolor;
layout(location = 9) in uint materialIndex;
layout(location = 10) in mat4 modelMatrix;

void main() {
  gl_Position = modelMatrix * vec4(position, 1.0);
}
