// The crown in macro: water as a real dielectric, every pixel a tree of refracted and reflected rays.
#include "crown_field.glsl"
#include "lamps.glsl"
vec3 lampsAt(vec3 o, vec3 d, float wide) { vec3 L = vec3(0); if (M.lampSize > 0) for (int i = 0; i < 3; i++) L += lampDisc(i, M.lamp[i].xyz - o, d, M.lamp[i].w, M.lampSize, wide, M.right, M.up); return L; }          // the three laser lamps, 51.3-52
// Every ray is a narrow cone, one pixel wide at the start and spread further by each curved surface; what is seen through it is averaged over its width, so that small bright things don't flicker
vec3 lamp(vec3 o, vec3 d, float t, float late, float slope, float wide, float ang) {      // the source itself: a small ball with a soft edge
  vec3 lo = M.L - o; float s = dot(lo, d); if (s < 0 || s > t + M.srcR) return vec3(0); float b = length(lo - d * s), w = max(M.srcR, (wide + ang * s) * .7); if (b > 3 * w) return vec3(0); return waveAt(M.wave, late + s * slope, .0002) * exp(-sq(b / w) * 1.5) * sq(M.srcR / w) * M.srcGain;
}
layout(push_constant, scalar) uniform PC { MacroBuf b; int hdr, depth, id; PU list; } pc;
vec3 strip(vec3 d, float ang) { float x = dot(d.xz, vec2(-M.strip.y, M.strip.x)), w = max(M.strip.z, ang * .7); return dot(d.xz, M.strip.xy) < 0 ? vec3(0) : vec3(.78, .92, 1.08) * M.strip.w * M.strip.z / w * exp(-sq(x / w)) * smoothstep(-.02, .45, d.y) * smoothstep(1., .55, d.y); }
bool inBall(vec4 a, vec3 o) { return a.w > 0 && length(o - a.xyz) < a.w; }
void ballHit(vec4 a, vec3 o, vec3 d, bool within, inout bool ok, inout CHit h) {      // a round drop, exact
  if (a.w <= 0) return; vec3 v = o - a.xyz; float b = dot(v, d), D = b * b - dot(v, v) + sq(a.w); if (D <= 0) return; D = sqrt(D); float t = within ? D - b : -b - D; if (t < 1e-7 || t >= h.t) return; ok = true; h.t = t; h.enter = !within; h.curv = 1 / a.w; h.n = h.ng = normalize(v + d * t) * (within ? -1. : 1.);
}
#ifdef EDGE
const float CONE = .4; const int FEW = 2;              // one of eight rays through this pixel
#else
const float CONE = 1; const int FEW = 1;
#endif
struct Seg { vec3 o, d, T; float opt; bool inside, late, outer; float wide, ang, gloss; };          // late: behind a mirror, so what is seen there is old by the way from there; outer: from the outside of a surface; wide, ang: the cone, metres and radians; gloss: M.gloss, but for the flat pool at most 3, or it would show columns that are dark themselves
vec3 radiance(vec3 o, vec3 d, vec2 uv, float ior, float jit, out float z, out uint id) {
  Seg st[8]; int n = 1, done = 0; st[0] = Seg(o, d, vec3(1), 0, false, false, false, 0, pxA * CONE, 1); vec3 L = vec3(0), n0 = vec3(0, 1, 0); z = 1e30; float len = 0; uint sig = 0u; bool last = false;      // sig: what the ray straight through the water met, so that edges seen through it are found too
  while (n > 0 && done < 22) {
    Seg s = st[--n]; bool first = done++ == 0, ok = false, within = s.inside && inBall(M.ball, s.o), falls = s.inside && inBall(M.falls, s.o); CHit h; h.t = 1; if (!within && !falls) ok = crownHit(M.tlas, M.cv, M.ci, M.box, s.o, s.d, first ? .001 : 0., 1., h); if (!falls) ballHit(M.ball, s.o, s.d, within, ok, h); if (!within) ballHit(M.falls, s.o, s.d, falls, ok, h); float t = ok ? h.t : 1.; if (first) { len = t; n0 = h.n; if (ok) z = t; else last = true; }
    if (!last) { sig = (sig * 5u + (ok ? 1u + uint(h.enter) : 0u)) % 251u; last = !ok || done > 5; }
    float foot = s.wide + s.ang * t, ni = s.inside ? ior : 1., slope = s.late ? ni : 0.;
    if (first && !s.inside && M.light >= 0) { ivec3 g = textureSize(T3[M.air], 0); L += tex3l(M.air, CLAMP, vec3(uv, (airK(t) * (g.z - 1) + .5) / g.z), 0).rgb; } else if (!within) L += s.T * glow(s.o, s.d, t, s.opt, slope, s.inside, jit, max(s.T.r, max(s.T.g, s.T.b)) > .1 ? 7 : 2);          // a faint branch: few steps are enough
    if (M.ball.w > 0 && !first && done <= 5 && (within || !s.inside) && max(s.T.r, max(s.T.g, s.T.b)) > .03) L += s.T * bowGlow(s.o, s.d, t, s.opt, slope, within, (within ? 32 : M.bowNear > 2.2 ? 24 : 48) / FEW, .045, jit);          // on the first segment: crown_bow.comp. Behind the drop the way is long and the edges are sharp
    L += s.T * lamp(s.o, s.d, t, s.opt, slope, s.wide, s.ang);
    if (first && M.glint.w > 0) { vec3 v = M.glint.xyz - s.o; float a = dot(v, s.d); if (a > 0) L += vec3(.88, .95, 1) * M.glint.w * exp(-sq(length(v - s.d * a) / (a * pxA * 2.6))); }
    if (!ok) { if (!s.inside) L += s.T * (envAt(s.d, first ? M.envBlur : max(s.ang, M.envBlur * .25)) * (s.late ? mix(1., s.gloss, smoothstep(0., .12, s.d.y)) : 1.) + (s.outer ? strip(s.d, s.ang) : vec3(0)) + lampsAt(s.o, s.d, first ? 0. : s.ang)); continue; }
    if (s.inside) s.T *= exp(-t * vec3(14, 5, 4)); vec3 p = s.o + s.d * t; float opt = s.opt + slope * t;
    float c = -dot(h.n, s.d), eta = h.enter ? 1 / ior : ior, s2 = eta * eta * (1 - c * c); bool tir = s2 >= 1; float F = tir ? 1. : fresnel(h.enter ? c : sqrt(1 - s2), ior), lt = max(s.T.r, max(s.T.g, s.T.b));
    if (F * lt > (tir ? .015 : .012) && n < 7) { vec3 r = reflect(s.d, h.n); float g = dot(r, h.ng); if (g < .002) r = normalize(r + h.ng * (.004 - g)); st[n++] = Seg(p + h.ng * 1e-6, r, s.T * F, opt, s.inside, true, h.enter, foot, s.ang + 2 * h.curv * foot, max(s.gloss, mix(min(M.gloss, 3.), M.gloss, max(smoothstep(.002, .005, p.y), smoothstep(.99, .95, abs(h.n.y)))))); }
    if (!tir && (1 - F) * lt > .012 && n < 8) { vec3 q = refract(s.d, h.n, eta); float g = dot(q, h.ng); if (g > -.002) q = normalize(q - h.ng * (g + .004)); st[n++] = Seg(p - h.ng * 1e-6, q, s.T * (1 - F), opt, h.enter, s.late, false, foot, s.ang * eta + abs(1 - eta) * h.curv * foot, s.gloss); }
  }
  id = .5 * M.lens.x * abs(M.lens.y - 1 / z) > 3 * pxA ? AA_BLURRED : aaId(1u + sig, n0); return L;      // more than 3 pixels out of focus: the blur does the antialiasing
}
void aaSetup() { M = pc.b.m; pxA = 2 * M.ty / M.h; }
vec3 sampleAt(vec2 px, float rnd, out float z, out uint id) {
  vec2 q = px / vec2(M.w, M.h) * 2 - 1; vec3 dir = M.fwd + M.right * q.x * M.tx - M.up * q.y * M.ty; float l = length(dir); vec3 c = radiance(M.pos, dir / l, px / vec2(M.w, M.h), IOR, rnd, z, id); z /= l; return c;
}
#define AA_MORE 5
#define AA_BUDGET .6
#define AA_COC(z) (.5 * M.lens.x * (M.lens.y - 1 / (z)) / pxA)
#define AA_FRAME M.frame
#define AA_SHOW (M.show != 0)
#define AA_W M.w
#define AA_H M.h
#define AA_HDR pc.hdr
#define AA_DEPTH pc.depth
#define AA_ID pc.id
#define AA_LIST pc.list
#define AA_EXPOSURE M.exposure
#include "aa.glsl"
