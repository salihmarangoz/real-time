// Bars 44-48: laser pulses in the cistern. The water stands higher here, so that one can look under it: the whole hall is lowered (Laser::LIFT),
// the water stays at y = 0. Two kinds of light, both exact in time and in closed form, so without noise:
//   Leg: a pulse on its way along a line. Dust throws a little of it aside at every moment. All that comes to a place at one time was thrown aside on
//        spheres that touch in the pulse's tip; the sum over them is the light of a lamp in the tip, twice as strong, that shines backwards only.
//   Lamp: the flash where a pulse hits something: a ball of light that grows. With wide < 0 a light that shines all the time, as bright as hold.
//   Lantern: one of the three laser lamps, as one sees it (lantern.h).
#include "scene.glsl"
#include "shade.glsl"
#include "laser_echo.glsl"
#include "crown_mesh.glsl"
struct Leg { vec3 a; float at; vec3 d; float len; vec3 col; float n; float power; };          // from a along d, len metres, in a medium of index n; the front leaves a at 'at'. Times are metres of light in air since bar 44
struct Lamp { vec3 p; float at; vec3 col; float crest, thin, hold, wide, after, soft; vec2 fog; int cube; uint64_t echo; ivec2 from; };          // brightness u metres behind the front: crest * exp(-u / thin) + hold * exp(-u / wide); after: how loud the hall answers; soft: the larger, the less it dazzles near by; fog: how much the mist shows of crest and hold; cube: free distance from it in every direction; echo, from: laser_echo.glsl
struct Lantern { vec3 p; float fire0; vec3 col; float fire1; };          // when it fires, twice
struct Beams { float now, motion; int legs, lamps; float dust, glow, air, wet; vec3 sink; float bounce, port; int split; float beam; ivec3 bounced, before; int crown; CVBuf cv; IdxBuf ci; float glass; Leg leg[32]; Lamp lamp[32]; Lantern lantern[3]; float aura, lens; vec4 star; float net; };          // star: where the three meet, and how bright that point is; net: how much more than in nature the ripples gather the light that falls through them; aura: how much the mist around the lanterns glows, lens: how bright their glass is; now: the time, motion: how far light goes while the shutter is open; dust: how much of a pulse the mist throws to the eye, glow: how bright the mist around it gets, air, wet: how much mist and water throw to the eye of a lamp's light; sink: what a metre of water swallows; split: the picture is cut by the water, port: metres from the lens to its front glass; bounced, before: laser_bounce.comp; crown, cv, ci: the splash in the middle of the hall, glass: how brightly light hangs in it
layout(buffer_reference, scalar, buffer_reference_align = 8) buffer BeamsBuf { Beams b; };
BeamsBuf B;

// ---- the pulse: a hard front, a short body, a long faint tail. x: metres behind the front. Steps of light, so that the sums below stay closed
const int BODY = 5; const float FROM[BODY + 1] = float[6](0., .35, .8, 1.5, 2.8, 5.), BRIGHT[BODY] = float[5](1.7, .48, .16, .05, .012);
float sofar(float x) { float s = 0; for (int i = 0; i < BODY; i++) s += BRIGHT[i] * clamp(x - FROM[i], 0., FROM[i + 1] - FROM[i]); return s; }
float body(float x, float w) { return (sofar(x + .5 * w) - sofar(x - .5 * w)) / w; }
// ---- the flash: all its light until u metres behind the front, averaged over the time the shutter is open
float filled(Lamp q, float u) { u = max(u, 0.); return q.crest * q.thin * (u - q.thin * (1 - exp(-u / q.thin))) + q.hold * q.wide * (u - q.wide * (1 - exp(-u / q.wide))); }
float flashed(Lamp q, float u) { float m = B.b.motion + 1e-3; return (filled(q, u + .5 * m) - filled(q, u - .5 * m)) / m; }
float flash(Lamp q, float u, float w) { return q.wide < 0 ? q.hold : (flashed(q, u + .5 * w) - flashed(q, u - .5 * w)) / w; }
bool white(Lamp q) { return q.soft > 1; }          // the flash of 47.0, where the three meet
float thin(Lamp q, float r) { return q.wide < 0 ? smoothstep(15., 6., r) / (q.soft + r * r) : (white(q) ? r * r / (r * r + 12) : 1) / (q.soft + pow(r, 1.2)); }          // light thins out more slowly than in nature, so that near and far fit on film; the white one would still burn the nearest columns to paper
float thinAir(Lamp q, float r) { return white(q) ? 1 / (.12 + r * r) : thin(q, r); }          // in the mist the white one does thin out as in nature: dazzling in its middle, and no veil where the ball is large

// Travelling light looks the same everywhere in this film: a thin front that is nearly white, its colour behind it, then dark. u: metres behind the front
vec3 tint(Lamp q, float u) { return q.wide < 0 ? q.col : mix(q.col, vec3(lum(q.col) * 1.15 + .06), .62 * exp(-max(u, 0.) / .30)); }

// The way of light from p to a lamp, straight or through the water's surface (Snell)
struct Way { vec3 l; float f, r; vec3 T, via; bool bent; };                 // l: direction at p, f: its length in metres of air, r: in metres, via: where it meets the water
bool way(vec3 L, vec3 p, out Way w) {
  bool low = p.y < -.002; w.bent = false; w.via = p;
  if (abs(L.y) < .06 || low == L.y < 0) { vec3 q = L - p; w.r = length(q); w.l = q / w.r; w.f = w.r * (low ? IOR : 1.); w.T = low ? exp(-w.r * B.b.sink) : vec3(1); return true; }
  vec2 q = L.xz - p.xz; float x = length(q), h1 = abs(p.y), h2 = abs(L.y), n1 = low ? IOR : 1., n2 = low ? 1. : IOR, lo = 0, hi = x, a = x * h1 * n2 / (h1 * n2 + h2 * n1); q /= max(x, 1e-5);
  for (int i = 0; i < 7; i++) { float r1 = sqrt(a * a + h1 * h1), b = x - a, r2 = sqrt(b * b + h2 * h2), g = n1 * a / r1 - n2 * b / r2; if (g > 0) hi = a; else lo = a; a -= g / (n1 * h1 * h1 / (r1 * r1 * r1) + n2 * h2 * h2 / (r2 * r2 * r2)); if (a <= lo || a >= hi) a = .5 * (lo + hi); }
  w.via = vec3(p.x + q.x * a, 0, p.z + q.y * a); vec3 v = w.via - p, k = L - w.via; float r1 = length(v), r2 = length(k); w.l = v / r1; w.r = r1 + r2; w.f = r1 * n1 + r2 * n2; w.bent = true; w.T = (1 - fresnel((low ? h2 : h1) / (low ? r2 : r1), IOR)) * exp(-(low ? r1 : r2) * B.b.sink); return true;
}
bool shut(vec3 o, vec3 d, float t) { rayQueryEXT q; rayQueryInitializeEXT(q, AS[P.tlas], gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsOpaqueEXT, 5, o, 0, d, t); rayQueryProceedEXT(q); return rayQueryGetIntersectionTypeEXT(q, true) != gl_RayQueryCommittedIntersectionNoneEXT; }          // by stone, or by a lantern's iron
bool shadow(vec3 p, vec3 ng, Way w, vec3 L) {
  if (!w.bent) return shut(p + ng * .004, w.l, w.r - .05); vec3 k = L - w.via; float r = length(k); return shut(p + ng * .004, w.l, length(w.via - p)) || shut(w.via, k / r, r - .05);
}
// How the ripples gather or spread the light that passes them near q and lands 't' metres on. First the place where the light that lands here really came through, then how near its neighbours land: bright lines round dark cells, as on the floor of a pool
float ripples(vec2 q, float t) {
  const float e = .03, D = t * .25 * B.b.net; vec2 x = q, s = waterSlope(q, .02); for (int i = 0; i < 3; i++) { x = mix(x, q - s * D, .7); s = waterSlope(x, .02); }
  vec2 a = (waterSlope(x + vec2(e, 0), .02) - s) / e * D, b = (waterSlope(x + vec2(0, e), .02) - s) / e * D; return min(1 / max(abs((1 + a.x) * (1 + b.y) - a.y * b.x), .10), 7.);
}

// light from the stones around x: mean over all directions, and with n: what falls on a surface there, over pi
vec4 bouncedAt(int h, vec3 x, float late) { vec3 q = (x - CORNER) / (vec3(CELLS) * CELL); q.y = clamp(q.y, .5 / 9., 8.5 / 9.); vec4 a = tex3l(B.b.bounced[h], CLAMP, q, 0); return late > .1 ? mix(a, tex3l(B.b.before[h], CLAMP, q, 0), min(late / 10, 1.6)) : a; }
vec3 bounced(vec3 x, vec3 n, float late) { vec3 e; for (int h = 0; h < 3; h++) { vec4 a = bouncedAt(h, x + n * .55, late); e[h] = max(a.x + 2 * dot(a.yzw, n), .15 * a.x); } return max(e, vec3(0)) * B.b.bounce; }
// The ground: bricks under a skin of mud that has gathered in the hollows
Mat ground(Hit h, vec3 p, vec3 d, float fp) {
  h.mat = 1u; h.uv = p.xz * 1.15; Mat m = material(h, p + vec3(0, 9, 0), d, fp); vec4 a = tex3l(P.noise, REPEAT, p * .31, 0), b = tex3l(P.noise, REPEAT, p * 1.9, 0); float mud = smoothstep(.22, .52, a.x * .65 + b.x * .35); m.alb = mix(m.alb * vec3(.40, .42, .35), vec3(.125, .12, .092) * (.7 + .6 * b.y), mud); m.n = normalize(mix(m.n, h.n, mud * .75)); m.rough = .85; return m;
}
// ---- light on a surface
vec3 fromLamps(Mat m, vec3 p, vec3 ng, vec3 v, float late, float fp) {
  vec3 c = vec3(0);
  for (int i = 0; i < B.b.lamps; i++) {
    Lamp q = B.b.lamp[i]; float u = B.b.now - q.at - late; if (u < 0) continue; Way w, n; way(q.p, p, w); if (u - w.f < -B.b.motion - fp) continue;
    float nl = dot(m.n, w.l), up = dot(ng, w.l); if (nl <= 0 || up <= 0) continue; float e = flash(q, u - w.f, fp + .02) * thin(q, w.r) * min(up * 5, 1.); if (e * lum(q.col) < 2e-4 || shadow(p, ng, w, q.p)) continue; sunlit = true;
    if (w.bent && p.y < 0) {          // the lamps of the white hang side by side: one net of light for all three, that of a lamp between them, each colour a finger beside it
      if (white(q)) { way(vec3(0, .27, 0), p, n); n.via.xz += .12 * q.p.xz; } else n = w;
      e *= ripples(n.via.xz, length(n.via - p)) * (q.wide < 0 ? 11. : white(q) ? .45 : 1.); }
    c += brdf(m, v, w.l) * nl * e * tint(q, u - w.f) * w.T; }
  return c;
}
// A pulse that flies past at distance b. Seen from p, light thrown aside at place s of its way comes after s + r. With q = s - s0 + r (s0: the foot of p on the way) that is time itself,
// ds / r^2 is 2 dq / (q^2 + b^2), and with the cosine the sum over a piece of the pulse is a difference of one function
float irr(float h, float g, float b2, float q) { return 2 * (h + g * q) / (q * q + b2); }
vec3 fromPulses(Mat m, vec3 p, vec3 ng, vec3 v, float late) {
  vec3 c = vec3(0); const bool low = p.y < 0;
  for (int i = 0; i < B.b.legs; i++) {
    Leg k = B.b.leg[i]; if (low != k.n > 1.) continue; float T = (B.b.now - k.at - late) / k.n; if (T <= 0) continue; vec3 w = p - k.a; float s0 = dot(w, k.d), b2 = max(dot(w, w) - s0 * s0, 1e-4), U = T - s0; if (U <= 0) continue;
    float qa = sqrt(s0 * s0 + b2) - s0, e = k.len - s0, qb = sqrt(e * e + b2) + e, h = dot(m.n, k.a + k.d * s0 - p), g = dot(m.n, k.d), D = sqrt(h * h + g * g * b2); if (g > 1e-4) qa = max(qa, (D - h) / g); else if (g < -1e-4) qb = min(qb, (-h - D) / g); else if (h <= 0) continue;          // only what comes from before the surface
    float E = 0, qm = 0; for (int j = 0; j < BODY; j++) { float q1 = max(U - FROM[j + 1] / k.n, qa), q2 = min(U - FROM[j] / k.n, qb); if (q2 <= q1) continue; float x = BRIGHT[j] * (irr(h, g, b2, q1) - irr(h, g, b2, q2)); E += x; qm += x * .5 * (q1 + q2); }
    if (E * k.power < 1e-3) continue; qm /= E; vec3 l = k.a + k.d * (s0 + (qm * qm - b2) / (2 * qm)) - p; float r = length(l); l /= r; const float up = dot(ng, l); if (up <= 0 || shut(p + ng * .004, l, r - .05)) continue;
    c += brdf(m, v, l) * E * min(up * 5, 1.) * k.col * (k.power * B.b.beam) * (low ? exp(-r * B.b.sink) : vec3(1)); }
  return c;
}
vec3 stone(Hit h, vec3 p, vec3 d, float late, float fp) { Mat m = h.mat == 3u ? ground(h, p, d, fp) : material(h, p, d, fp); sunlit = false; return fromLamps(m, p, h.ng, -d, late, fp) + fromPulses(m, p, h.ng, -d, late) + m.alb * m.ao * bounced(p, m.n, late); }

// ---- light in the air and in the water, on a segment of length S. old: seen by way of the water, so what is seen at s is s metres older
float dusty(vec3 p) { return .35 + 2.6 * tex3l(P.noise, REPEAT, p * vec3(.045, .07, .045), 0).x * tex3l(P.noise, REPEAT, p * .17, 0).y; }
float forward(float c, float g) { return (1 - g * g) / (4 * PI * pow(1 + g * g - 2 * g * c, 1.5)); }
// the balls of light: inside each, steps that are even in asinh of the distance; the emission between two steps is a difference, so the front stays exact
vec3 balls(vec3 o, vec3 d, float S, float late, bool old, bool wet, int N, float jit) {
  vec3 sum = vec3(0); const float n = wet ? IOR : 1.;
  for (int i = 0; i < B.b.lamps; i++) {
    Lamp q = B.b.lamp[i]; if (q.wide < 0) continue; q.crest *= q.fog.x; q.hold *= q.fog.y; if (abs(q.p.y) > .06 && wet != q.p.y < 0) continue; float A = (B.b.now - q.at - late + .5 * B.b.motion) / n; if (A <= 0) continue; vec3 lo = q.p - o; float sm = dot(lo, d), b2 = max(dot(lo, lo) - sm * sm, 1e-4), s1, s2;
    if (!old) { if (b2 >= A * A) continue; float D = sqrt(A * A - b2); s1 = max(sm - D, 0.); s2 = min(sm + D, S); } else { float r0 = length(lo); if (r0 >= A) continue; s1 = 0; s2 = min((A * A - r0 * r0) / (2 * (A - sm)), S); }
    if (s2 <= s1) continue; float b = sqrt(b2), u0 = asinh((s1 - sm) / b), du = (asinh((s2 - sm) / b) - u0) / N, fa = n * (sqrt(sq(s1 - sm) + b2) + (old ? s1 : 0.)), t = B.b.now - q.at - late, Fa = flashed(q, t - fa); vec3 g = vec3(0);
    for (int k = 0; k < N; k++) {
      float u = u0 + du * (k + 1), s = sm + b * sinh(u), r = b * cosh(u), f = n * (r + (old ? s : 0.)), Fb = flashed(q, t - f), e = abs(f - fa) > .02 ? (Fa - Fb) / (f - fa) : flash(q, t - .5 * (f + fa), .02);
      if (e > 1e-5) { float um = u - du * (1 - jit), ss = sm + b * sinh(um), rm = b * cosh(um); vec3 x = o + d * ss, w = (x - q.p) / rm; if (texcl(q.cube, NEAREST, w, 0).r > rm - .08) g += e * thinAir(q, rm) * rm * dusty(x) * forward(dot(-w, d), .45) * (wet ? exp(-(rm + ss) * B.b.sink) : vec3(exp(-ss * .012))); }
      fa = f; Fa = Fb; }
    sum += g * du * q.col; }
  return sum * (wet ? B.b.wet : B.b.air);
}
// the mist around a pulse: a lamp in its tip that shines backwards, summed over the pulse
const float NEARBY = 2.4; float airlight(float h, float x) { float H = sqrt(h * h + NEARBY * NEARBY); return atan(x / h) / h - atan(x / H) / H; }          // a lamp's light on a line; beyond NEARBY metres it falls faster than in nature, or one pulse would fill the hall with fog
const int HALO = 7; const float HALO_X[HALO] = float[7](.03, .12, .28, .50, .82, 1.3, 2.2), HALO_W[HALO] = float[7](.11, .15, .19, .20, .17, .12, .06);
vec3 halo(vec3 o, vec3 d, float S, float late, bool wet) {
  vec3 sum = vec3(0);
  for (int i = 0; i < B.b.legs; i++) {
    Leg k = B.b.leg[i]; if (wet != k.n > 1.) continue; float T = (B.b.now - k.at - late) / k.n; if (T <= 0) continue; vec3 oa = o - k.a, oe = oa - k.d * k.len; float g = 0, c = dot(d, k.d), oc = dot(oa, k.d);
    for (int j = 0; j < HALO; j++) {
      float x = HALO_X[j] / k.n, w = HALO_W[j], R = T - x; if (R <= 0) continue; float s1 = 0, s2 = S, m = B.b.motion * .5 + .02;
      if (abs(c) > 1e-4) { float sp = (R - oc) / c; if (c > 0) s2 = min(s2, sp); else s1 = max(s1, sp); } else if (oc > R) continue;          // only behind the plane through the tip
      float b = dot(oa, d), D = b * b - dot(oa, oa) + R * R; if (D <= 0) continue; D = sqrt(D); s1 = max(s1, -b - D); s2 = min(s2, -b + D); if (s2 <= s1) continue;          // and only where light has come since the pulse left
      vec3 v = o - (k.a + k.d * R); float sm = -dot(v, d), h = sqrt(max(dot(v, v) - sm * sm, 0.) + sq(.03 + .5 * x)), a = airlight(h, s2 - sm) - airlight(h, s1 - sm);
      if (R > k.len) { float e = dot(oe, d), E = e * e - dot(oe, oe) + sq(R - k.len); if (E > 0) { E = sqrt(E); float t1 = max(s1, -e - E), t2 = min(s2, -e + E); if (t2 > t1) a -= airlight(h, t2 - sm) - airlight(h, t1 - sm); } }
      g += w * a * dot(v, v) / (dot(v, v) + 2); }          // less where it flies right past the lens: the fog there would hide everything
    sum += k.col * (k.power * g); }
  return sum * B.b.glow * (wet ? 1.6 : 1.);
}
// the pulse itself
vec3 needles(vec3 o, vec3 d, float S, float late, bool old, bool wet, float base) {
  vec3 sum = vec3(0);
  for (int i = 0; i < B.b.legs; i++) {
    Leg k = B.b.leg[i]; if (wet != k.n > 1.) continue; float t = (B.b.now - k.at - late) / k.n; if (t <= -1) continue; vec3 w = o - k.a; float c = dot(d, k.d), e = dot(k.d, w), f = dot(d, w), den = max(1 - c * c, 1e-4), at = clamp((e - c * f) / den, 0., k.len), s = dot(k.a + k.d * at - o, d);
    if (s < .02 || s > S) continue; float x = k.n * (t - at - (old ? s : 0.)); if (x < -B.b.motion || x > FROM[BODY] + B.b.motion) continue; vec3 y = o + d * s, gap = y - k.a - k.d * at; float r = .0065, wide = sqrt(r * r + sq((base + s) * pxAngle * .75) + (old ? sq(.007 * s) : 0.)), g = exp(-dot(gap, gap) / (wide * wide)) / wide; if (g < 1e-3) continue;
    const float far = base + s; float grain = 1.8 * far / (far + 5) * (.45 + 1.1 * tex3l(P.noise, REPEAT, y * 1.7, log2(max((base + s) * pxAngle * 128 * 1.7, 1.))).y); float I = body(x, B.b.motion + (base + s) * pxAngle) * g / max(sqrt(den), .05) * (1 + 5 * forward(c, .6)) * grain;
    sum += mix(k.col, vec3(lum(k.col) * 1.1 + .15), .25 + .45 * exp(-max(x, 0.) / .9)) * (I * k.power) * (wet ? exp(-s * B.b.sink) : vec3(1)); }
  return sum * B.b.dust;
}

// the place that was hit: small and dazzling for a moment. Where the three meet stands a single star, as long as the white light shines: one sees where all of it comes from
vec3 sparks(vec3 o, vec3 d, float S, float late, bool old, float base) {
  vec3 sum = vec3(0), all = vec3(0);
  for (int i = 0; i < B.b.lamps; i++) {
    Lamp q = B.b.lamp[i]; if (q.wide < 0) continue; if (white(q)) { all += q.col * flash(q, B.b.now - q.at - late - (old ? length(B.b.star.xyz - o) : 0.), .05); continue; }
    vec3 lo = q.p - o; float s = dot(lo, d); if (s < .01 || s > S + .06) continue; float u = B.b.now - q.at - late - (old ? s : 0.); if (u < -B.b.motion || u > 3.) continue; float w = max(min(.02, (base + s) * .008), (base + s) * pxAngle * .8), b2 = dot(lo, lo) - s * s; if (b2 > 9 * w * w) continue; q.hold = 0; sum += (q.col * .6 + lum(q.col) * .4) * flash(q, u, .05) * exp(-b2 / (w * w)) / (w * w); }
  vec3 lo = B.b.star.xyz - o; float s = dot(lo, d), w = max(min(.026, (base + s) * .0035), (base + s) * pxAngle * 1.2), b2 = dot(lo, lo) - s * s; if (s > .01 && s < S + .02 && b2 < 16 * w * w) sum += mix(all, vec3(lum(all)), .5) * (B.b.star.w * exp(-b2 / (w * w)));
  return sum * 4e-4;
}

// ---- the lanterns. How hard one shines, t: metres of light since bar 44. It glows, gathers itself for its shot, flares up with it and is spent for a while
float fired(float t, float fire) { float u = t - fire, m = B.b.motion + 1e-3; return u < 0 ? 1.6 * sq(smoothstep(-5., 0., u)) : 26 * sat(u / m + .5) * exp(-max(u, 0.) / 1.1) - .55 * exp(-max(u - 1, 0.) / 9); }
float shines(Lantern q, float t) { return 1 + fired(t, q.fire0) + fired(t, q.fire1); }
// its glass: every ring is a lens and shows the thread of light in the middle once more
vec3 glassy(Lantern q, vec3 p, vec3 d, float late, float fp) {
  const float SIZE = 1.15, DRUM = .150 * SIZE; vec3 x = p - q.p; float y = x.y / SIZE, b = abs(x.x * d.z - x.z * d.x) / max(length(d.xz), .05) / DRUM, a = abs(y), v = a < .048 ? y / .048 : a < .080 ? (a - .064) / .016 : a < .1115 ? (a - .09575) / .01575 : (a - .12725) / .01575;
  float fine = smoothstep(.03, .008, fp), ring = mix(.55, .30 + .9 * exp(-sq(v / .55)), fine), thread = exp(-sq(b / .16)) * mix(.5, exp(-sq(v / .42)), fine), s = shines(q, B.b.now - late), rim = sqrt(max(1 - b * b, 0.)); return B.b.lens * s * (q.col * (ring * (.35 + .65 * rim)) + mix(q.col, vec3(lum(q.col) + .35), .75) * (thread * 2.4));
}
vec3 iron(Hit h, vec3 p, vec3 d, float late, float fp) {
  float n = tex3l(P.noise, REPEAT, p * 5.3, 0).x; Mat m; m.alb = mix(vec3(.030, .028, .026), vec3(.075, .045, .028), smoothstep(.45, .75, n)); m.n = h.n; m.rough = .38 + .25 * n; m.ao = 1; m.wet = 0; Lantern q = B.b.lantern[h.seed & 3u]; vec3 l = q.p - p; float r = length(l); l /= r;
  return fromLamps(m, p, h.ng, -d, late, fp) + fromPulses(m, p, h.ng, -d, late) + m.alb * bounced(p, m.n, late) + brdf(m, -d, l) * max(dot(m.n, l), 0.) * q.col * (B.b.lens * shines(q, B.b.now - late - r) * 1.2 / (1 + 20 * r * r));
}
// the mist close by them glows; a lantern's steady light on a line, as with the pulses (its shots are balls of their own)
vec3 auras(vec3 o, vec3 d, float S, float late) {
  vec3 c = vec3(0); for (int i = 0; i < 3; i++) { Lantern q = B.b.lantern[i]; vec3 v = q.p - o; float sm = dot(v, d), h = sqrt(max(dot(v, v) - sm * sm, 0.) + .02); const float N = 1.1; float H = sqrt(h * h + N * N); c += q.col * (((atan((S - sm) / h) + atan(sm / h)) / h - (atan((S - sm) / H) + atan(sm / H)) / H)); } return c * B.b.aura;
}

// ---- the picture
// what laser_mist.comp has drawn in half size, put back with weights by distance; the water's distances are negative there, so that the two never mix
vec3 airAt(vec2 px, vec3 o, vec3 d, float S, bool wet, float jit) {
  vec2 q = px * .5 - .5; ivec2 i = ivec2(round(q)), hi = textureSize(T2[P.mistTex], 0) - 1; vec2 f = q - vec2(i) + .5; vec4 s = vec4(0); const float tol = .02 + .03 * S; vec2 W[3] = vec2[3]((1 - f) * .5, vec2(.5), f * .5);
  for (int k = 0; k < 9; k++) { ivec2 c = ivec2(k % 3, k / 3); vec4 m = texelFetch(T2[P.mistTex], clamp(i + c - 1, ivec2(0), hi), 0); s += vec4(m.rgb, 1) * (W[c.x].x * W[c.y].y + .001) * exp(-abs(m.a - (wet ? -S : S)) / tol); }
  return s.a > .02 ? s.rgb / s.a : balls(o, d, S, 0, false, wet, 32, jit) + halo(o, d, S, 0, wet);
}
struct Seg { vec3 o, d, T; float late, base; bool old, wet; };
vec3 look(vec3 o, vec3 d, bool wet, vec2 px, float jit, out float z, out uint id) {
  Seg st[7]; int n = 1, done = 0; st[0] = Seg(o, d, vec3(1), 0, 0, false, wet); vec3 L = vec3(0); z = 1e30; id = 0u; bool water = false;
  while (n > 0 && done < 18) {
    Seg s = st[--n]; const bool first = done++ == 0; Hit h = trace(s.o, s.d, first ? .002 : 1e-4, 200., 15u); vec3 p = s.o + s.d * h.t; float fp = (s.base + h.t) * pxAngle;
    float curv = 0; bool enter = !s.wet; if (B.b.crown >= 0) { vec3 a = (vec3(-P.waterMeshR, -.03, -P.waterMeshR) - s.o) / s.d, b = (vec3(P.waterMeshR, .06, P.waterMeshR) - s.o) / s.d, lo = min(a, b), hi = max(a, b); float t1 = min(hi.x, min(hi.y, hi.z)); CHit g;          // the splash, where the ray crosses its box
      if (max(lo.x, max(lo.y, lo.z)) < min(t1, h.t) && t1 > 0 && crownHit(B.b.crown, B.b.cv, B.b.ci, P.waterMeshR, s.o, s.d, 1e-5, h.t, g) && g.t < h.t - 1e-6) { h.t = g.t; h.kind = MESH; h.n = g.n; h.ng = g.ng; enter = g.enter; curv = g.curv; p = s.o + s.d * h.t; fp = (s.base + h.t) * pxAngle; } }
    const bool lantern = h.kind == HALL && (h.seed & ~3u) == 0x4c414d50u;
    if (first) { z = h.t; water = h.kind == PLANE; id = aaId((h.kind == HALL ? 1u + h.mat + 4u * (h.seed >> 28) : uint(h.kind) + 80u) + (s.wet ? 100u : 0u), h.n); } else if (done == 2 && water) id = aaId((h.kind == HALL ? 1u + h.mat + 4u * (h.seed >> 29) : 90u) + (s.wet ? 150u : 50u), h.n);
    vec3 air = first ? airAt(px, s.o, s.d, h.t, s.wet, jit) : balls(s.o, s.d, h.t, s.late, s.old, s.wet, 10, jit) + halo(s.o, s.d, h.t, s.late, s.wet);
    L += s.T * (air + needles(s.o, s.d, h.t, s.late, s.old, s.wet, s.base) + sparks(s.o, s.d, h.t, s.late, s.old, s.base)); if (!s.wet) L += s.T * auras(s.o, s.d, h.t, s.late); if (h.kind == NONE) continue; if (s.wet) s.T *= exp(-h.t * B.b.sink); float late = s.late + (s.old ? h.t * (s.wet ? IOR : 1.) : 0.);
    if (lantern) { L += s.T * (h.mat == 1u ? glassy(B.b.lantern[h.seed & 3u], p, s.d, late, fp) : iron(h, p, s.d, late, fp)); continue; }
    if (h.kind == HALL) { L += s.T * stone(h, p, s.d, late, fp); if (sunlit && done <= 2) id ^= 0x80000000u; continue; }
    if (h.kind == MESH) {                                 // glass: every ray in two
      if (s.wet) for (int i = 0; i < B.b.lamps; i++) { Lamp q = B.b.lamp[i]; float r = length(p - s.d * .5 * h.t - q.p); L += s.T * q.col * (B.b.glass * h.t * flash(q, B.b.now - q.at - s.late - r, .01) / (r + .02)); }
      float c = -dot(h.n, s.d), eta = enter ? 1 / IOR : IOR, k = eta * eta * (1 - c * c), F = k >= 1 ? 1. : fresnel(enter ? c : sqrt(1 - k), IOR); if (F * lum(s.T) > .012 && n < 7) { vec3 r = reflect(s.d, h.n); float g = dot(r, h.ng); if (g < .002) r = normalize(r + h.ng * (.004 - g)); st[n++] = Seg(p + h.ng * 1e-6, r, s.T * F, late, s.base + h.t, s.old, s.wet); }
      if (k < 1 && (1 - F) * lum(s.T) > .012 && n < 7) { vec3 q = refract(s.d, h.n, eta); float g = dot(q, h.ng); if (g > -.002) q = normalize(q - h.ng * (g + .004)); st[n++] = Seg(p - h.ng * 1e-6, q, s.T * (1 - F), late, s.base + h.t, s.old, enter); }
      if (first) id = aaId(200u, h.n); continue; }
    vec3 nn = s.wet ? -h.n : h.n; if (dot(nn, s.d) > -.004) nn = normalize(nn - s.d * (dot(nn, s.d) + .01)); float c = -dot(nn, s.d), s2 = s.wet ? sq(IOR) * (1 - c * c) : 0., F = s2 >= 1 ? 1. : fresnel(s.wet ? sqrt(1 - s2) : c, IOR), side = s.wet ? -1. : 1.; vec3 r = reflect(s.d, nn); r.y = side * max(side * r.y, .003); r = normalize(r);
    if (F * lum(s.T) > .004 && n < 7) st[n++] = Seg(p + vec3(0, side * .0005, 0), r, s.T * F, late, s.base + h.t, true, s.wet);
    if (F < 1 && (1 - F) * lum(s.T) > .01 && n < 7) { vec3 q = refract(s.d, nn, s.wet ? IOR : 1 / IOR); st[n++] = Seg(p - vec3(0, side * .0005, 0), q, s.T * (1 - F), late, s.base + h.t, s.old, !s.wet); }
  }
  return L;
}
// The lens sits half in the water: where its front glass meets the surface, the picture is cut. There the water climbs the glass by a millimetre and bends what is seen through it, at last back into the water.
// The line is straight and stays where it is: nothing may look like a swell. Returns whether a ray starts in the water, moves its start to that side of the surface and turns it
bool dips(inout vec3 o, inout vec3 d) {
  bool wet = P.pos.y < 0;
  if (B.b.split != 0) {
    vec3 ahead = normalize(vec3(P.fwd.x, 0, P.fwd.z)), x = P.pos + d * (B.b.port / max(dot(d, ahead), .1)); float e = x.y / (B.b.port * .007); wet = e < 0;
    if (e >= 0 && e < 1) { float f = .5 * PI * pow(1 - e, .8); vec3 n = ahead * cos(f) + vec3(0, sin(f), 0), q = dot(d, n) > 0 ? refract(d, -n, IOR) : vec3(0); wet = dot(q, q) < .5; d = wet ? reflect(d, n) : q; if (wet) d.y = min(d.y, -1e-3); } }
  o.y = wet ? min(o.y, -.0005) : max(o.y, .0005); return wet;
}
