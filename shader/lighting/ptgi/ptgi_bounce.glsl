#ifndef PTGI_BOUNCE_GLSL
#define PTGI_BOUNCE_GLSL

// Late include: expects `scene`, the depth buffer as `depth` and last frame's path traced GI as `prevGi`.

// Indirect light at a ray hit. Where the hit is visible on screen, reuse the GI found there in the previous
// frame, so bounce light builds up over frames; elsewhere use the GI around the ray origin, which sees
// similar surroundings (dark in a cave, bright outdoors).
vec3 indirectAtHit(vec3 pos, ivec2 originGiTexel) {
  const vec4 clip = scene.viewProject*vec4(pos, 1.0);
  const vec2 uv   = (clip.xy/max(clip.w, 1e-5))*0.5 + 0.5;
  if(clip.w>0.0 && all(greaterThanEqual(uv, vec2(0))) && all(lessThan(uv, vec2(1)))) {
    const float z = texelFetch(depth, ivec2(uv*vec2(textureSize(depth, 0))), 0).r;
    if(abs(linearDepth(z, scene.clipInfo) - clip.w) <= 0.05*clip.w)
      return texelFetch(prevGi, ivec2(uv*vec2(textureSize(prevGi, 0))), 0).rgb;
    }
  return texelFetch(prevGi, clamp(originGiTexel, ivec2(0), textureSize(prevGi, 0) - 1), 0).rgb;
  }

#endif
