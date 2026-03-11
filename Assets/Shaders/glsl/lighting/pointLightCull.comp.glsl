#version 460

#include "glsl/bindings.h"

struct InstanceData {
  mat4 modelMatrix;
  vec4 color;
  uint materialIndex;
  uint meshIndex;
  vec2 padding;
};

layout(binding = SHADOW_MATRIX_BIND_POINT) readonly buffer ShadowMatrixBuffer {
  mat4 shadowMatrices[];
};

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

layout(std430, binding = INSTANCE_BIND_POINT) readonly buffer InstanceDataBuffer {
  InstanceData instances[];
};

struct MeshData {
  vec3 minBounds;
  uint indexCount;
  vec3 maxBounds;
  uint firstIndex;
  vec3 padding;
  uint firstVertex;
};

layout(std430, binding = MESH_DATA_BIND_POINT) readonly buffer MeshDataBuffer {
  MeshData meshData[];
};

struct DrawElementsIndirectCommand {
  uint count;
  uint instanceCount;
  uint firstIndex;
  uint baseVertex;
  uint baseInstance;
};

layout(std430, binding = INDIRECT_DRAW_BIND_POINT) buffer IndirectDrawBuffer {
  DrawElementsIndirectCommand drawCommands[];
};

layout(local_size_x = 10, local_size_y = 64) in;

layout(location = 0) uniform uint pointLightCount;
layout(location = 1) uniform uint instanceCount;
layout(location = 2) uniform uint startIndex;

void wipeDrawCall(uint instanceIndex) {
  DrawElementsIndirectCommand cmd;
  cmd.count = 0;
  cmd.instanceCount = 0;
  cmd.firstIndex = 0;
  cmd.baseVertex = 0;
  cmd.baseInstance = 0;
  drawCommands[instanceIndex] = cmd;
}

void main() {
  uint lightIndex = gl_GlobalInvocationID.x;
  uint instanceIndex = gl_GlobalInvocationID.y;

  uint globalIndex = lightIndex * instanceCount + instanceIndex + startIndex;

  if (lightIndex >= pointLightCount || instanceIndex >= instanceCount) {
    return;
  }

  InstanceData instance = instances[instanceIndex];
  PointLightData light = lights[lightIndex];

  if (instance.meshIndex == ~0u) {
    return;
  }

  MeshData data = meshData[instance.meshIndex];
  mat3 rotScale = mat3(instance.modelMatrix);

  vec3 xCol = rotScale[0];
  vec3 yCol = rotScale[1];
  vec3 zCol = rotScale[2];

  vec3 scale = vec3(length(xCol), length(yCol), length(zCol));

  float maxScale = max(max(scale.x, scale.y), scale.z);

  vec3 modelCenter = data.minBounds + (data.maxBounds - data.minBounds) * 0.5;
  vec3 center = (instance.modelMatrix * vec4(modelCenter, 1.0)).xyz;

  vec3 maxExtent = max(abs(data.minBounds), abs(data.maxBounds));
  float radius = length(maxExtent) * maxScale;

  vec3 toLight = light.position - center;

  // Check if the center of the bounding sphere is within the light's radius
  bool intersects = length(toLight) <= light.radius;

  vec3 lightDir = normalize(toLight);

  vec3 closestDir = lightDir * radius;

  vec3 closestPoint = center + closestDir;

  // Check if the closest point on the bounding sphere to the light is within the light's radius
  intersects = intersects || length(closestPoint - light.position) <= light.radius;

  if (!intersects) {
    wipeDrawCall(globalIndex);
    return;
  }

  DrawElementsIndirectCommand cmd;
  cmd.count = data.indexCount;
  cmd.instanceCount = 1;
  cmd.firstIndex = data.firstIndex;
  cmd.baseVertex = data.firstVertex;
  cmd.baseInstance = instanceIndex;

  drawCommands[globalIndex] = cmd;
}
