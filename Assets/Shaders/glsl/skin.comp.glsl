#version 460

#include "glsl/bindings.h"

struct MeshData {
  vec3 minBounds;
  uint indexCount;
  vec3 maxBounds;
  uint firstIndex;
  vec3 padding;
  uint firstVertex;
};

struct SkinJob {
  uint vertexReadIndex;
  uint skinReadIndex;
  uint vertexWriteIndex;
  uint jointReadIndex;
  uint vertexCount;
};

struct Vertex {
  vec3 position;
  float u;
  vec4 colour;
  vec3 normal;
  float v;
  vec4 tangent;
};

struct SkinData {
  vec4 skinWeights;
  ivec4 skinIndices;
};

layout(std430, binding = MESH_DATA_BIND_POINT) readonly buffer MeshDataBuffer {
  MeshData meshData[];
};

layout(std430, binding = SKIN_JOB_BIND_POINT) readonly buffer SkinJobBuffer {
  SkinJob skinJobs[];
};

layout(std430, binding = VERTEX_BIND_POINT) buffer VertexBuffer {
  Vertex vertices[];
};

layout(std430, binding = SKIN_DATA_BIND_POINT) readonly buffer SkinDataBuffer {
  SkinData skinData[];
};

layout(std430, binding = JOINT_BIND_POINT) readonly buffer JointBuffer {
  mat4 joints[];
};

layout(local_size_x = 64, local_size_y = 1) in;

void main() {
  uint vertexIndex = gl_GlobalInvocationID.x;
  uint jobIndex = gl_GlobalInvocationID.y;

  SkinJob job = skinJobs[jobIndex];

  if (vertexIndex >= job.vertexCount) {
    return;
  }

  uint readIndex = job.vertexReadIndex + vertexIndex;
  uint skinDataIndex = job.skinReadIndex + vertexIndex;
  uint writeIndex = job.vertexWriteIndex + vertexIndex;

  Vertex vertex = vertices[readIndex];
  SkinData skin = skinData[skinDataIndex];

  vec4 local = vec4(vertex.position, 1.0);
  vec4 skeletal = vec4(0.0);

  for (uint i = 0; i < 4; i++) {
    uint jointIndex = skin.skinIndices[i] + job.jointReadIndex;
    float weight = skin.skinWeights[i];

    mat4 joint = joints[jointIndex];

    skeletal += joint * local * weight;
  }

  vertex.position = skeletal.xyz;

  vertices[writeIndex] = vertex;
}
