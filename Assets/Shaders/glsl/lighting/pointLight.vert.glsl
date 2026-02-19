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
  vec3 position;
  float radius;
  vec3 color;
  float intensity;
};

layout(std430, binding = 0) readonly buffer IData {
  InstanceData instances[];
} idata;

layout(location = 0) out V2F {
  flat vec3 lightPos;
  flat float lightRadius;
  flat vec3 color;
  flat float lightIntensity;
} v2f;

void main() {
  InstanceData instance = idata.instances[gl_InstanceID];

  vec3 scaledPosition = position * instance.radius;
  vec4 worldPosition = vec4(instance.position + scaledPosition, 1.f);

  gl_Position = cam.viewProjectionMatrix * worldPosition;

  v2f.lightPos = instance.position;
  v2f.lightRadius = instance.radius;
  v2f.color = instance.color;
  v2f.lightIntensity = instance.intensity;
}
