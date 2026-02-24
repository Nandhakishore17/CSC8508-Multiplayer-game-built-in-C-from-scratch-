#version 460

#extension GL_ARB_bindless_texture : require

#include "glsl/maths.glsl"
#include "glsl/lighting/common.glsl"
#include "glsl/camMats.glsl"

layout(location = 0) in V2F {
  flat vec3 lightPos;
  flat float lightRadius;
  flat vec3 color;
  flat float lightIntensity;
} v2f;

layout(std430, binding = 1) readonly buffer Textures {
  uvec2 t[];
} textures;

layout(location = 0) out vec4 diffuse;
layout(location = 1) out vec4 specular;

layout(binding = 0) uniform sampler2D albedoTexture;
layout(binding = 1) uniform sampler2D normalTexture;
layout(binding = 2) uniform sampler2D emissiveAoTexture;
layout(binding = 3) uniform sampler2D metallicRoughnessTexture;
layout(binding = 4) uniform sampler2D depthTexture;

void main() {
  vec2 uv = gl_FragCoord.xy / cam.resolution;

  vec4 albedoSample = texture(albedoTexture, uv);
  vec3 normalSample = texture(normalTexture, uv).xyz;
  vec2 metallicRoughnessSample = texture(metallicRoughnessTexture, uv).rg;
  float depth = texture(depthTexture, uv).r;

  vec3 ndc = vec3(uv, depth) * 2.0 - 1.0;
  vec4 invClip = cam.invViewProjectionMatrix * vec4(ndc, 1.0);
  vec3 world = invClip.xyz / invClip.w;

  vec3 toLight = v2f.lightPos - world;

  float dist = length(toLight);

  float atten = 1.0 - clamp(dist / v2f.lightRadius, 0.0, 1.0);

  diffuse = vec4(world, 1.0);
  specular = vec4(toLight, 1.0);

  return;

  if (atten == 0.0) {
    discard;
  }

  vec3 radiance = v2f.color * v2f.lightIntensity * atten;

  vec3 normal = normalize(normalSample);

  vec3 incident = normalize(toLight);
  vec3 viewDir = normalize(cam.invViewMatrix[3].xyz - world);
  vec3 halfDir = normalize(incident + viewDir);

  float metallic = metallicRoughnessSample.r;
  float roughness = metallicRoughnessSample.g;

  vec3 F0 = mix(vec3(0.04), albedoSample.rgb, metallic);

  float NDF = DistributionGGX(normal, halfDir, roughness);
  float G = GeometrySmith(normal, viewDir, incident, roughness);
  vec3 F = fresnelSchlick(clamp(dot(halfDir, viewDir), 0.0, 1.0), F0);

  vec3 kS = F;
  vec3 kD = vec3(1.0) - kS;
  kD *= 1.0 - metallic;

  vec3 numerator = NDF * G * F;
  float denominator = 4.0 * max(dot(normal, viewDir), 0.0) * max(dot(normal, incident), 0.0) + 0.001;

  vec3 specularBRDF = numerator / denominator;

  float NdotL = max(dot(normal, incident), 0.0);

  specular = vec4(specularBRDF * radiance * NdotL, 1.0);

  vec3 adjusted = kD * albedoSample.rgb / PI;
  diffuse = vec4(adjusted * radiance * NdotL, 1.0);
}
