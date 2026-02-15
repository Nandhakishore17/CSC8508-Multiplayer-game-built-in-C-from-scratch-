#version 460

layout(location = 0) in V2F {
  vec4 color;
  vec2 uv;
  vec3 normal;
  vec4 tangent;
} v2f;

layout(location = 0) out vec4 colour;

layout(location = 8) uniform vec4 color = vec4(1.f, 1.f, 1.f, 1.f);
layout(location = 9) uniform vec3 lightDir = vec3(0.f, -1.f, 0.f);
layout(location = 10) uniform vec3 lightColor = vec3(1.f, 1.f, 1.f);

void main() {
  vec3 N = normalize(v2f.normal);
  vec3 L = normalize(-lightDir);

  float diff = max(dot(N, L), 0.0);

  vec3 ambient = 0.15 * lightColor;
  vec3 diffuse = diff * lightColor;

  vec4 baseColor = v2f.color * color;
  colour = vec4(baseColor.rgb * (ambient + diffuse), baseColor.a);
}
