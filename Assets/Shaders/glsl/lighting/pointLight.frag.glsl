#version 460

#extension GL_ARB_bindless_texture : require

layout(std140, binding = 0) uniform CameraUniforms {
  mat4 projectionMatrix;
  mat4 viewMatrix;
  mat4 viewProjectionMatrix;

  mat4 invProjectionMatrix;
  mat4 invViewMatrix;
  mat4 invViewProjectionMatrix;
  vec2 resolution;
} cam;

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

const float PI = 3.14159265359;

layout(binding = 0) uniform sampler2D albedoTexture;
layout(binding = 1) uniform sampler2D normalTexture;
layout(binding = 2) uniform sampler2D materialTexture;
layout(binding = 3) uniform sampler2D depthTexture;

void main() {
  vec2 uv = gl_FragCoord.xy / cam.resolution;

  float depth = texture(depthTexture, uv).r;

  vec3 ndc = vec3(uv * 2.0 - 1.0, depth);
  vec4 invClip = cam.invViewProjectionMatrix * vec4(ndc, 1.0);
  vec3 world = invClip.xyz / invClip.w;

  float dist = length(v2f.lightPos - world);

  float atten = 1.0 - clamp(dist / v2f.lightRadius, 0.0, 1.0);

  specular = vec4(atten, dist, depth, 1.0);

  if (atten == 0.0) {
    discard;
  }
  vec4 normalSample = texture(normalTexture, uv);

  vec3 camPos = (cam.invViewMatrix[3]).xyz;

  vec3 incident = normalize(world - v2f.lightPos);
  vec3 viewDir = normalize(camPos - world);
  vec3 halfDir = normalize(incident + viewDir);

  vec3 radiance = v2f.color * v2f.lightIntensity * atten;

  vec3 normal = normalize(normalSample.xyz);

  float lambert = clamp(dot(normal, incident), 0.0, 1.0);
  float rFactor = clamp(dot(halfDir, normal), 0.0, 1.0);
  float specFactor = pow(rFactor, 60.0);

  diffuse = vec4(radiance * lambert, 1.0);
  specular = vec4(radiance * specFactor * 0.33, 1.0);
}
