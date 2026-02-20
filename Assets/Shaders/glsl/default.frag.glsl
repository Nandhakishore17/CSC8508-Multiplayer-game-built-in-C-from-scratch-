#version 460

#extension GL_ARB_bindless_texture : require

layout(location = 0) in V2F {
  vec4 color;
  vec2 uv;
  vec3 normal;
  vec3 tangent;
  vec3 bitangent;
  flat uint materialIndex;
} v2f;

layout(std430, binding = 1) readonly buffer Textures {
  uvec2 t[];
} textures;

struct MaterialData {
  uint albedo;
  uint bump;
  uint occlusion;
  uint emission;
  uint metallic;

  vec4 albedoColour;
  vec3 emissionColour;
  float metallicFactor;
  float roughnessFactor;
  float alphaCutoff;
};

layout(std430, binding = 2) readonly buffer MaterialBuffer {
  MaterialData materials[];
};

layout(location = 0) out vec4 color;
layout(location = 1) out vec3 normal;
layout(location = 2) out vec4 material;

bool isTextureValid(uint index) {
  return index != ~0u;
}

void main() {
  color = v2f.color;
  normal = v2f.normal;
  material = vec4(0.f, 0.f, 0.f, 0.f);

  if (v2f.materialIndex == ~0u)
    return;

  vec4 albedoSample = vec4(1.f);
  vec4 normalSample = vec4(0.f, 0.f, 1.f, 1.f);
  vec4 occlusionSample = vec4(1.f);
  vec4 emissionSample = vec4(0.f);
  vec4 metallicSample = vec4(0.f);

  MaterialData mat = materials[v2f.materialIndex];

  if (isTextureValid(mat.albedo))
    albedoSample = texture(sampler2D(textures.t[mat.albedo]), v2f.uv);

  if (isTextureValid(mat.bump))
    normalSample = texture(sampler2D(textures.t[mat.bump]), v2f.uv);

  if (isTextureValid(mat.occlusion))
    occlusionSample = texture(sampler2D(textures.t[mat.occlusion]), v2f.uv);

  if (isTextureValid(mat.emission))
    emissionSample = texture(sampler2D(textures.t[mat.emission]), v2f.uv);

  if (isTextureValid(mat.metallic))
    metallicSample = texture(sampler2D(textures.t[mat.metallic]), v2f.uv);

  color *= albedoSample * mat.albedoColour;

  if (color.a < mat.alphaCutoff)
    discard;

  mat3 TBN = mat3(
      normalize(v2f.tangent),
      normalize(v2f.bitangent),
      normalize(v2f.normal)
    );

  normal = TBN * (normalSample.xyz * 2.f - 1.f);
}
