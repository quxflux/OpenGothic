#version 450

layout(binding = 0) uniform sampler2D motion;

layout(location = 0) in vec2 inUV;

layout(location = 0) out vec4 outColor;

void main() {
  const vec2  mv      = texelFetch(motion, ivec2(gl_FragCoord.xy), 0).xy;
  const vec2  px      = mv * vec2(textureSize(motion, 0));
  const float invalid = all(greaterThanEqual(mv, vec2(2.0))) ? 1.0 : 0.0;
  // red/green: horizontal/vertical motion, saturates at 16px; blue: no history
  outColor = vec4(clamp(abs(px)/16.0, 0.0, 1.0) * (1.0-invalid), invalid, 1.0);
  }
