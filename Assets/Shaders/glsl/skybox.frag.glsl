#version 460

#include "glsl/camMats.glsl"

layout(binding = DEPTH_BIND_POINT) uniform sampler2D depthTex;
layout(binding = SKYBOX_BIND_POINT) uniform samplerCube skybox;
layout(location = 0) in V2F {
  vec2 uv;
  vec3 viewDir;
} v2f;

layout(location = 0) out vec4 frag;

void main() {
  float depth = texture(depthTex, v2f.uv).r;

  if (depth != 1.0) {
    discard;
  }

  vec3 sky = texture(skybox, normalize(v2f.viewDir)).rgb;

  // Mild exposure control to keep sky colors natural
  float exposure = 1.0;
  sky = vec3(1.0) - exp(-sky * exposure);

  // sRGB to linear
  sky = pow(sky, vec3(2.2));

  frag = vec4(sky, 1.0);
}
