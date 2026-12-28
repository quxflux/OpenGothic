#ifndef SPECULAR_GLSL
#define SPECULAR_GLSL

#include "lighting/tonemapping.glsl"
#include "common.glsl"

// Textures hold diffuse colour, which is dark for metals: keep only its hue as metal F0
vec3 specularF0(vec3 albedo, bool metal) {
  const vec3 tint = albedo/max(max(albedo.r, max(albedo.g, albedo.b)), 1e-3);
  return metal ? tint*0.6 : vec3(0.04);
  }

// GGX specular lobe times the reflectivity of the G-buffer material, zero for matte surfaces.
// Multiply by the light's illuminance including N.L, like the diffuse term.
vec3 specularBrdf(vec4 gbufDiff, vec3 normal, vec3 view, vec3 light) {
  float rough = 0;
  bool  metal = false;
  const float strength = decodeReflectivity(gbufDiff.a, rough, metal);
  if(strength<=0.0)
    return vec3(0);

  const vec3  h  = normalize(view + light);
  const float nl = max(dot(normal, light), 0.0);
  const float nv = max(dot(normal, view),  1e-4);
  const float nh = max(dot(normal, h),     0.0);
  const float vh = max(dot(view, h),       0.0);

  const float a  = max(rough*rough, 0.002);
  const float a2 = a*a;
  const float dd = nh*nh*(a2 - 1.0) + 1.0;
  const float d  = a2/(M_PI*dd*dd);
  // height correlated Smith visibility
  const float vv = nl*sqrt(nv*nv*(1.0 - a2) + a2) + nv*sqrt(nl*nl*(1.0 - a2) + a2);
  const float v  = 0.5/max(vv, 1e-5);

  const vec3 f0 = specularF0(textureAlbedo(gbufDiff.rgb), metal);
  const vec3 f  = f0 + (1.0 - f0)*pow(1.0 - vh, 5.0);
  return f*(d*v*strength);
  }

#endif
