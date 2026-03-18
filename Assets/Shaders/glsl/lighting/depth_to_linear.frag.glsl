#version 460 core

layout(location = 0) in V2F {
  vec4 fragPos;
  flat vec3 lightPos;
  flat float radius;
} IN;

void main() {
  float lightDistance = length(IN.fragPos.xyz - IN.lightPos);

  lightDistance = lightDistance / IN.radius;

  gl_FragDepth = lightDistance;
}

