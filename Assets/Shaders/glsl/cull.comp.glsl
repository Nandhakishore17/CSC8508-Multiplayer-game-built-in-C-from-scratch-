#version 460

layout(std140, binding = 0) uniform CameraUniforms {
  mat4 projectionMatrix;
  mat4 viewMatrix;
  mat4 viewProjectionMatrix;

  mat4 invProjectionMatrix;
  mat4 invViewMatrix;
  mat4 invViewProjectionMatrix;
} cam;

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

  vec4 localMin = vec4(data.minBounds, 1.0);
  vec4 localMax = vec4(data.maxBounds, 1.0);

  vec4 worldMin = instance.modelMatrix * localMin;
  vec4 worldMax = instance.modelMatrix * localMax;

  vec4 clipMin = cam.viewProjectionMatrix * worldMin;
  vec4 clipMax = cam.viewProjectionMatrix * worldMax;

  vec2 ndcMin = clipMin.xy / clipMin.w;
  vec2 ndcMax = clipMax.xy / clipMax.w;

  if (ndcMax.x < -1.0 || ndcMin.x > 1.0 || ndcMax.y < -1.0 || ndcMin.y > 1.0) {
    DrawElementsIndirectCommand cmd;
    cmd.count = 0;
    cmd.instanceCount = 0;
    cmd.firstIndex = 0;
    cmd.baseVertex = 0;
    cmd.baseInstance = 0;
    drawCommands[instanceIndex] = cmd;
    return;
  }

  DrawElementsIndirectCommand cmd;
  cmd.count = data.indexCount;
  cmd.instanceCount = 1;
  cmd.firstIndex = data.firstIndex;
  cmd.baseVertex = data.firstVertex;
  cmd.baseInstance = 0;

  drawCommands[instanceIndex] = cmd;
}
