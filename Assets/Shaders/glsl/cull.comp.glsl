#version 460

#include "glsl/camMats.glsl"

struct InstanceData {
  mat4 modelMatrix;
  vec4 color;
  uint materialIndex;
  uint meshIndex;
  vec2 padding;
};

layout(std430, binding = 0) readonly buffer InstanceDataBuffer {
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

layout(std430, binding = 1) readonly buffer MeshDataBuffer {
  MeshData meshData[];
};

struct DrawElementsIndirectCommand {
  uint count;
  uint instanceCount;
  uint firstIndex;
  uint baseVertex;
  uint baseInstance;
};

layout(std430, binding = 2) buffer IndirectDrawBuffer {
  DrawElementsIndirectCommand drawCommands[];
};

layout(local_size_x = 1) in;

void main() {
  uint instanceIndex = gl_GlobalInvocationID.x;
  InstanceData instance = instances[instanceIndex];

  if (instance.meshIndex == ~0u) {
    return;
  }

  MeshData data = meshData[instance.meshIndex];
  vec4 corners[8] = vec4[](
      vec4(data.minBounds, 1.0),
      vec4(data.minBounds.x, data.minBounds.y, data.maxBounds.z, 1.0),
      vec4(data.minBounds.x, data.maxBounds.y, data.minBounds.z, 1.0),
      vec4(data.minBounds.x, data.maxBounds.y, data.maxBounds.z, 1.0),
      vec4(data.maxBounds.x, data.minBounds.y, data.minBounds.z, 1.0),
      vec4(data.maxBounds.x, data.minBounds.y, data.maxBounds.z, 1.0),
      vec4(data.maxBounds.x, data.maxBounds.y, data.minBounds.z, 1.0),
      vec4(data.maxBounds, 1.0));

  uint outOfBounds[6] = uint[](
      0u, 0u, 0u, 0u, 0u, 0u);

  for (int i = 0; i < 8; ++i) {
    vec4 worldMin = instance.modelMatrix * corners[i];
    vec4 worldMax = instance.modelMatrix * corners[i];

    vec4 clipMin = cam.viewProjectionMatrix * worldMin;
    vec4 clipMax = cam.viewProjectionMatrix * worldMax;

    vec3 ndcMin = abs(clipMin.xyz / clipMin.w).xyz;
    vec3 ndcMax = abs(clipMax.xyz / clipMax.w).xyz;

    if (ndcMin.x > 1.0) {
      ++outOfBounds[0];
    }
    if (ndcMin.y > 1.0) {
      ++outOfBounds[1];
    }
    if (ndcMin.z > 1.0) {
      ++outOfBounds[2];
    }
    if (ndcMax.x < -1.0) {
      ++outOfBounds[3];
    }
    if (ndcMax.y < -1.0) {
      ++outOfBounds[4];
    }
    if (ndcMax.z < -1.0) {
      ++outOfBounds[5];
    }
  }

  for (int i = 0; i < 6; ++i) {
    if (outOfBounds[i] == 8) {
      DrawElementsIndirectCommand cmd;
      cmd.count = 0;
      cmd.instanceCount = 0;
      cmd.firstIndex = 0;
      cmd.baseVertex = 0;
      cmd.baseInstance = 0;
      drawCommands[instanceIndex] = cmd;
      return;
    }
  }

  DrawElementsIndirectCommand cmd;
  cmd.count = data.indexCount;
  cmd.instanceCount = 1;
  cmd.firstIndex = data.firstIndex;
  cmd.baseVertex = data.firstVertex;
  cmd.baseInstance = instanceIndex;

  drawCommands[instanceIndex] = cmd;
}
