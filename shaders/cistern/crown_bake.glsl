// Bakes the crown's projection. The source sends a fine, regular grid of rays through the water: a real dielectric, with one
// reflection at most at places where it isn't total (pc.refl: at which interface; 0: none). Four neighbouring rays that met
// the same interfaces span a cell, whose light is spread evenly over the quad they reach (exact areas), so magnified light stays smooth
// and folds just add up; where neighbours took different routes, more rays are sent, colour by colour, and drawn as points if need be. Every ray exists
// for red and for violet; the colours between lie between the two.
#include "scene.glsl"
#include "gobo.glsl"
#include "crown_mesh.glsl"
#ifdef RIPPLE                                          // the splash of bars 32-40: the lamp is under water, and capillary waves run over everything (splash_ripple.glsl)
#include "splash_ripple.glsl"
#define ROUGH(o, d, h) rippled(h, o + d * h.t, d)
const float FAR = 48; const int MOST = 5;             // so many texels may red and violet be apart, and so many colours (2^MOST) lie between them
#else
#define ROUGH(o, d, h)
const float FAR = 8; const int MOST = 3;
#endif
layout(local_size_x = 8, local_size_y = 8) in;
layout(push_constant, scalar) uniform PC { CVBuf cv; IdxBuf ci; PV4 spec; vec3 L; float box; int tlas, acc, n, res, refl; float nRed, nViolet, open; int wet; vec4 rip; int row; } pc;     // spec: rgb weight and place between red and violet, for 1, 2, 4, 8, 16 (32) samples; open: share of the light that meets no water, so that the folds outshine the plain field; wet: 1: the lamp is under water; rip: RIP of splash_ripple.glsl; row: the first row of groups, so that a fine grid can be done in pieces
struct Ray { vec2 uv; float w; uint hash; float len; };
Ray path(vec3 d, float ior) {
  vec3 o = pc.L; Ray r = Ray(vec2(0), 1, 0u, 0); int k = 0; bool inside = pc.wet != 0;
  for (int i = 0; i < 20; i++) {
    CHit h; if (!crownHit(pc.tlas, pc.cv, pc.ci, pc.box, o, d, 0, 10., h)) { if (inside || d.y < 0 || (pc.refl > 0 && k < pc.refl)) r.w = 0; r.uv = hemiE(d); return r; }
    ROUGH(o, d, h);
    float c = -dot(h.n, d), eta = h.enter ? 1 / ior : ior, s2 = eta * eta * (1 - c * c); bool tir = s2 >= 1; float F = tir ? 1. : fresnel(h.enter ? c : sqrt(1 - s2), ior); bool back = tir || ++k == pc.refl;
    vec3 p = o + d * h.t; r.len += h.t * smoothstep(4., 20., h.curv);          // for finding jumps; not to the flat pool, whose distance changes fast at grazing angles
    if (back) { r.w *= F; d = reflect(d, h.n); float g = dot(d, h.ng); if (g < .002) d = normalize(d + h.ng * (.004 - g)); o = p + h.ng * 1e-6; }
    else { r.w *= 1 - F; d = refract(d, h.n, eta); float g = dot(d, h.ng); if (g > -.002) d = normalize(d - h.ng * (g + .004)); o = p - h.ng * 1e-6; inside = h.enter; }
    r.hash = pcg(r.hash + (back ? 2u : 1u)); if (r.w < 1e-4) { r.w = 0; return r; }
  }
  r.w = 0; return r;
}
void splat(vec2 uv, vec3 f) {
  vec2 t = uv * pc.res - .5; ivec2 i = ivec2(floor(t)); vec2 a = t - vec2(i);
  for (int k = 0; k < 4; k++) { ivec2 o = ivec2(k & 1, k >> 1), q = i + o; if (any(lessThan(q, ivec2(0))) || any(greaterThanEqual(q, ivec2(pc.res)))) continue; vec2 m = mix(1 - a, a, vec2(o)); float w = m.x * m.y; for (int c = 0; c < 3; c++) if (f[c] * w > 0) imageAtomicAdd(I2AR[pc.acc], ivec3(q, c), f[c] * w); }
}
// Light f spread evenly over the quad a b c d: every texel gets exactly the share that lies in it, so that cells side by side make an even field, without any pattern
float ramp(float y) { return y <= 0 ? 0. : y < 1 ? .5 * y * y : y - .5; }                   // integral of clamp(y, 0, 1)
float under(vec2 a, vec2 b) {                                                                // signed area below the edge a b within the unit square
  float xa = clamp(a.x, 0., 1.), xb = clamp(b.x, 0., 1.); if (xa == xb) return 0; float k = (b.y - a.y) / (b.x - a.x), ya = a.y + (xa - a.x) * k, yb = a.y + (xb - a.x) * k;
  return (xb - xa) * (abs(yb - ya) < 1e-3 ? clamp((ya + yb) * .5, 0., 1.) : (ramp(yb) - ramp(ya)) / (yb - ya));
}
void fill(vec2 a, vec2 b, vec2 c, vec2 d, vec3 f) {
  a *= pc.res; b *= pc.res; c *= pc.res; d *= pc.res; vec2 lo = floor(min(min(a, b), min(c, d))), hi = max(max(a, b), max(c, d)); ivec2 o = ivec2(lo), n = ivec2(floor(hi - lo)) + 1; float A = .5 * abs((c.x - a.x) * (d.y - b.y) - (c.y - a.y) * (d.x - b.x));
  if (A < 1e-5) { f *= .25; splat(a / pc.res, f); splat(b / pc.res, f); splat(c / pc.res, f); splat(d / pc.res, f); return; }
  a -= lo; b -= lo; c -= lo; d -= lo; f /= A;
  for (int y = 0; y < n.y; y++) for (int x = 0; x < n.x; x++) {
    ivec2 q = o + ivec2(x, y); if (any(lessThan(q, ivec2(0))) || any(greaterThanEqual(q, ivec2(pc.res)))) continue;
    vec2 t = vec2(x, y); float s = abs(under(a - t, b - t) + under(b - t, c - t) + under(c - t, d - t) + under(d - t, a - t)); for (int k = 0; k < 3; k++) if (f[k] * s > 0) imageAtomicAdd(I2AR[pc.acc], ivec3(q, k), f[k] * s); }
}
void cell(vec2 a, vec2 b, vec2 c, vec2 d, vec3 f) {                                       // corners row by row; a cell on a fold is twisted: two triangles
  vec2 e0 = b - a, e1 = d - b, e2 = c - d, e3 = a - c; vec4 turn = vec4(e0.x * e1.y - e0.y * e1.x, e1.x * e2.y - e1.y * e2.x, e2.x * e3.y - e2.y * e3.x, e3.x * e0.y - e3.y * e0.x);
  if (all(greaterThan(turn, vec4(0))) || all(lessThan(turn, vec4(0)))) fill(a, b, d, c, f); else { fill(a, b, c, c, f * .5); fill(b, d, c, c, f * .5); }
}
shared Ray S[2][64];
void main() {
#ifdef RIPPLE
  RIP = pc.rip;
#endif
  ivec2 base = ivec2(gl_WorkGroupID.xy + uvec2(0, pc.row)) * 7, l = ivec2(gl_LocalInvocationID.xy), c = base + l; int li = int(gl_LocalInvocationIndex); vec2 uv = clamp(vec2(c) / pc.n, 1e-5, 1 - 1e-5);
  if (all(lessThanEqual(c, ivec2(pc.n)))) { vec3 d = hemiD(uv); S[0][li] = path(d, pc.nRed); S[1][li] = path(d, pc.nViolet); }
  barrier(); if (l.x == 7 || l.y == 7 || c.x >= pc.n || c.y >= pc.n) return;
  vec2 mid = (vec2(c) + .5) / pc.n; float flux = hemiO(hemiD(mid)) / sq(float(pc.n)); int id[4] = int[4](li, li + 1, li + 8, li + 9); vec2 a[4], b[4]; float w = 0, ext = 0, disp = 0, len = 0; bool same = true; uint h = S[0][li].hash; bool any_ = false;
  for (int k = 0; k < 4; k++) { Ray r = S[0][id[k]], v = S[1][id[k]]; a[k] = r.uv; b[k] = v.uv; w += .125 * (r.w + v.w); same = same && r.hash == h && v.hash == h && (r.w > 0) == (S[0][li].w > 0) && (v.w > 0) == (S[0][li].w > 0); any_ = any_ || r.w > 0 || v.w > 0; disp = max(disp, length(r.uv - v.uv)); ext = max(ext, max(length(r.uv - a[0]), length(v.uv - b[0]))); len = max(len, abs(r.len - S[0][li].len)); }
  if (!any_) return; if (same && h == 0u) flux *= pc.open; ext = max(ext, max(length(a[1] - a[2]), length(b[1] - b[2]))) * pc.res; disp *= pc.res; if (ext > 90 || disp > FAR || len > 1.5e-3) same = false;          // red and violet far apart: the colours between don't lie evenly any more
  if (same) {
    int m = 1 << clamp(int(ceil(log2(max(disp, .01)))), 0, MOST); for (int j = 0; j < m; j++) { vec4 s = pc.spec.v[m - 1 + j]; cell(mix(a[0], b[0], s.w), mix(a[1], b[1], s.w), mix(a[2], b[2], s.w), mix(a[3], b[3], s.w), s.rgb * (flux * w)); }
  } else {                                               // colour by colour: at the critical angle red still gets out while violet is thrown back
    flux = hemiO(hemiD(mid)) / sq(float(pc.n)); seed(uvec3(c, pc.refl)); const int m = 16, P = 4;
    for (int j = 0; j < m; j++) {
      vec4 s = pc.spec.v[m - 1 + j]; float ior = mix(pc.nRed, pc.nViolet, s.w); Ray q[4]; bool one = true; w = 0;
      for (int k = 0; k < 4; k++) { q[k] = path(hemiD(clamp(vec2(c + ivec2(k & 1, k >> 1)) / pc.n, 1e-5, 1 - 1e-5)), ior); w += .25 * q[k].w; one = one && q[k].hash == q[0].hash && (q[k].w > 0) == (q[0].w > 0) && abs(q[k].len - q[0].len) < 1.5e-3 && length(q[k].uv - q[0].uv) * pc.res < 90; }
      if (one) { if (w > 0) cell(q[0].uv, q[1].uv, q[2].uv, q[3].uv, s.rgb * (flux * w * (q[0].hash == 0u ? pc.open : 1.))); continue; }
      for (int k = 0; k < P; k++) { Ray r = path(hemiD((vec2(c) + (vec2(k & 1, k >> 1) + rnd2()) * .5) / pc.n), ior); if (r.w > 0) splat(r.uv, s.rgb * (flux * r.w * (r.hash == 0u ? pc.open : 1.) / P)); } }
  }
}
