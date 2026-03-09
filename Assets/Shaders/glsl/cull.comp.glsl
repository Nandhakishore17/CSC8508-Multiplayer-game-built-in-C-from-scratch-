#version 460

#include "glsl/camMats.glsl"

struct InstanceData {
  mat4 modelMatrix;
  vec4 color;
  uint materialIndex;
  uint meshIndex;
  vec2 padding;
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

layout(location = 1) uniform uint instanceCount;
layout(location = 2) uniform uint camCount;

struct Plane {
  vec3 normal;
  float d;
};

Plane makePlane(vec3 normal, float d) {
  float length = length(normal);
  Plane plane;
  plane.normal = normal / length;
  plane.d = d / length;
  return plane;
}

struct Frustum {
  /// Right, left, top, bottom, far, near
  Plane planes[6];
};

Frustum getFrustum(in mat4 viewProj) {
  vec3 x = vec3(viewProj[0][0], viewProj[1][0], viewProj[2][0]);
  vec3 y = vec3(viewProj[0][1], viewProj[1][1], viewProj[2][1]);
  vec3 z = vec3(viewProj[0][2], viewProj[1][2], viewProj[2][2]);
  vec3 w = vec3(viewProj[0][3], viewProj[1][3], viewProj[2][3]);

  float d = viewProj[3][3];
  float xd = viewProj[3][0];
  float yd = viewProj[3][1];
  float zd = viewProj[3][2];

  Frustum frustum;
  frustum.planes[0] = makePlane(w - x, d - xd);
  frustum.planes[1] = makePlane(w + x, d + xd);
  frustum.planes[2] = makePlane(w - y, d - yd);
  frustum.planes[3] = makePlane(w + y, d + yd);
  frustum.planes[4] = makePlane(w - z, d - zd);
  frustum.planes[5] = makePlane(w + z, d + zd);

  return frustum;
}

float signedDistanceToPlane(vec3 point, Plane plane) {
  return dot(plane.normal, point) + plane.d;
}

bool sphereInPlane(vec3 center, float radius, Plane plane) {
  return signedDistanceToPlane(center, plane) >= -radius;
}

bool sphereInFrustum(vec3 center, float radius, Frustum frustum) {
  for (int i = 0; i < 6; ++i) {
    if (!sphereInPlane(center, radius, frustum.planes[i])) {
      return false;
    }
  }
  return true;
}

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
  uint cIndex = gl_GlobalInvocationID.x;
  uint instanceIndex = gl_GlobalInvocationID.y;

  uint globalIndex = cIndex * instanceCount + instanceIndex;

  if (camIndex >= camCount || instanceIndex >= instanceCount) {
    return;
  }

  InstanceData instance = instances[instanceIndex];

  if (instance.meshIndex == ~0u) {
    wipeDrawCall(globalIndex);
    return;
  }

  Camera cam = getCamera(cIndex);

  Frustum frustum = getFrustum(cam.viewProjectionMatrix);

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

  if (!sphereInFrustum(center, radius, frustum)) {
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
