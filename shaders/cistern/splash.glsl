// The drop (bars 32-40): the hall, and in it, seen from a hand's breadth away, the splash whose light runs over it. Water as a real dielectric (as in crown.glsl), and what leaves it goes on into the hall: straight views by rays of
// their own, everything that curved water spreads from a map of the hall around the splash (crown_env.comp).
#define NO_MAIN
#define FOG_N 14
#define GRAZE .020                                     // the carved column in raking light: without these two the mesh's steps show as teeth
#define FACET h.n
#define MARBLE mix(1., .42, smoothstep(12., 45., P.pos.y))          // from far above one sees the star first, then the grid of columns
#define LATE false                                     // the camera's own delay is left out, so mirror images beat together with the hall
#define FLOOR vec3(.05, .09, .13) *                      // the lamp burns in the water, but the picture is above it
#include "main.glsl"
#include "crown_mesh.glsl"
#include "splash_ripple.glsl"
struct Water {                                         // matches Water in splash.cpp
  CVBuf v; IdxBuf i; vec3 lamp; float box; vec3 lo, hi; int tlas, env; float srcR, srcGain, milk, gloss, rim, hit; vec4 rip;          // env: the hall around it, -1: the splash is not in the picture; lamp: where it burns; box: half size of the mesh, the water beyond is flat; lo, hi: the crown and its drops; srcR, srcGain: the lamp's radius and brightness; milk: how much the water scatters; gloss: brightness of the hall in mirrors; rim: how its edges shine: light that runs up inside the wall comes out where the water is strongly curved, as at the edge of a pane of glass; hit: the flash when the lamp falls in, a point so bright that the lens glares
};
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer WaterBuf { Water w; };
Water W; vec3 GLOW;                                   // how brightly the splash itself shines: the lamp's light, drawn together so that it burns out on no note and is never quite gone
#ifdef EDGE
const float CONE = .4;                                 // one of eight rays through this pixel
#else
const float CONE = 1;
#endif
const float NEAR = .30, FAINT = .07;                   // so far around the splash the water belongs to it; weight of a piece of light that isn't followed all the way

vec3 envAt(vec3 d, float ang) { d.y = max(d.y, 0.); return tex2l(W.env, CLAMP, hemiE(d), log2(max(ang, 1e-6) / sqrt(hemiO(d)) * float(textureSize(T2[W.env], 0).x))).rgb; }
float phase1(float c) { const float g = .55; return mix(1., (1 - g * g) / pow(1 + g * g - 2 * g * c, 1.5), .6) / (4 * PI); }
// Every ray is a narrow cone, one pixel wide at the start and spread further by each curved surface; what is seen through it is averaged over its width, so that small bright things don't flicker
vec3 lamp(vec3 o, vec3 d, float t, float wide, float ang) {
  vec3 v = W.lamp - o; float s = dot(v, d); if (s < 0 || s > t + W.srcR) return vec3(0); float b = length(v - d * s), w = max(W.srcR, (wide + ang * s) * .7); if (b > 3 * w) return vec3(0); return GLOW * vec3(1, .88, .70) * exp(-sq(b / w) * 1.5) * sq(W.srcR / w) * W.srcGain;
}
// Light that hangs in a piece S of a ray under water, in closed form, as if there were no surfaces
vec3 hang(vec3 o, vec3 d, float S) {
  vec3 v = o - W.lamp; float h = dot(v, d), b = sqrt(max(dot(v, v) - h * h, sq(.0015))), k = asinh((h + S) / b) - asinh(h / b); vec3 q = v + d * clamp(-h, 0., S); return GLOW * (k * W.milk) * exp(-length(q) * vec3(95, 52, 40)) * phase1(dot(normalize(q + 1e-5), -d));
}
// the hall itself. late: seen in a mirror, so as old as the way is long; way: how far it is to o
vec3 hallSeen(vec3 o, vec3 d, bool late, float way, float ang, float jit) {
  Hit h = trace(o, d, 1e-4, 250., 3u); vec3 L = fog(o, d, h.t, 0, late, FOG_N, jit), p = o + d * h.t; if (h.kind == HALL) return L + shade(h, p, d, late ? h.t : 0., (way + h.t) * ang);
  if (h.kind == PLANE) { float c = max(-dot(h.n, d), .004), F = fresnel(c, IOR); vec3 r = reflect(d, h.n); r.y = max(r.y, .003); L += F * envAt(normalize(r), max(ang, .004)); } return L;
}
vec3 leave(vec3 d, float ang) { if (d.y >= 0) return envAt(d, ang); return fresnel(max(-d.y, .004), IOR) * envAt(vec3(d.x, -d.y, d.z), ang); }

bool meets(vec3 o, vec3 d) {                           // the splash, or the water around it in which it is seen?
  if (W.env < 0) return false; vec3 a = (W.lo - o) / d, b = (W.hi - o) / d, m = min(a, b), M = max(a, b); if (max(max(m.x, m.y), max(m.z, 0.)) < min(M.x, min(M.y, M.z))) return true;
  if (d.y > -1e-5) return false; vec2 q = o.xz - d.xz * (o.y / d.y); return dot(q, q) < NEAR * NEAR;
}
struct Piece { vec3 o, d, T; bool inside, late; float way, wide, ang; };          // way: how far it is to o; wide, ang: the cone, metres and radians
vec3 splash(vec3 o, vec3 d, float jit, out float z, out uint id) {
  Piece st[8]; int n = 1, done = 0, real = 0; st[0] = Piece(o, d, vec3(1), false, false, 0, 0, pxAngle * CONE); vec3 L = vec3(0), n0 = vec3(0, 1, 0); z = 1e30; uint sig = 0u; bool last = false;          // sig: what the ray straight through the water met, so that edges seen through it are found too
  while (n > 0 && done < 20) {
    Piece s = st[--n]; const bool first = done++ == 0; CHit h; bool ok = crownHit(W.tlas, W.v, W.i, W.box, s.o, s.d, first ? .001 : 0., first ? 30. : NEAR * 2, h); vec3 p = s.o + s.d * h.t;
    if (first) { if (!ok || max(abs(p.x), abs(p.z)) > NEAR) return radiance(o, d, jit, z, id); z = h.t; n0 = h.n; }
    if (!last) { sig = (sig * 5u + (ok ? 1u + uint(h.enter) : 0u)) % 251u; last = !ok || done > 5; }
    const float t = ok ? h.t : NEAR, foot = s.wide + s.ang * t; L += s.T * lamp(s.o, s.d, t, s.wide, s.ang); if (s.inside) L += s.T * hang(s.o, s.d, t); else if (first && P.fog > 3e-4) { const float far = smoothstep(.5, 1.5, length(P.pos)); if (far < 1) L += fog(s.o, s.d, t, 0., false, MIST_N, jit) * (1 - far); if (far > 0) L += mistAt(pixel, s.o, s.d, t, jit) * far; }          // the half-size mist reaches to what is behind the splash: too much of it for a near eye
    if (!ok) {
      if (s.inside) continue; if (real < 2 && s.ang < 4 * pxAngle && lum(s.T) > .10) { real++; L += s.T * hallSeen(s.o, s.d, LATE && s.late, s.way, s.ang, jit); } else L += s.T * leave(s.d, s.ang) * (s.late ? W.gloss : 1.); continue; }
    if (s.inside) s.T *= exp(-t * vec3(14, 5, 4)); if (h.enter && p.y > .002) L += s.T * mix(vec3(lum(GLOW)), GLOW, .5) * (W.rim * smoothstep(.002, .012, p.y) * pow(1 - max(-dot(h.n, s.d), 0.), mix(5., 2.2, smoothstep(0., .12, foot * h.curv)))); rippled(h, p, s.d);
    const float c = -dot(h.n, s.d), eta = h.enter ? 1 / IOR : IOR, s2 = eta * eta * (1 - c * c), F = s2 >= 1 ? 1. : fresnel(h.enter ? c : sqrt(1 - s2), IOR), lt = max(s.T.r, max(s.T.g, s.T.b)), curv = h.curv;
    // faint pieces that leave the water upwards do not look whether they meet it once more; downwards there is the lamp
    const float a = F * lt, b = (1 - F) * lt; if (a > .012 && n < 7) { vec3 r = reflect(s.d, h.n); float g = dot(r, h.ng), w = s.ang + 2 * curv * foot; if (g < .002) r = normalize(r + h.ng * (.004 - g)); if (!s.inside && a < FAINT && r.y > 0) L += s.T * F * leave(r, w); else st[n++] = Piece(p + h.ng * 1e-6, r, s.T * F, s.inside, true, s.way + t, foot, w); }
    if (s2 < 1 && b > .012 && n < 8) { vec3 q = refract(s.d, h.n, eta); float g = dot(q, h.ng), w = s.ang * eta + abs(1 - eta) * curv * foot; if (g > -.002) q = normalize(q - h.ng * (g + .004)); if (!h.enter && b < FAINT && q.y > 0) L += s.T * (1 - F) * leave(q, w); else st[n++] = Piece(p - h.ng * 1e-6, q, s.T * (1 - F), h.enter, s.late, s.way + t, foot, w); }
  }
  id = aaId(1u + sig, n0); return L;
}
void aaSetup() { P = pc.b.p; W = WaterBuf(pc.more).w; pxAngle = 2 * P.ty / P.h; RIP = W.rip; GLOW = waveAt(P.wave, .02, .05); GLOW *= inversesqrt(max(lum(GLOW), 1e-3) / 20); }
vec3 sampleAt(vec2 px, float rnd, out float z, out uint id) {
  pixel = px; vec2 q = px / vec2(P.w, P.h) * 2 - 1; vec3 dir = P.fwd + P.right * q.x * P.tx - P.up * q.y * P.ty; float l = length(dir); dir /= l; vec3 c = meets(P.pos, dir) ? splash(P.pos, dir, rnd, z, id) : radiance(P.pos, dir, rnd, z, id); if (W.hit > 0) c += vec3(1, .97, .92) * W.hit * exp(-sq(length(cross(dir, vec3(0, .008, 0) - P.pos)) / (P.ty / 90 * length(P.pos)))); if (dir.y > .9) {                                     // through the well one looks into the night, and light from far below catches the lower edges of its bricks. .2: corners of the vault's mesh that stand into it
    const float up = (10.5 - P.pos.y) / dir.y; if (length(P.pos.xz + dir.xz * up) < .62) { id = aaId(z > 20 ? 91u : 90u, vec3(0, 1, 0)); if (z > 20) { const vec2 q = dir.xz / dir.y; c += vec3(.0032, .0072, .0165) * exp(5 * (tex3l(P.noise, REPEAT, vec3(q * 5 + .3, .4), 0).x * .65 + tex3l(P.noise, REPEAT, vec3(q * 13, .7), 0).x * .35 - .5)); } else c *= P.pos.y + z * dir.y > 10.62 ? 4. : .2; } }
  z /= l; return c;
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
