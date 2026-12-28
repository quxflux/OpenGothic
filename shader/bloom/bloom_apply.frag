#version 450

layout(push_constant, std430) uniform Push {
  float strength;
  float levelsInv;
  } push;
layout(binding = 0) uniform sampler2D bloom;

layout(location = 0) in vec2 inUV;

layout(location = 0) out vec4 outColor;

// added on top: the input is thresholded, so only bright light sources glow
void main() {
  const vec3 b = textureLod(bloom, inUV, 0).rgb*push.levelsInv;
  outColor = vec4(b*push.strength, 0.0);
  }
