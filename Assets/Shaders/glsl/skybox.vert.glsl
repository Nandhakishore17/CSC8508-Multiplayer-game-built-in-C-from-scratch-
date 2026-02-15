#version 460

layout(location = 0) in vec3 position;

layout(location = 3) uniform mat4 viewProjection;

layout(location = 0) out vec3 v_texCoord;

void main() {
  v_texCoord = position;
  vec4 pos = viewProjection * vec4(position, 1.0);
  gl_Position = pos.xyww;
}
