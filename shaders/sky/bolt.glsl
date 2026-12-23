// Lightning: the channel as seen, the light it throws on a surface, the light that rain and haze scatter. Included by sky.glsl.
// "delay" and "late" are as in the cistern: light that reaches this ray by way of a mirror is older. delay: metres it has
// travelled before the ray's start; late: the ray itself counts too (true for every ray but the first).
struct BoltSeg { vec3 a, b; float sa, sb, wa, wb; };         // a piece of channel: ends, climb, brightness
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer BoltSegs { BoltSeg s[]; };
const int SKY_LIVE = 4, SKY_AIR = 24, SKY_IN = 16;           // coarse pieces below and inside the cloud
const int TAB = 384, AXIS_N = 208; const float TAB_R = 16000, TAB_H = 14500, AXIS_H = 13000;       // table over radius and height, axis of a channel over height
// Both match Live and Params in src/sky/sky.cpp. Their layout decides about the speed of the march through the cloud:
// one more float in the middle, or a promise of 16 byte alignment below, made it 40 % slower (RTX 5080, driver 595.112.07).
struct SkyStroke {                                           // a lit stroke
  Wave wave; float gain, core;
  BoltSegs fine, coarse;
  PV3 axis; int table, light;                                // light, vis: scattered light and visibility of the channel in the box lo, cell, n
  vec3 foot; float top;
  int vis, echo, base, baseAt;                               // echo, base .. groundAt: impulse responses for skyMirror and skyLight
  vec3 lo; float cell;
  ivec3 n; int air;                                          // air: has pieces below the cloud
  int ground, groundAt, shade; float lead;                   // shade: how much of its light gets to a place in the vapour; lead: emission of the channel before the stroke's light is there
};
struct SkyParams {
  int live, tlas, storm, detail;
  int view, front, airView, noise;
  int slope; float haze, rain, cloudGain;
  float see, drift, halo, gridFront;
  vec3 glow; float rate;
  vec3 gridFrom; float motion;
  vec3 lo; float cell;
  ivec3 n; float sunE;
  vec3 sun; int thread;                                      // thread: how much of each channel comes through the vapour; -1: the camera is in none
  SkyStroke s[SKY_LIVE];
};
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer SkyBuf { SkyParams p; };
SkyBuf SKYB;
#define SKY SKYB.p
void skySetup(SkyBuf b) { SKYB = b; }
const float BASE = 1281;

float airMean() { return (SKY.haze * .75 + SKY.rain * .35) * 1e-3; }      // extinction per metre, on average, below the cloud
float erf1(float x) { float t = x * x; return sign(x) * sqrt(max(0., 1 - exp(-t * (1.27324 + .147 * t) / (1 + .147 * t)))); }
vec4 boltVeil = vec4(1);                                     // what the vapour leaves of each stroke's channel along this ray
float boltNear = 1e9, boltAway = 1e9;                      // what boltSee found: how near the ray passes a lit piece (squared), and how far away that is
const float HALO = 12;                                       // as thick as the prisms round the pieces
// one straight piece as a glowing thread, filtered to the width of the ray (px: its angle)
vec3 boltPiece(int i, BoltSeg g, vec3 o, vec3 d, float tmax, float px, float delay, bool late) {
  vec3 a = g.a - o, b = g.b - o; float ta = dot(a, d), tb = dot(b, d), len = distance(g.a, g.b); a -= d * ta; b -= d * tb; vec3 e = b - a; float l = max(length(e), 1e-4); e /= l;
  float ua = dot(a, e), h2 = max(dot(a, a) - ua * ua, 0.), k = clamp(-ua / l, 0., 1.), t = mix(ta, tb, k); if (t <= .01 || t > tmax) return vec3(0);
  float br = mix(g.wa, g.wb, k), r = SKY.s[i].core * (.2 + .8 * min(br, 1.2)), w = sqrt(r * r + .55 * sq(px * t)), c = .5 * (erf1((ua + l) / w) - erf1(ua / w)) * exp(-h2 / (w * w)) / (1.77245 * w);
  float near = sat(2 - px * t / r); if (near > 0) { float C = .8 * c; for (int j = 0; j < 2; j++) { float W = r * (j == 0 ? 4.5 : 15.); C += (j == 0 ? .14 : .06) * .5 * (erf1((ua + l) / W) - erf1(ua / W)) * exp(-h2 / (W * W)) / (1.77245 * W); } c = mix(c, C, near); }      // from near: a hot core in a corona that thins out like glare
  // The air's glow within HALO of the piece. The table behind skyAir knows the channel only as a smooth axis: this is the bright rest that belongs to the kinks
  float q = sqrt(h2 + 1 + sq(px * t)), m = sqrt(max(HALO * HALO - q * q, 0.)), s0 = clamp(ua, -m, m), s1 = clamp(ua + l, -m, m), halo = max(asinh(s1 / q) - asinh(s0 / q) - (s1 - s0) / HALO, 0.) * .25e-3 * (SKY.haze + .5 * SKY.rain) * SKY.halo;
  c = c * SKY.see + halo; if (c * br < 5e-9 && h2 >= boltNear) return vec3(0); vec3 e_ = waveAt(SKY.s[i].wave, 3 * mix(g.sa, g.sb, k) + delay + (late ? t : 0.), 4 + 3 * px * t); if (h2 < boltNear && e_.b > .001) { boltNear = h2; boltAway = t; }
  e_ = max(e_, vec3(.76, .82, 1.24) * SKY.s[i].lead);
  return e_ * (c * br * min(len / l, 3.) * SKY.s[i].gain * boltVeil[i] * exp(-airMean() * t));
}
// The channel itself along a ray. px: angle of the ray's cone (a pixel; more after a rough or curved mirror)
vec3 boltSee(vec3 o, vec3 d, float tmax, float px, float delay, bool late) {
  vec3 L = vec3(0); if (SKY.live == 0) return L;
  if (px > .0018) { for (int i = 0; i < SKY.live; i++) for (int k = 0; k < SKY_AIR + SKY_IN; k++) L += boltPiece(i, SKY.s[i].coarse.s[k], o, d, tmax, px, delay, late); return L; }
  rayQueryEXT q; rayQueryInitializeEXT(q, AS[SKY.tlas], gl_RayFlagsNoOpaqueEXT | gl_RayFlagsCullFrontFacingTrianglesEXT, 255, o, 0, d, tmax + 30);      // the prisms round the pieces are 12 m thick
  while (rayQueryProceedEXT(q)) { int i = rayQueryGetIntersectionInstanceCustomIndexEXT(q, false), k = rayQueryGetIntersectionPrimitiveIndexEXT(q, false) / 8; L += boltPiece(i, SKY.s[i].fine.s[k], o, d, tmax, px, delay, late); }
  return L;
}

// ---- light on surfaces
#ifndef SKY_BLOCKED
#define SKY_BLOCKED(o, d, t) false                           // the world's own shadow ray: is there something between o and o + d t?
#endif
// irradiance on a surface at p (normal n) from a straight piece that emits 1 per metre
float lineLight(vec3 p, vec3 n, vec3 a, vec3 b) {
  a -= p; b -= p; float na = dot(n, a), nb = dot(n, b); if (na <= 0 && nb <= 0) return 0; if (na < 0) a = mix(a, b, na / (na - nb)); else if (nb < 0) b = mix(b, a, nb / (nb - na));
  vec3 e = b - a; float l = max(length(e), 1e-3); e /= l; float ua = dot(a, e), ub = ua + l; vec3 h = a - e * ua; float h2 = max(dot(h, h), 1.), ra = sqrt(h2 + ua * ua), rb = sqrt(h2 + ub * ub);
  return max(0., dot(n, h) * (ub / rb - ua / ra) / h2 + dot(n, e) * (1 / ra - 1 / rb));
}
vec3 boltAt(int i, float k) { int j = clamp(int(k), 0, SKY_AIR - 1); BoltSeg g = SKY.s[i].coarse.s[j]; return mix(g.a, g.b, k - float(j)); }      // k: 0 at the ground, SKY_AIR at the cloud
// What the world's geometry leaves of a channel seen from p: everything above the returned piece (SKY_AIR: nothing). Rays: 1 if all or nothing is seen, else 'steps'
float boltHorizon(int i, vec3 p, vec3 off, int steps) {
  vec3 o = p + off, v = boltAt(i, float(SKY_AIR) - .02) - o; float l = length(v); if (SKY_BLOCKED(o, v / l, l)) return float(SKY_AIR);
  v = boltAt(i, .3) - o; l = length(v); if (!SKY_BLOCKED(o, v / l, l)) return 0; float a = .3, b = float(SKY_AIR);
  for (int s = 0; s < steps; s++) { float m = mix(a, b, .5); v = boltAt(i, m) - o; l = length(v); if (SKY_BLOCKED(o, v / l, l)) a = m; else b = m; } return .5 * (a + b);
}
// irradiance from one stroke's channel below the cloud, from piece h upwards
vec3 boltLight1(int i, vec3 p, vec3 n, float h, float delay) {
  vec3 E = vec3(0); Wave w = SKY.s[i].wave; int k = int(h); BoltSeg g = SKY.s[i].coarse.s[k]; float f0 = 3 * g.sa + distance(p, g.a) + delay; vec3 F0 = waveF(w, f0);
  for (; k < SKY_AIR; k++) { g = SKY.s[i].coarse.s[k]; float f1 = 3 * g.sb + distance(p, g.b) + delay; vec3 F1 = waveF(w, f1), e = F1 - F0; if (max(e.r, e.b) > 1e-6) E += e * (lineLight(p, n, g.a, g.b) * g.wa * min(1., float(k + 1) - h) / max(f1 - f0, 1.)); f0 = f1; F0 = F1; }
  return E * SKY.s[i].gain;
}
// Irradiance from all lit channels with shadows from SKY_BLOCKED. ng: geometric normal, for the ray's offset
vec3 boltLight(vec3 p, vec3 n, vec3 ng, float delay) {
  vec3 E = vec3(0);
  for (int i = 0; i < SKY.live; i++) { if (SKY.s[i].air == 0) continue; vec3 A = boltAt(i, 0), B = boltAt(i, float(SKY_AIR)); if (dot(n, B - p) <= 0 && dot(n, A - p) <= 0) continue; Wave w = SKY.s[i].wave; vec3 any_ = waveF(w, 3 * (BASE - SKY.s[i].foot.y) + distance(p, B) + delay) - waveF(w, length(p.xz - A.xz) * .98 + delay); if (max(any_.r, any_.b) <= 1e-6) continue;      // nothing of it is here yet
    float h = boltHorizon(i, p, ng * (.02 + 2e-5 * distance(p, A)), 6); if (h < float(SKY_AIR)) E += boltLight1(i, p, n, h, delay); }
  return E;
}
// Radiance of the channels in a rough mirror (GGX, roughness a = alpha), without Fresnel: v points to the eye
vec3 boltShine(vec3 p, vec3 n, vec3 v, float a, float delay) {
  vec3 L = vec3(0), r = reflect(-v, n);
  for (int i = 0; i < SKY.live; i++) for (int k = 0; k < SKY_AIR; k++) {      // each piece from its point nearest to the mirrored ray
    BoltSeg g = SKY.s[i].coarse.s[k]; vec3 A = g.a - p, e = g.b - g.a; float re = dot(r, e), t = clamp((dot(r, A) * re - dot(A, e)) / max(dot(e, e) - re * re, 1e-3), 0., 1.); vec3 l = A + e * t; float d2 = dot(l, l), d1 = sqrt(d2); l /= d1; float nl = dot(n, l); if (nl <= 0) continue;
    vec3 h = normalize(l + v); float nh = dot(n, h), ang = length(e) / d1, a2 = a * a, wide = sqrt(a2 + .08 * ang * ang), D = a2 / (PI * sq(nh * nh * (a2 - 1) + 1)) * a / wide, nv = max(dot(n, v), .02), V = .5 / (nl * (nv * (1 - a) + a) + nv * (nl * (1 - a) + a)); float f = 3 * mix(g.sa, g.sb, t) + d1 + delay;
    L += waveAt(SKY.s[i].wave, f, 60) * (g.wa * length(e) / d2 * D * V * nl * SKY.s[i].gain); }
  return L;
}

// ---- light in the air: tables over radius and height, made once per frame (table.comp)
vec3 boltAxis3(int i, float y) { float u = clamp(y / AXIS_H, 0., 1.) * float(AXIS_N - 1); int k = min(int(u), AXIS_N - 2); return mix(SKY.s[i].axis.v[k], SKY.s[i].axis.v[k + 1], u - float(k)); }      // x, z, and how far the kinks stray from there
vec2 boltAxis(int i, float y) { return boltAxis3(i, y).xy; }
vec2 tabUv(float r, float y) { return (vec2(sqrt(min(r / TAB_R, 1.)), sqrt(clamp(y / TAB_H, 0., 1.))) * float(TAB - 1) + .5) / float(TAB); }
// Light of stroke i passing through p: fluence per unit solid angle (rgb), and its mean direction times how one-sided it is.
// layer 0: from the channel below the cloud, 2: from the channel inside, both as if nothing stood between
vec3 boltField(int i, int layer, vec3 p, out vec3 dir, out float r) {      // r: how far away the channel is
  vec2 q = p.xz - boltAxis(i, p.y); r = length(q); vec2 uv = tabUv(r, p.y); vec4 J = tex2al(SKY.s[i].table, CLAMP, vec3(uv, layer + 1), 0); q /= max(r, .1); dir = vec3(q.x * J.x, J.y, q.y * J.x); return tex2al(SKY.s[i].table, CLAMP, vec3(uv, layer), 0).rgb;
}
vec3 boltField(int i, int layer, vec3 p, out vec3 dir) { float r; return boltField(i, layer, p, dir, r); }
float hg(float c, float g) { return (1 - g * g) / (4 * PI * pow(max(1 + g * g - 2 * g * c, 1e-4), 1.5)); }
float airPhase(float c) { return .5 * hg(c, .82) + .5 * hg(c, .15); }       // haze and drops: strongly forward, some to all sides
// Rain hangs in shafts below the cloud: 0 between them, 1 inside. wide: length of the step it stands for, so that nothing aliases
float rainAt(vec3 p, float wide) {
  vec3 q = vec3(p.x + p.y * .22, (p.y + 8 * SKY.drift) * .09, p.z - p.y * .1); float a = tex3l(SKY.noise, REPEAT, q * 1.7e-4, log2(max(wide * 1.7e-4 * 128, 1.))).x, b = tex3l(SKY.noise, REPEAT, q * 9e-4 + .37, log2(max(wide * 9e-4 * 128, 1.))).y; return smoothstep(.36, .74, a + (b - .5) * .45);
}
// streaks within the shafts, too fine for the steps of the march: how much rain hangs at p, 1.6 times .5 on average
float streaks(vec3 p) { vec3 q = vec3((p.x + p.y * .22) / 1100, (p.y + 8 * SKY.drift) / 21000, (p.z - p.y * .1) / 1100); return tex3l(SKY.noise, REPEAT, q, 0).x + .6 * tex3l(SKY.noise, REPEAT, q * 3.1 + .4, 0).x; }
// The curtains that a stroke lights from behind: a factor for the light of the air along a ray, 1 on average. s: metres along the ray to where it
// passes the channel, side: how far from it, t0, t1: ends of the ray. Soft on purpose: much more than .6 and the folds read as god rays
float curtains(vec3 o, vec3 d, float s, float side, float t0, float t1) {
  float w = .35 * side + 120, k = .6 * SKY.rain / (SKY.haze + SKY.rain + 1e-6) * smoothstep(.85, .45, abs(d.y)); return max(1 + k * (streaks(o + d * s) + .7 * (streaks(o + d * max(s - w, t0)) + streaks(o + d * min(s + w, t1))) - 1.8), .2);
}
float airDensity(vec3 p, float wide) { return (SKY.haze * exp(-max(p.y, 0.) * 6e-4) + SKY.rain * rainAt(p, wide)) * 1e-3 * smoothstep(BASE + 160., BASE - 60., p.y); }      // scattering per metre
// Adds the air between o and o + d tmax to L, seen through T
void skyAir(vec3 o, vec3 d, float tmax, float rnd, inout vec3 L, inout vec3 T) {      // rnd: not needed so far, everything is smooth without
  float top = d.y > 1e-4 ? (BASE + 160. - o.y) / d.y : 1e9; tmax = min(tmax, max(top, 0.)); if (o.y > BASE + 160. && d.y >= 0) return; float t0 = o.y > BASE + 160. ? (o.y - BASE - 160.) / -d.y : 0.; if (tmax <= t0) return;
  float mean = airMean(), dh = max(dot(d.xz, d.xz), 1e-5); const int N = 22;
  for (int i = 0; i < SKY.live; i++) {                     // steps are dense where the ray passes the channel, whose axis bends
    if (SKY.s[i].air == 0) continue; vec2 c = SKY.s[i].foot.xz - o.xz; float sm = clamp(dot(c, d.xz) / dh, t0, tmax); for (int j = 0; j < 2; j++) { c = boltAxis(i, o.y + d.y * sm) - o.xz; sm = clamp(dot(c, d.xz) / dh, t0, tmax); }
    float b = max(length(c - d.xz * sm), 12.) / sqrt(dh), u0 = asinh((t0 - sm) / b), u1 = asinh((tmax - sm) / b), du = (u1 - u0) / float(N); vec3 sum = vec3(0);
    for (int k = 0; k < N; k++) { float u = u0 + du * (float(k) + .5), s = sm + b * sinh(u); vec3 p = o + d * s, w; vec3 e = boltField(i, 0, p, w); if (e.r + e.b < 1e-9) continue; float an = min(length(w), 1.); sum += e * (airDensity(p, du * b * cosh(u)) * mix(1 / (4 * PI), airPhase(dot(w, -d) / max(an, 1e-4)), an) * cosh(u) * exp(-mean * s)); }
    L += T * sum * (du * b * SKY.s[i].gain * curtains(o, d, sm, b * sqrt(dh), t0, tmax)); }
  T *= exp(-mean * (tmax - t0));
}
