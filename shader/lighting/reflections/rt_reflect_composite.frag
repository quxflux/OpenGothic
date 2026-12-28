#version 450

#extension GL_GOOGLE_include_directive : enable

#include "lighting/tonemapping.glsl"
#include "scene.glsl"
#include "common.glsl"

layout(binding = 0, std140) uniform UboScene { SceneDesc scene; };
layout(binding = 1) uniform sampler2D  gbufDiffuse;
layout(binding = 2) uniform usampler2D gbufNormal;
layout(binding = 3) uniform sampler2D  depth;
layout(binding = 4) uniform sampler2D  reflection;

layout(location = 0) out vec4 outColor;

void main() {
  const ivec2 frag = ivec2(gl_FragCoord.xy);
  const vec4  diff = texelFetch(gbufDiffuse, frag, 0);
  const vec3  refl = texelFetch(reflection,  frag, 0).rgb;
  float rough = 0;
  bool  metal = false;
  const bool  water    = isGBufWater(diff.a);
  const float strength = water ? 1.0 : decodeReflectivity(diff.a, rough, metal);
  if(strength<=0.0 || refl==vec3(0))
    discard;

  const float z    = texelFetch(depth, frag, 0).r;
  const vec2  uv   = gl_FragCoord.xy*scene.screenResInv;
  const vec4  pos4 = scene.viewProjectInv*vec4(uv*2.0 - 1.0, z, 1.0);
  const vec3  view = normalize(pos4.xyz/pos4.w - scene.camPos);
  const vec3  n    = normalFetch(gbufNormal, frag);

  if(water) {
    vec3 r = reflect(view, n);
    r.y = max(r.y, 0.0);
    outColor = vec4(refl * WaterAlbedo * fresnel(normalize(r), n, IorWater), 0.0);
    return;
    }

  // Schlick fresnel. Textures hold diffuse colour, which is dark for metals: keep only its hue as metal F0
  const vec3  albedo = textureAlbedo(diff.rgb);
  const vec3  tint   = albedo/max(max(albedo.r, max(albedo.g, albedo.b)), 1e-3);
  const vec3  f0     = metal ? tint*0.6 : vec3(0.04);
  const float cosT   = clamp(dot(-view, n), 0.0, 1.0);
  const vec3  k      = (f0 + (1.0 - f0)*pow(1.0 - cosT, 5.0)) * strength;
  // energy conserving: what is reflected is no longer diffusely lit
  outColor = vec4(refl * k, max(k.r, max(k.g, k.b)));
  }
