#version 450

#extension GL_GOOGLE_include_directive    : enable
#extension GL_ARB_separate_shader_objects : enable
#extension GL_EXT_samplerless_texture_functions : enable

#include "lighting/tonemapping.glsl"
#include "lighting/specular.glsl"
#include "scene.glsl"
#include "common.glsl"

layout(binding  = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1)         uniform texture2D   gbufDiffuse;
layout(binding = 2)         uniform utexture2D  gbufNormal;
layout(binding = 3)         uniform texture2D   depth;
layout(binding = 4)         uniform texture2D   shadowmask;
layout(binding = 5)         uniform texture2D   directLight;

layout(location = 0) out vec4 outColor;

float lambert(vec3 normal) {
  return max(0.0, dot(scene.sunDir,normal));
  }

void main() {
  outColor = vec4(0,0,0, 1);

  const ivec2 fragCoord = ivec2(gl_FragCoord.xy);

  const vec4  diff        = texelFetch(gbufDiffuse, fragCoord, 0);
  const float shadow      = texelFetch(shadowmask,  fragCoord, 0).r;
  const vec3  localLights = texelFetch(directLight, min(fragCoord, textureSize(directLight, 0)-1), 0).rgb;
  const float light       = 1;

  const vec3  illuminance = scene.sunColor * light * shadow;
  const vec3  linear      = textureAlbedo(diff.rgb);
  const float z           = texelFetch(depth, fragCoord, 0).r;
  const vec2  ndc         = (vec2(fragCoord) + 0.5)/vec2(textureSize(depth, 0))*2.0 - 1.0;
  const vec4  pos         = scene.viewProjectLwcInv*vec4(ndc, z, 1.0);
  const vec3  normal      = normalFetch(gbufNormal, fragCoord);
  const vec3  spec        = specularBrdf(diff, normal, -normalize(pos.xyz/pos.w), scene.sunDir);
  const vec3  luminance   = (linear * Fd_Lambert + spec) * illuminance;

  const vec3  local       = linear * localLights;

  outColor = vec4(luminance * scene.exposure + local * max(1.0, scene.exposure), 1);
  }
