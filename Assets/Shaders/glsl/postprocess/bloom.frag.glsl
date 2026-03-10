#version 460

#include "glsl/bindings.h"

layout(location = 0) out vec4 FragColor;

layout(location = 0) in V2F {
  vec2 uv;
  vec3 viewDir;
} v2f;

layout(binding = LIGHT_COMBINE_BIND_POINT) uniform sampler2D uSceneTex;
layout(binding = BLOOM_SOURCE_BIND_POINT) uniform sampler2D uBloomSource;

void main() {
  vec4 sceneColor = texture(uSceneTex, v2f.uv);
  vec4 bloomColor = texture(uBloomSource, v2f.uv);

  vec3 result = mix(sceneColor.rgb, bloomColor.rgb, 0.04);

  // Reinhard tone mapping
  result = result / (result + vec3(1.0));

  FragColor.rgb = result;

  FragColor.rgb = pow(FragColor.rgb, vec3(1.0 / 2.2)); // Linear to sRGB

  FragColor.a = 1.0;
}
