#version 460
#extension GL_ARB_separate_shader_objects       : enable
#extension GL_GOOGLE_include_directive          : enable
#extension GL_EXT_samplerless_texture_functions : enable


#include "lighting/tonemapping.glsl"
#include "lighting/purkinje_shift.glsl"
#include "scene.glsl"
#include "common.glsl"

layout(binding  = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding  = 1) uniform texture2D  gbufDiffuse;
layout(binding  = 2) uniform usampler2D gbufNormal;
#if defined(SURFEL_GI)
layout(binding  = 3) uniform sampler2D  surfGi;
#elif !defined(MICRORENDERING)
layout(binding  = 3) uniform texture2D  irradiance;
#endif
#if defined(SSAO)
layout(binding  = 4) uniform sampler2D  ssao;
#endif

#if defined(MICRORENDERING)
#include "lighting/microrendering/microrendering.glsl"

layout(binding = 3, std430) readonly buffer b3 { uint numProbes; probe probes[]; };
layout(binding = 5, std430) readonly buffer b5 { uint surfelBins[]; };
layout(binding = 6, std430) readonly buffer b6 { SurfelArrayHeader surfelHeader; surfel surfels[]; };
layout(binding = 7) uniform sampler2D depth;

#include "lighting/microrendering/final_gather.glsl"
#endif

#if defined(PATH_TRACED_GI)
layout(binding = 5) uniform sampler2D gi;
layout(binding = 6) uniform sampler2D giDepth;
layout(binding = 7) uniform sampler2D depth;
#endif

layout(location = 0) out vec4 outColor;

vec2 uv = gl_FragCoord.xy*scene.screenResInv;

#if defined(SSAO)
float textureSsao() { return textureLod(ssao, uv, 0).r; }
#else
float textureSsao() { return 1; }
#endif

#if !defined(SURFEL_GI) && !defined(MICRORENDERING)
vec3 skyIrradiance(vec3 n) {
  ivec3 d;
  d.x = n.x>=0 ? 1 : 0;
  d.y = n.y>=0 ? 1 : 0;
  d.z = n.z>=0 ? 1 : 0;

  n = n*n;

  vec3 ret = vec3(0);
  ret += texelFetch(irradiance, ivec2(0,d.x), 0).rgb * n.x;
  ret += texelFetch(irradiance, ivec2(1,d.y), 0).rgb * n.y;
  ret += texelFetch(irradiance, ivec2(2,d.z), 0).rgb * n.z;

  return ret;
  }
#endif

float grayscale(vec3 color) {
  return dot(color, vec3(0.2125, 0.7154, 0.0721));
  }

#if defined(PATH_TRACED_GI)
// half resolution GI to full resolution: bilinear weights, damped where the depth differs
vec3 pathTracedGi(ivec2 fragCoord) {
  const float d  = linearDepth(texelFetch(depth, fragCoord, 0).r, scene.clipInfo);
  const vec2  hp = (vec2(fragCoord) + 0.5)*0.5 - 0.5;
  const ivec2 b  = ivec2(floor(hp));
  const vec2  f  = hp - vec2(b);
  const ivec2 sz = textureSize(gi, 0);

  vec3  sum  = vec3(0);
  float wsum = 0;
  for(int i=0; i<4; ++i) {
    const ivec2 o  = ivec2(i & 1, i >> 1);
    const ivec2 q  = clamp(b + o, ivec2(0), sz - 1);
    const float bw = (o.x==0 ? 1.0 - f.x : f.x)*(o.y==0 ? 1.0 - f.y : f.y);
    const float dq = texelFetch(giDepth, q, 0).r;
    const float w  = bw*(dq>0.0 ? exp(-abs(dq - d)/(0.05*d)) : 0.0) + bw*1e-4;
    sum  += texelFetch(gi, q, 0).rgb*w;
    wsum += w;
    }
  return sum/wsum;
  }
#endif

vec3 luminance(ivec2 fragCoord, vec3 norm) {
#if defined(PATH_TRACED_GI)
  return pathTracedGi(fragCoord);
#elif defined(SURFEL_GI)
  vec3 ambient = textureLod(surfGi, uv, 0).rgb;
  return ambient;
#elif defined(MICRORENDERING)
  vec3 ambient = finalGather(fragCoord, norm);
  return ambient;
#else
  vec3 ambient = scene.ambient;
  vec3 sky     = skyIrradiance(norm);

  vec3 ret  = vec3(0);
  ret += ambient;
  ret += sky*0.8;
  ret += (norm.y*0.25+0.75) * NightAmbient * Fd_Lambert;
  return ret;
#endif
  }

void main() {
  const ivec2 fragCoord = ivec2(gl_FragCoord.xy);

  const vec3  diff = texelFetch(gbufDiffuse, fragCoord, 0).rgb;
  const vec3  norm = normalFetch(gbufNormal, fragCoord);

  // const vec3  linear = vec3(1);
  const vec3  linear = textureAlbedo(diff);
  const float ao     = textureSsao();

  vec3 color = linear;
  color *= luminance(fragCoord, norm);
#if defined(SURFEL_GI)
  //NOTE: pre-exposed already
  color *= ao;
#else
  color *= ao;
  color *= scene.exposure;
#endif

  outColor = vec4(color, 1);
  // outColor = vec4(vec3(ao), 0);
  // outColor = vec4(linear, 0);
  // outColor = vec4(srgbEncode(linear), 0);
  }
