#version 460

#include "glsl/bindings.h"
#include "glsl/gBuffersTextures.glsl"
#include "glsl/lightTextures.glsl"

layout(location = 0) in V2F {
  vec2 uv;
  vec3 viewDir;
} v2f;


layout(location = 0) out vec4 frag;

const float AMBIENT = 0.1;

void main() {
  vec3 albedo = texture(albedoTexture, v2f.uv).rgb;
  vec3 diffuse = texture(diffuseTexture, v2f.uv).rgb;
  vec3 specular = texture(specularTexture, v2f.uv).rgb;

  frag.rgb = albedo * AMBIENT;
  frag.rgb += albedo * diffuse;
  frag.rgb += specular;
  frag.a = 1.0;
}
