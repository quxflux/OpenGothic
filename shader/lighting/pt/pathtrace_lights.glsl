#ifndef PATHTRACE_LIGHTS_GLSL
#define PATHTRACE_LIGHTS_GLSL

// Late include: expects the lights tree as `bvhData` and the TLAS bindings of rt_common.glsl

float lightIntensityPT(const vec3 normal, const float distance, const vec3 ldir, const float lightRange) {
  if(distance<=0.0)
    return 0;

  const float normalizedDistance = lightRange / distance;
  const float falloff            = (normalizedDistance * normalizedDistance);
  const float lambert            = max(0.0, -dot(ldir, normal));

  return lambert * falloff * 0.25;
  }

vec3 randomizeRay(vec3 ray, float off, inout Random rngState) {
#if !defined(SOFT_SHADOW)
  return ray;
#else
  // https://www.shadertoy.com/view/3sfBWs
  const vec2 blueNoiseInDisk[64] = vec2[64](
      vec2(0.478712,0.875764),
      vec2(-0.337956,-0.793959),
      vec2(-0.955259,-0.028164),
      vec2(0.864527,0.325689),
      vec2(0.209342,-0.395657),
      vec2(-0.106779,0.672585),
      vec2(0.156213,0.235113),
      vec2(-0.413644,-0.082856),
      vec2(-0.415667,0.323909),
      vec2(0.141896,-0.939980),
      vec2(0.954932,-0.182516),
      vec2(-0.766184,0.410799),
      vec2(-0.434912,-0.458845),
      vec2(0.415242,-0.078724),
      vec2(0.728335,-0.491777),
      vec2(-0.058086,-0.066401),
      vec2(0.202990,0.686837),
      vec2(-0.808362,-0.556402),
      vec2(0.507386,-0.640839),
      vec2(-0.723494,-0.229240),
      vec2(0.489740,0.317826),
      vec2(-0.622663,0.765301),
      vec2(-0.010640,0.929347),
      vec2(0.663146,0.647618),
      vec2(-0.096674,-0.413835),
      vec2(0.525945,-0.321063),
      vec2(-0.122533,0.366019),
      vec2(0.195235,-0.687983),
      vec2(-0.563203,0.098748),
      vec2(0.418563,0.561335),
      vec2(-0.378595,0.800367),
      vec2(0.826922,0.001024),
      vec2(-0.085372,-0.766651),
      vec2(-0.921920,0.183673),
      vec2(-0.590008,-0.721799),
      vec2(0.167751,-0.164393),
      vec2(0.032961,-0.562530),
      vec2(0.632900,-0.107059),
      vec2(-0.464080,0.569669),
      vec2(-0.173676,-0.958758),
      vec2(-0.242648,-0.234303),
      vec2(-0.275362,0.157163),
      vec2(0.382295,-0.795131),
      vec2(0.562955,0.115562),
      vec2(0.190586,0.470121),
      vec2(0.770764,-0.297576),
      vec2(0.237281,0.931050),
      vec2(-0.666642,-0.455871),
      vec2(-0.905649,-0.298379),
      vec2(0.339520,0.157829),
      vec2(0.701438,-0.704100),
      vec2(-0.062758,0.160346),
      vec2(-0.220674,0.957141),
      vec2(0.642692,0.432706),
      vec2(-0.773390,-0.015272),
      vec2(-0.671467,0.246880),
      vec2(0.158051,0.062859),
      vec2(0.806009,0.527232),
      vec2(-0.057620,-0.247071),
      vec2(0.333436,-0.516710),
      vec2(-0.550658,-0.315773),
      vec2(-0.652078,0.589846),
      vec2(0.008818,0.530556),
      vec2(-0.210004,0.519896)
      );

  // get a blue noise sample position
  vec2 samplePos = blueNoiseInDisk[wangHash(rngState.state)%blueNoiseInDisk.length()];
  samplePos *= off; //tan(angle);

  vec3  r  = normalize(vec3(0,0,1) + vec3(samplePos,0));

  vec3  uu = normalize( cross( ray, vec3(0.0,1.0,1.0) ) );
  vec3  vv = normalize( cross( uu, ray ) );

  return vec3( r.x*uu + r.y*vv + r.z*ray );
#endif
  }

float sampleDirectLight(vec3 norm, vec3 rayOrigin, vec3 rayDirection, bool shadowed, float softAngle, inout Random rngState) {
  vec3  shRay = randomizeRay(rayDirection, tan(softAngle), rngState);
  float lamb  = max(dot(norm, rayDirection), 0);
  if(!shadowed || lamb==0)
    return lamb;

  float shadow = rayQueryProceedShadow(rayOrigin, shRay, rngState);
  // float shadow = shadowFactor(rayOrigin);
  return (lamb * shadow);
  }

float samplePointLight(vec3 norm, vec3 rayOrigin, vec3 lightPos, float range, bool shadowed, float softAngle, inout Random rngState) {
  const vec3    ldir         = lightPos - rayOrigin;
  const float   dirLength    = length(ldir);
  const vec3    rayDirection = ldir/dirLength;
  const vec3    shRay        = randomizeRay(rayDirection, 0.0375, rngState);

  const float   intensity    = lightIntensityPT(norm, dirLength, -rayDirection, range);
  if(!shadowed || intensity<=0)
    return 0;

  float rayDistance = dirLength - range*0.0375; //NOTE: padding of ~3%, in case if light inside wall
  if(rayDistance<=0)
    return intensity;

  float shadow = rayQueryProceedShadow(rayOrigin, shRay, rayDistance, rngState);
  return (intensity * shadow);
  }

vec3 sampleLocalLight(vec3 norm, vec3 rayOrigin, inout Random rngState) {
  float pdf  = 1.0;
  float key  = randf(rngState);
  uint  node = 0 | BVH_BoxNode;

  while(true) {
    const uint type = bvhGetNodeType(node);
    if(type==BVH_LightNode) {
      // light
      break;
      }
    if(type!=BVH_BoxNode) {
      // something else
      return vec3(0);
      }

    const PTreeNode n      = bvhData.node[node & 0x0FFFFFFF];
    const float     wLeft  = bvhLightsNodeWeight(rayOrigin, norm, n.centerL, n.weightL);
    const float     wRight = bvhLightsNodeWeight(rayOrigin, norm, n.centerR, n.weightR);
    const float     pLeft  = wLeft /(wLeft + wRight);
    const float     pRight = wRight/(wLeft + wRight);
    if(key < pLeft) {
      pdf *= pLeft;
      node = n.ptrL;
      key = key/pLeft;
      } else {
      pdf *= pRight;
      node = n.ptrR;
      key = (key-pLeft)/pRight;
      }
    }

  // light
  PTreeNode n         = bvhData.node[node & 0x0FFFFFFF];
  vec3      color     = n.centerR;
  float     intensity = samplePointLight(norm, rayOrigin, n.centerL, n.weightR, true, 0, rngState);
  if(pdf < 0.001)
    return vec3(0); // numerically unstable + fireflys
  return (intensity * color) / pdf;
  }

#endif
