#version 460

layout(location = 0) in vec3 v_texCoord;

layout(location = 0) out vec4 colour;

layout(binding = 0) uniform samplerCube skybox;

void main() {
  vec3 sky = texture(skybox, v_texCoord).rgb;

  // Mild exposure control to keep sky colors natural
  float exposure = 1.0;
  sky = vec3(1.0) - exp(-sky * exposure);

  colour = vec4(sky, 1.0);
}
