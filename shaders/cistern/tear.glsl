// Her tear. Where the water from her cheek runs over the lid it has left a tooth of lime in fifteen hundred years, and from its tip hangs a
// drop of 5 mm that is about to fall: the one that bars 18-22 are in, so its body is that of drop_shape.glsl, with a neck on top.
// Millimetres, origin in the middle of the drop; x: to the right as one sees her in bars 16-18, y: up, z: out of the stone.
#include "drop_shape.glsl"
const vec3 TIP = vec3(0, 5.0, -.3), KNEE = vec3(.3, 8.2, -2.7), ROOT = vec3(0, 14.5, -9.6);
vec3 tearOf(vec3 v) { return vec3(dot(v, HD.R[0]), v.y, dot(v, HD.R[2])); }                          // a direction of the hall in this frame, and back
vec3 tearTo(vec3 v) { return HD.R[0] * v.x + vec3(0, v.y, 0) + HD.R[2] * v.z; }
vec3 tearAt(vec3 q) { return HD.tear + tearTo(q) * 1e-3; }
vec3 tearK;                                              // which way the light goes there
float melt(float a, float b, float k) { float h = max(k - abs(a - b), 0.) / k; return min(a, b) - h * h * k * .25; }
float cone(vec3 p, vec3 a, vec3 b, float ra, float rb) { vec3 u = b - a, v = p - a; float h = sat(dot(v, u) / dot(u, u)); return length(v - u * h) - mix(ra, rb, h); }
float dropD(vec3 p) { float l = max(length(p), 1e-4); float b = l - shapeR(dot(p, tearK) / l); return melt(b, cone(p, vec3(0, mix(2.1, 1.5, HD.neck), 0), TIP + vec3(0, .4, 0), mix(1., 1.55, HD.neck), .74), mix(.5, 1.7, HD.neck)); }
float limeD(vec3 p) { float b = tex3l(P.noise, REPEAT, p * .027 + .4, 0).x - .5, r = sin(p.y * 3.1 + b * 9.); return melt(cone(p, TIP, KNEE, .42, 1.15), cone(p, KNEE, ROOT, 1.15, 3.3), 1.5) + .8 * b * smoothstep(5., 9., p.y) + .05 * r * smoothstep(5., 8., p.y); }
vec3 dropN(vec3 p) { const vec2 k = vec2(1, -1); const float h = .004; return normalize(k.xyy * dropD(p + k.xyy * h) + k.yyx * dropD(p + k.yyx * h) + k.yxy * dropD(p + k.yxy * h) + k.xxx * dropD(p + k.xxx * h)); }
vec3 limeN(vec3 p) { const vec2 k = vec2(1, -1); const float h = .03; return normalize(k.xyy * limeD(p + k.xyy * h) + k.yyx * limeD(p + k.yyx * h) + k.yxy * limeD(p + k.yxy * h) + k.xxx * limeD(p + k.xxx * h)); }
// where a ray from outside meets it within tm metres; lime: the tooth, not the water
bool tearHit(vec3 o, vec3 d, float tm, float fp, out vec3 q, out float t, out bool lime) {
  q = tearOf(o - HD.tear) * 1e3; vec3 u = tearOf(d); const vec3 M = vec3(0, 6, -3); float b = dot(M - q, u), h = dot(M - q, M - q) - b * b; lime = false; t = 0; if (h > sq(13.) || b < 0) return false;
  float a = max(b - sqrt(sq(13.) - h), 0.), e = min(b + sqrt(sq(13.) - h), tm * 1e3), s = a, eps = clamp(fp * 300., .002, .2);
  for (int i = 0; i < 72 && s < e; i++) { vec3 p = q + u * s; float x = dropD(p), y = limeD(p), f = min(x, y); if (f < eps) { lime = y < x; q = p; t = s * 1e-3; return true; } s += f * .85; }
  return false;
}
// the lamp itself, as seen from o in direction d; s: how far the directions within a pixel spread. However small its image is, a pixel gets the light that belongs to it
float lampIn(vec3 o, vec3 d, float s) { vec3 l = P.L - o; float r = length(l), a = sq(P.srcRadius / r), w = a + s * s; return exp(-2 * (1 - dot(d, l / r)) / w) / (PI * w); }
// What is around the drop, in the pool's mirror, too. One looks through it, as through a lens: what it shows is as old as what one sees beside it
uint seen;                                               // what kinds of things that were: where they meet, a pixel needs more rays
vec3 around(vec3 o, vec3 d, float fp, float spread, float jit) {
  Hit g = trace(o, d, 2e-4, 40., 1u); float w = d.y < -1e-6 ? -o.y / d.y : 1e9, F = 1; if (w < g.t) { F = fresnel(-d.y, IOR); o += d * w; o.y = 2e-4; d.y = -d.y; g = trace(o, d, 0, 40., 1u); seen += 3; }
  vec3 p = o + d * g.t; float f = fp + g.t * spread; seen = seen * 3 + (g.kind == HEAD ? 1 : g.kind == HALL ? 2 : 0); return g.kind == HEAD ? F * stone(p, g.n, g.ng, d, 0, f, jit) : g.kind == HALL ? F * shade(g, p, d, 0, f) : vec3(0);
}
// the tooth: her marble goes on in it, wet
vec3 limeLight(vec3 q, vec3 d, vec3 e, vec3 l, float fp) {
  vec3 at = tearAt(q), N = tearTo(limeN(q)); Marble m = marble(headOf(at), N, vec4(.2, 0, .7, .3), .6, at.y, fp); float nl = dot(N, l); vec3 kd = m.alb * .96 / PI;
  return m.alb * NIGHT * .45 * sq(.5 + .5 * dot(m.n, normalize(HD.R[0] + vec3(0, .7, 0)))) + e * (max(dot(m.n, l), 0.) * smoothstep(0., .06, nl) * (kd * .55 + ggx(m.n, -d, l, sq(m.rough), .03)) + kd * .45 * smoothstep(-.5, .8, nl));
}
vec3 tear(vec3 d, vec3 q, bool lime, float fp, float jit, out vec3 n) {
  vec3 at = tearAt(q), l = P.L - at; float r = length(l); l /= r; vec3 e = waveAt(P.wave, r, .0004) * fall(r) * still(r), u = tearOf(d), c = vec3(0); if (lime) { n = limeN(q); return limeLight(q, d, e, l, fp); }
  seen = 0; n = dropN(q); float ci = max(-dot(n, u), 1e-3), F = fresnel(ci, IOR), px = fp * 1e3 / SH.R; vec3 R = tearTo(reflect(u, n)), o = at + tearTo(n) * 2e-5;
  c = F * (around(o, R, fp, 2 * px, jit) + e * lampIn(at, R, 2 * px / ci));
  // Through it, for three colours. A share stays inside at every wall, goes round and comes out elsewhere: the lamp is so bright that one sees those glints, too
  const vec3 N3 = vec3(1.3305, 1.3345, 1.3405);
  for (int k = 0; k < 3; k++) {
    float ior = N3[k], T = 1 - F; vec3 p = q - n * (max(dropD(q), 0.) + .01), v = refract(u, n, 1 / ior); float s = 2 * px * (1 / ci - 1 / (ior * sqrt(1 - (1 - ci * ci) / (ior * ior))));
    for (int i = 0; i < 4 && T > .0008; i++) {
      float x = 0; bool wall = false; for (int j = 0; j < 48; j++) { vec3 y = p + v * x; float a = -dropD(y), b = limeD(y); wall = b < a; float f = min(a, b); if (f < .0015) break; x += f * .92; } p += v * x;
      if (wall) { if (i == 0 && k == 1) c += T * limeLight(p, d, e, l, fp); break; }
      vec3 m = dropN(p), w = refract(v, -m, ior); float G = 1; if (dot(w, w) > 0) { G = fresnel(max(dot(w, m), 0.), ior); vec3 W = tearTo(w), O = tearAt(p + m * .02); c[k] += T * (1 - G) * e[k] * lampIn(O, W, s * float(2 * i + 1)); if (i == 0 && k == 1) { vec3 a = T * (1 - G) * around(O, W, fp, s + .5 * px, jit); c += a; } }
      T *= G; v = reflect(v, -m); p -= m * .01; } }
  return c;
}
