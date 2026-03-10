#version 460

#extension GL_ARB_bindless_texture : require

#include "glsl/bindings.h"

layout(location = 0) in V2F {
  vec4 color;
  vec2 uv;
  vec3 normal;
  vec3 tangent;
  vec3 bitangent;
  flat uint materialIndex;
} v2f;

layout(std430, binding = TEXTURE_BIND_POINT) readonly buffer Textures {
  uvec2 t[];
} textures;

struct MaterialData {
  vec4 albedoColour;
  vec3 emissionColour;

  uint albedo;
  uint bump;
  uint occlusion;
  uint emission;
  uint metallic;

  float metallicFactor;
  float roughnessFactor;
  float alphaCutoff;
  float padding;
};

layout(std430, binding = MATERIAL_BIND_POINT) readonly buffer MaterialBuffer {
  MaterialData materials[];
};

layout(location = 0) out vec4 color;
layout(location = 1) out vec3 normal;
layout(location = 2) out vec4 emissionAo;
layout(location = 3) out vec4 metallicRoughness;

bool isTextureValid(uint index) {
  return index != ~0u;
}

void main() {
  color = v2f.color;
  normal = v2f.normal;
  emissionAo = vec4(0.f, 0.f, 0.f, 1.f);
  metallicRoughness = vec4(1.f, 1.f, 0.f, 1.f);

  if (v2f.materialIndex == ~0u)
    return;

  MaterialData mat = materials[v2f.materialIndex];

  vec4 albedoSample = vec4(1.f);
  vec3 normalSample = vec3(0.f, 0.f, 1.f);
  float occlusionSample = 1.f;
  vec3 emissionSample = vec3(0.f);
  vec2 metallicSample = vec2(1.f, 1.f);

  if (isTextureValid(mat.albedo))
    albedoSample = texture(sampler2D(textures.t[mat.albedo]), v2f.uv);

  if (isTextureValid(mat.bump))
    normalSample = texture(sampler2D(textures.t[mat.bump]), v2f.uv).xyz;

  if (isTextureValid(mat.occlusion))
    occlusionSample = texture(sampler2D(textures.t[mat.occlusion]), v2f.uv).r;

  if (isTextureValid(mat.emission))
    emissionSample = texture(sampler2D(textures.t[mat.emission]), v2f.uv).rgb;

  if (isTextureValid(mat.metallic))
    metallicSample = texture(sampler2D(textures.t[mat.metallic]), v2f.uv).rg;

  color *= albedoSample * mat.albedoColour;

  if (false && color.a < mat.alphaCutoff) {
    discard;
  }

  mat3 TBN = mat3(
      normalize(v2f.tangent),
      normalize(v2f.bitangent),
      normalize(v2f.normal)
    );

  normal = TBN * (normalSample.xyz * 2.f - 1.f);

  emissionAo.rgb = emissionSample.rgb * mat.emissionColour;
  emissionAo.a = occlusionSample;

  metallicRoughness.r = metallicSample.r * mat.metallicFactor;
  metallicRoughness.g = metallicSample.g * mat.roughnessFactor;
}
