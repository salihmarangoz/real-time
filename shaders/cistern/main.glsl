// The cistern's picture: hall, water, the drop or crown, fog. No temporal state, no denoiser.
// A special picture that looks into the hall along rays of its own defines NO_MAIN, includes this file for radiance() and brings its own
// aaSetup() and sampleAt(); pc.more is the address of its parameters. It fills P.mistTex itself, or sets it to -1: then every ray marches.
#include "scene.glsl"
#include "shade.glsl"
layout(push_constant, scalar) uniform PC { ParamBuf b; int hdr, depth, id; PU list; uint64_t more; } pc;

vec3 source(vec3 o, vec3 d, float t, float delay, bool late, float base) {     // the light itself: a small ball with a soft edge; late: seen by way of water, so as old as the way is long; base: the way to o
  vec3 lo = P.L - o; float s = dot(lo, d); if (s < 0 || s > t + P.srcRadius) return vec3(0); float b = length(lo - d * s), w = max(P.srcRadius, (base + s) * pxAngle * (.8 * UNIT)); return waveAt(P.wave, delay + (late ? s : 0.) + .01, .05) * exp(-sq(b / w)) * sq(P.srcRadius / w) / sq(P.srcRadius) * .32 * P.srcGain;
}
vec3 glint(vec3 o, vec3 d, float t, float base) {                     // the call: one point
  vec3 lo = P.glint.xyz - o; float s = dot(lo, d); if (P.glint.w <= 0 || s < 0 || s > t + .05) return vec3(0); return vec3(.88, .95, 1) * P.glint.w * exp(-sq(length(lo - d * s) / ((base + s) * P.ty / 450)));
}
vec3 bedOf(vec3 c) { return P.bed < 1 ? P.bed * mix(vec3(.72, .95, 1.20) * lum(c), c, .4) : c; }          // the floor through the water; where a shot asks for less of it, it is slate and not green
vec2 pixel;
struct Seg { vec3 o, d, T; float delay; bool late, inside; };
#ifndef LATE
#define LATE true                                      // what the still water mirrors is as old as the way from there is long
#endif
#ifndef FLOOR
#define FLOOR                                          // a factor for what is seen of the pool's floor
#endif
#ifdef DRIPS
#define MIRROR .01                                     // the floor is dark: water moves on the screen as the lamps do that it mirrors, so that they stay points
#else
#define MIRROR .3                                      // from this share on it moves as what it mirrors
#endif

vec3 radiance(vec3 o, vec3 d, float jit, out float z, out uint id) {
  id = 0u; bool viaWater = false; Seg st[6]; int n = 1, done = 0; st[0] = Seg(o, d, vec3(1), 0, false, false); vec3 L = vec3(0); z = 1e30; float fpBase = 0;
  while (n > 0 && done < 14) {
    Seg s = st[--n]; done++; bool first = done == 1; if (first) fpBase = enter(s.o, s.d);
    Hit h = trace(s.o, s.d, first ? .002 : 1e-4, 250., 3u); if (first && solid(h, s.d)) { z = fpBase; id = aaId(62u, vec3(0, 1, 0)); return L; }
    vec3 p = s.o + s.d * h.t; if (first && h.kind != NONE) z = fpBase + h.t; float fp = (fpBase + h.t) * pxAngle; if (first) { fpBase += h.t; viaWater = h.kind == PLANE; id = aaId(h.kind == HALL ? 1u + h.mat + 4u * (h.seed >> 28) : uint(h.kind) + 60u, h.nb); } else if (done == 2 && viaWater && s.late) { if (lum(s.T) > MIRROR) z = fpBase + h.t; id = aaId(64u + h.mat + 4u * (h.seed >> 29), h.nb); }
#ifdef RAIN
    if (first) { vec4 R = rain(pixel, s.o, s.d, 0, h.t, 0, z); L += R.rgb; s.T *= R.a; }
    if (!s.inside) { L += s.T * beam(s.o, s.d, h.t); if (h.kind == NONE && s.d.y > 0 && length(s.o.xz + s.d.xz * (TOPY - s.o.y) / s.d.y) < WELLR) L += s.T * mouth(s.o, s.d); }
#endif
    if (s.inside) { s.T *= exp(-h.t * vec3(.9, .28, .20) * P.waterMeshR * 3.); if (P.dropR > 0) L += s.T * source(s.o, s.d, h.t, s.delay, s.late, fpBase); }
    else {
      L += s.T * (first ? mistAt(pixel, s.o, s.d, h.t, jit) : fog(s.o, s.d, h.t, s.delay, s.late, FOG_N, jit)); { float base = first ? fpBase - h.t : fpBase; L += s.T * (source(s.o, s.d, h.t, s.delay, s.late, base) + glint(s.o, s.d, h.t, base)); }
#ifdef DRIPS
      if (!first) L += s.T * dripFog(s.o, s.d, h.t, s.delay, s.late);
      L += s.T * (dripPoints(s.o, s.d, h.t, s.delay, s.late));
#endif
    }
    float delay = s.late ? s.delay + h.t * (s.inside ? IOR : 1.) : s.delay;
    if (h.kind == NONE) continue;
    if (h.kind == HALL) { L += s.T * shade(h, p, s.d, delay, fp); if (sunlit && done <= 2) id ^= 0x80000000u; continue; }
    if (h.kind == PLANE && !s.inside) {                 // still water
      vec3 nn = h.n; if (dot(nn, s.d) > -.004) nn = normalize(nn - s.d * (dot(nn, s.d) + .01)); float c = -dot(nn, s.d), F = fresnel(c, IOR); vec3 r = reflect(s.d, nn); r.y = max(r.y, .003); r = normalize(r); vec3 q = refract(s.d, nn, 1 / IOR);
#ifdef RAIN
      if (first) { float zz = 1e9; L += s.T * F * rain(pixel, p, vec3(r.x, -r.y, r.z), 1, 1e3, rainRough(p.xz, fp), zz).rgb; }
#endif
      if (P.bare == 0 && F * lum(s.T) > .004 && n < 5) st[n++] = Seg(p + vec3(0, .0005, 0), r, s.T * F, delay, LATE, false);
      vec3 To = s.T * (1 - F); if (lum(To) > .01 && done < 6) { Hit g = trace(p - vec3(0, .001, 0), q, 0, 60., 1u); vec3 pg = p + q * g.t; if (g.kind == HALL) L += FLOOR To * bedOf(exp(-g.t * vec3(1.6, .75, .85)) * shade(g, pg, q, delay + g.t * IOR, fp + g.t * pxAngle)); }
      continue;
    }
    // the moving water: a real dielectric
    vec3 nn = h.n; bool enter = dot(s.d, h.ng) < 0; if (!enter) nn = -nn; if (dot(nn, s.d) > -.01) nn = normalize(nn - s.d * (dot(nn, s.d) + .02)); float c = -dot(nn, s.d); vec3 r = reflect(s.d, nn), q = refract(s.d, nn, enter ? 1 / IOR : IOR); bool tir = dot(q, q) < .5; float F = tir ? 1. : fresnel(enter ? c : sqrt(max(0., 1 - IOR * IOR * (1 - c * c))), IOR); vec3 gn = enter ? h.ng : -h.ng;
    if (F * lum(s.T) > (tir ? .01 : .02) && n < 5) { if (dot(r, gn) < .001) r = normalize(r + gn * (.002 - dot(r, gn))); st[n++] = Seg(p + gn * 2e-5, r, s.T * F, delay, true, s.inside); }
    if (!tir && n < 6) st[n++] = Seg(p - gn * 2e-5, q, s.T * (1 - F), delay, true, enter);
  }
#ifdef RAIN
  if (rainFine > .3 * lum(L)) id = 255u << 24;          // edges.comp leaves these out
#endif
  return L;
}
#ifndef NO_MAIN
void aaSetup() { P = pc.b.p; pxAngle = 2 * P.ty / P.h; }
vec3 sampleAt(vec2 px, float rnd, out float z, out uint id) {
  pixel = px; vec2 q = px / vec2(P.w, P.h) * 2 - 1; vec3 dir = P.fwd + P.right * q.x * P.tx - P.up * q.y * P.ty; float l = length(dir); vec3 c = radiance(P.pos, dir / l, rnd, z, id); z /= l; return c;
}
#define AA_FRAME P.frame
#define AA_SHOW (P.spare != 0)
#define AA_W P.w
#define AA_H P.h
#define AA_HDR pc.hdr
#define AA_DEPTH pc.depth
#define AA_ID pc.id
#define AA_LIST pc.list
#define AA_EXPOSURE P.exposure
#include "aa.glsl"
#endif
