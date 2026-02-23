#version 460

layout(location = 0) in vec3 position;
layout(location = 1) in float u;
layout(location = 2) in vec4 color;
layout(location = 3) in vec3 normal;
layout(location = 4) in float v;
layout(location = 5) in vec4 tangent;
layout(location = 6) in vec4 skinWeight;
layout(location = 7) in ivec4 skinIndex;

layout(std140, binding = 0) uniform CameraUniforms {
  mat4 projectionMatrix;
  mat4 viewMatrix;
  mat4 viewProjectionMatrix;

  mat4 invProjectionMatrix;
  mat4 invViewMatrix;
  mat4 invViewProjectionMatrix;
  vec2 resolution;
} cam;

struct InstanceData {
  mat4 modelMatrix;
  vec4 color;
  uint materialIndex;
  uint meshIndex;
};

layout(std430, binding = 0) readonly buffer IData {
  InstanceData instances[];
} idata;

layout(location = 0) out V2F {
  vec4 color;
  vec2 uv;
  vec3 normal;
  vec3 tangent;
  vec3 bitangent;
  flat uint materialIndex;
} v2f;

void main() {
  InstanceData instance = idata.instances[gl_DrawID];

  vec4 worldPosition = instance.modelMatrix * vec4(position, 1.0);

  gl_Position = cam.viewProjectionMatrix * worldPosition;

  mat3 nMat = mat3(instance.modelMatrix);

  v2f.color = instance.color * color;
  v2f.uv = vec2(u, v);
  v2f.normal = normalize(nMat * normal);
  v2f.tangent = normalize(nMat * tangent.xyz);
  v2f.bitangent = normalize(cross(v2f.tangent, v2f.normal) * tangent.w);
  v2f.materialIndex = instance.materialIndex;
}
