#version 460

layout(location = 0) in V2F {
  vec2 uv;
  vec3 viewDir;
} v2f;

layout(binding = 0) uniform sampler2D albedoTex;
layout(binding = 1) uniform sampler2D normalTex;
layout(binding = 2) uniform sampler2D emissiveAoTex;
layout(binding = 3) uniform sampler2D metallicRoughnessTex;
layout(binding = 4) uniform sampler2D depthTex;
layout(binding = 5) uniform sampler2D diffuseTex;
layout(binding = 6) uniform sampler2D specularTex;

layout(location = 0) out vec4 frag;

const float AMBIENT = 0.1;

void main() {
  vec3 albedo = texture(albedoTex, v2f.uv).rgb;
  vec3 diffuse = texture(diffuseTex, v2f.uv).rgb;
  vec3 specular = texture(specularTex, v2f.uv).rgb;

  frag.rgb = albedo * AMBIENT;
  frag.rgb += albedo * diffuse;
  frag.rgb += specular;
  frag.a = 1.0;
}
