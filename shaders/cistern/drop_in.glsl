// Inside a water drop, light on its way: camera rays go into the drop (refraction, inner reflections) and collect what the water
// and the mist scatter from the light field, a texture of the half plane that drop_cells.* draws anew for every frame.
// Millimetres; the drop's middle is the origin, the light flies along +x.
#include "bindless.glsl"
#include "light.glsl"
#include "drop_shape.glsl"
struct Glint { vec3 p; float size; vec3 c; };           // where another drop shows the light source, seen by rays that left this one
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Glints { Glint g[]; };
struct DropP {
  vec3 pos, fwd, right, up; float tx, ty; int w, h, frame; Shape sh; float n;
  Wave wave, glow; float s0; int field; float x0, r1, texel; int back;                       // s0: the wave table starts s0 before the middle of the drop
  float focus, lens, water, mist, reach, bmax; Glints gl; int ng; float exposure, roll, veil, wisp, dust, twist, inner, outer; int dye, skin, relief; vec4 stone; float dusk;        // bmax: radius of the drop's shadow; stone: colour of Medusa's stone behind the drop, how far behind; dusk: how far the dark has come over it (Drop::dusk)
};
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer DropBuf { DropP p; };
layout(push_constant, scalar) uniform PC { DropBuf b; int hdr, depth, id; PU list; } pc;
DropP P; float pxAngle;
float dither;                                              // 0..1 per pixel: where in a step the volume is sampled
float footW, footA;                                        // the pixel's ray bundle after the last surface: width (mm) and spread (rad). Every curved surface it meets widens it

vec3 light(float f, float w) { return waveAt(P.wave, f, w) + waveAt(P.glow, f, w); }
float fresnel(float c, float n) { float g = sqrt(max(0., n * n - 1 + c * c)), a = (g - c) / (g + c), b = (c * (g + c) - 1) / (c * (g - c) + 1); return .5 * a * a * (1 + b * b); }    // c: cosine in air
float blur(float t) { return max(pxAngle * t, P.lens * abs(t - P.focus) / P.focus * .6); }     // diameter of the spot that a pixel sees at the distance t

// Light scattered on the way from o to o + d S. far: distance from the lens to o; k: how much farther a millimetre looks (1/n in water).
// This is the soft part of the picture, the sharp one is the veil: samples are blurred to .08 mm and lie half as far apart in the half plane.
float foot(float t, float far, float k) { return max(blur(far + t * k), footW + footA * t); }
void widen(float t, float c, float gain, float turn) {     // at a surface after the way t: c cosine of the angle of incidence, gain how the spread passes on, turn how much a tilt of the surface turns the ray
  float w = footW + footA * t; footA = footA * gain + w * turn / (P.sh.R * max(c, .04)); footW = w; }
vec3 march(vec3 o, vec3 d, float S, float far, float k) {
  float dd = dot(d.yz, d.yz), t = 0; vec3 sum = vec3(0); vec2 uvs = vec2(.5, 1) / P.r1;
  for (int i = 0; i < 220 && t < S; i++) {
    vec3 p = o + d * t; float r = max(length(p.yz), 1e-5), v = dot(p.yz, d.yz) / r, a = max(dd - v * v, 0.) / r, c = max(2 * foot(t, far, k), .08), del = .5 * c, m = sqrt(v * v + d.x * d.x);
    float h = min(min(2 * del / (m + sqrt(m * m + 2 * a * del)), .06 + .5 * t), S - t); h = max(h, 1e-4);
    vec3 pm = o + d * (t + dither * h); vec2 q = vec2(pm.x - P.x0, length(pm.yz)); if (q.x > 0 && q.x < 2 * P.r1 && q.y < P.r1) sum += tex2l(P.field, CLAMP, q * uvs, log2(c / P.texel)).rgb * h;
    t += h;
  }
  return sum;
}
// The veil: a sheet through the light's axis, slowly twisting along it, in which the sediment lies (outside: a wisp of fog). The fronts draw
// themselves on it. One look at the light field where the ray goes through.
float veilZ(vec3 p) { return p.y * tan(P.twist * (.55 * sin(p.x * .55 + .6) + .35 * sin(length(p.yz) * .8 - p.x * .31 + 2.))); }
// share of the sheet's light the ray gets, 0: it misses. Rays almost parallel to the sheet find no clean crossing and are faded out.
float veilAt(vec3 o, vec3 d, float S, out float t, out vec3 p) {
  t = -o.z / d.z; for (int i = 0; i < 4; i++) { p = o + d * t; t += (veilZ(p) - p.z) / d.z; } p = o + d * t; if (t <= 0 || t >= S) return 0;
  return smoothstep(.12, .4, abs(d.z)) * smoothstep(.03, .01, abs(veilZ(p) - p.z)) / max(abs(d.z), .3); }
// the light field at q = (x, distance from the axis), seen through a lens that spreads a point over a disc of diameter c
vec3 fieldAt(vec2 q, float c) {
  vec2 uvs = vec2(.5, 1) / P.r1; float l = log2(c / P.texel); if (l < 1.2) return tex2l(P.field, CLAMP, vec2(q.x, abs(q.y)) * uvs, l).rgb;
  vec3 s = vec3(0); float w = 0; const int N = 16; for (int i = 0; i < N; i++) { float r = sqrt((float(i) + .5) / N) * .5 * c, a = 2.39996 * float(i); vec2 u = q + vec2(cos(a), sin(a)) * r; s += tex2l(P.field, CLAMP, vec2(u.x, abs(u.y)) * uvs, l - 1.7).rgb; } return s / N;
}
vec3 veil(vec3 o, vec3 d, float S, float far, float k, bool wet) {
  if (abs(d.z) < .1) return vec3(0); float t; vec3 p; float sheet = veilAt(o, d, S, t, p); if (sheet <= 0) return vec3(0); float c = max(foot(t, far, k), P.texel), r = length(p.yz), y = p.y < 0 ? -r : r; vec2 q = vec2(p.x - P.x0, r);
  vec3 L = q.x > 0 && q.x < 2 * P.r1 && r < P.r1 ? fieldAt(q, c) : vec3(0);
  if (wet) { float n = tex2l(P.dye, CLAMP, vec2(p.x, y) / (2 * P.inner) + .5, log2(max(c * float(textureSize(T2[P.dye], 0).x) / (2 * P.inner), 1.))).r; return L * P.veil * (.55 + .7 * n) * sheet; }
  if (r > P.bmax || p.x < 0) L += light(p.x + P.s0, max(c, .01)); float n = tex2l(P.dye, CLAMP, vec2(p.x, y) / (2 * P.outer) + .5, log2(max(c * float(textureSize(T2[P.dye], 0).x) / (2 * P.outer), 1.))).g;
  return L * P.wisp * n * sheet * exp(-sq(length(p) / P.outer) * 2.5);
}
// The light that has not met the drop, in the mist, thinning out with the distance from the lens: every piece of the way counts with the
// density where its light is (waveMid), so nothing jumps when a front goes from one piece to the next. Close to the lens there is no mist:
// or all of the glow would change sides in one picture, when a front goes through the lens.
const float CLEAR = 3.;
float mistTo(float s) { float r = 1 / (1 / P.reach + 1 / CLEAR); return r * exp(-s / r) - P.reach * exp(-s / P.reach); }      // how much mist there is up to the distance s
vec3 plane(vec3 o, vec3 d, float a, float b, float far) {
  if (b - a < 1e-4) return vec3(0); vec3 sum = vec3(0); const int N = 4; float x = o.x + P.s0, q = d.x * (b - a);
  if (abs(q) < .05) return light(x + d.x * .5 * (a + b), .05) * (mistTo(far + b) - mistTo(far + a));
  float ea = exp(-a / P.reach), eb = exp(-b / P.reach), t0 = a;
  for (int i = 1; i <= N; i++) { float t1 = i == N ? b : -P.reach * log(mix(ea, eb, float(i) / N)); for (int g = 0; g < 2; g++) { vec4 l = waveMid(g == 0 ? P.wave : P.glow, x + d.x * t0, x + d.x * t1); float s = far + (l.a - x) / d.x; sum += l.rgb / d.x * exp(-s / P.reach) * (1 - exp(-s / CLEAR)); } t0 = t1; }
  return sum;
}
vec3 outside(vec3 o, vec3 d, float S, float far, bool fine) {
  S = min(S, 6 * P.reach); vec3 L, W = veil(o, d, S, far, 1, false);
  float A = dot(d.yz, d.yz), B = dot(o.yz, d.yz), C = dot(o.yz, o.yz) - sq(P.bmax), D = B * B - A * C, ta = S, tb = S;                        // the shadow: a cylinder behind the drop
  if (D > 0 && A > 1e-9) { ta = (-B - sqrt(D)) / A; tb = (-B + sqrt(D)) / A; float tx = -o.x / d.x; if (d.x > 0) ta = max(ta, tx); else tb = min(tb, tx); ta = clamp(ta, 0., S); tb = clamp(tb, 0., S); if (tb <= ta) ta = tb = S; }
  L = plane(o, d, 0, ta, far) + plane(o, d, tb, S, far);
  // what the drop sends out, as far as the texture reaches: the cylinder x0..x0 + 2 r1, radius r1
  C = dot(o.yz, o.yz) - sq(P.r1); D = B * B - A * C; if (D <= 0) return L * P.mist + W; float t0 = max(0., (-B - sqrt(D)) / A), t1 = min(S, (-B + sqrt(D)) / A), x0 = (P.x0 - o.x) / d.x, x1 = (P.x0 + 2 * P.r1 - o.x) / d.x; t0 = max(t0, min(x0, x1)); t1 = min(t1, max(x0, x1));
  if (t1 > t0) L += march(o + d * t0, d, t1 - t0, far + t0, 1);
  return L * P.mist + W;
}
// The hollow of Medusa's eye behind the drop, ivory stone, blurred over the angle spread. The light comes from the left: only the far side of the hollow catches it, the near side stays dark
vec3 hollow(vec3 o, vec3 d, float spread) {
  if (P.stone.r <= 0 || d.z > -.08) return vec3(0); float t = -(P.stone.a + o.z) / d.z, w = spread * t; vec2 q = (o + d * t).xy, u = vec2(q.x, -q.y) / 34 + .37; float l = max(log2(w * 60), 0.);
  vec2 n = tex2l(P.relief, REPEAT, u, l).xy * 2 - 1; float lit = smoothstep(P.dusk - w, P.dusk + 8 + w, q.x) * exp(-sq(max(q.x - 12, 0) / 24));
  return P.stone.rgb * mix(vec3(1, .55, .26), vec3(1), lit) * (lit * mix(1, 4 * lum(tex2l(P.skin, REPEAT, u, l).rgb), .6) * max(1 - n.x * 2, 0.)); }
vec3 env(vec3 o, vec3 d, float spread) {                // the other drops and the stone, seen through or in this one
  spread = max(spread, footA);
  vec3 s = vec3(0); for (int i = 0; i < P.ng; i++) { Glint g = P.gl.g[i]; vec3 v = g.p - o; float l = length(v), w = max(g.size / l, spread), c = dot(v, d) / l; if (c < .5) continue; float a = 2 * (1 - c) / (w * w); if (a < 12) s += g.c * exp(-a) / (PI * w * w); } return s + hollow(o, d, max(spread, .06)); }

// The focus of a front is a thousand times brighter than the water around it. The shoulder of the film, by luminance, so that the spectrum
// in it keeps its colours; roll: how strongly
vec3 shoulder(vec3 c) { float l = lum(c) * P.exposure; return c * pow(1 + l / 3, -P.roll); }
void aaSetup() { P = pc.b.p; SH = P.sh; pxAngle = 2 * P.ty / P.h; }
vec3 sampleAt(vec2 px, float rnd, out float z, out uint id) {
  footW = 0; footA = pxAngle; dither = rnd; vec2 uv = px / vec2(P.w, P.h), q = uv * 2 - 1; vec3 o = P.pos, d = normalize(P.fwd + P.right * q.x * P.tx - P.up * q.y * P.ty), L = vec3(0); float a, b, far = 0, T = 1; z = max(-dot(P.pos, P.fwd), 1); id = 0u; bool in0 = shapeF(o) < 0;
  if (!in0) {
    bool hit = crossDrop(o, d, a, b) && a > 0; L += outside(o, d, hit ? a : 1e9, 0, true);
    if (!hit) return shoulder(L + tex2l(P.back, CLAMP, uv, 0).rgb + hollow(o, d, P.lens * P.stone.a / (P.focus * (P.focus + P.stone.a))));
    o += d * a; far = a; vec3 n = normalize(shapeG(o)); float ci = max(-dot(n, d), 1e-3), ct = sqrt(1 - (1 - ci * ci) / sq(P.n)); id = aaId(1u, n); float F = fresnel(ci, P.n); vec3 r = reflect(d, n);
    if (F > .015) { widen(a, ci, 1, 2); L += F * (env(o, r, .02) + outside(o + r * 1e-3, r, 1e9, far, false)); footW = 0; footA = pxAngle; }
    widen(a, ci, ci / (P.n * ct), abs(1 - ci / (P.n * ct))); T = 1 - F; d = refract(d, n, 1 / P.n);
  }
  for (int k = 0; k < 6; k++) {
    crossDrop(o, d, a, b); b = max(b, 1e-4); L += T * (P.water * march(o, d, b, far, 1 / P.n) + veil(o, d, b, far, 1 / P.n, true)); o += d * b; far += b / P.n; vec3 n = normalize(shapeG(o)), e = refract(d, -n, P.n); float ci = max(dot(d, n), 1e-3), ct = max(dot(e, n), 0.), F = dot(e, e) < .5 ? 1. : fresnel(ct, P.n), w0 = footW, a0 = footA;
    if (F < 1 && T * (1 - F) > .01) { widen(b, ci, P.n * ci / max(ct, .03), abs(P.n * ci / max(ct, .03) - 1)); L += T * (1 - F) * (env(o, e, .02) + (k < 2 ? outside(o + e * 1e-3, e, 1e9, far, false) : vec3(0))); footW = w0; footA = a0; }
    widen(b, ci, 1, 2); T *= F; if (T < .006) break; d = reflect(d, -n); o += d * 1e-4;
  }
  return shoulder(L);
}
#ifndef NO_MAIN
#define AA_FRAME P.frame
#define AA_W P.w
#define AA_H P.h
#define AA_HDR pc.hdr
#define AA_DEPTH pc.depth
#define AA_ID pc.id
#define AA_LIST pc.list
#define AA_EXPOSURE P.exposure
#define AA_MORE 3
#include "aa.glsl"
#endif
