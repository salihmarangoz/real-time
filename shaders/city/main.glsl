// What stands and lies there: city, sea, cloud ceiling, seen through one pixel. The rain in front of it is added later
// (air.comp), so that a pixel with an edge in it needs its many samples for the surfaces only.
#include "scene.glsl"
#include "light.inc.glsl"
#include "sea.glsl"
#include "surface.glsl"

int horizon = 4;                                               // steps in search of the lowest piece of a channel that a point sees
// A surface in its own frame (along, up, out of it): F; the eye in it: e; scatter of its slopes: var
struct Facet { mat3 F; vec3 e; vec2 var, inv; float Le; };
Facet facet(Mat m, Hit h, vec3 d) { Facet f; vec3 U = normalize(m.side - m.n * dot(m.side, m.n)), V = cross(m.n, U); if (dot(V, h.B) < 0) V = -V; f.F = mat3(U, V, m.n); f.e = -d * f.F; f.e.z = max(f.e.z, .04); f.var = m.var + .5 * sq(sq(m.rough)) + 1e-6; f.inv = 1 / sqrt(f.var); f.Le = smithL(f.e.z, length(f.e.xy), dot(f.var, f.e.xy * f.e.xy) / max(dot(f.e.xy, f.e.xy), 1e-6)); return f; }
// What a piece of channel does on it: dull light, and its image drawn out by the slopes (the mean of their Gaussian along the piece's line in slope space, as in the sea)
vec3 shine(Mat m, Facet f, Seg s) {
  vec3 l = s.l * f.F; if (l.z <= 0) return vec3(0); float side = l.x > 0 ? m.hor.x * l.x : -m.hor.y * l.x, up = l.y > 0 ? m.hor.z * l.y : -m.hor.w * l.y, sh = smoothstep(-.06, .10, l.z - max(side, up)); if (sh <= 0) return vec3(0);
  vec3 a = s.a * f.F + f.e, b = s.b * f.F + f.e, hv = normalize(f.e + l); vec2 A = -a.xy / max(a.z, .02) * f.inv, B = -b.xy / max(b.z, .02) * f.inv, W = 1 / sqrt(f.var + .012); float hz2 = hv.z * hv.z, Fr = m.f0 + (1 - m.f0) * pow(1 - sat(dot(f.e, hv)), 5.), G = 1 / (1 + f.Le + smithL(l.z, length(l.xy), dot(f.var, l.xy * l.xy) / max(dot(l.xy, l.xy), 1e-6)));
  float P22 = lineMean(A, B, f.inv.x * f.inv.y) + .10 * lineMean(A / f.inv * W, B / f.inv * W, W.x * W.y);      // the second: the air that glows round the channel
  return s.e * sh * (l.z * m.alb / PI + m.film * min(Fr * G * P22 / (4 * hz2 * hz2 * f.e.z), 400.));
}
bool hides(int k, vec3 o, float y) { vec2 q = boltAxis(k, y); vec3 e = vec3(q.x, y, q.y) - o; float l = length(e); return blocked(o, e / l, l); }
vec3 own; float even;                                          // what the surface shaded last sends out itself; the strokes' light on it without all its relief, for edges.comp
vec3 shade(Hit h, vec3 X, vec3 d, float late, float fp) {
  Mat m = material(h, X, d, fp, late); Facet f = facet(m, h, d); own = m.emit; even = 0; vec3 v = -d, o = X + h.ng * (.03 + 2e-5 * h.t), c = m.emit + (m.alb / PI * skyLight(X, m.n, late) * m.open + skyLight(X, reflect(d, m.n), late) / PI * (m.f0 + (1 - m.f0) * pow(1 - sat(f.e.z), 5.)) * (1 - m.rough) * m.film) * P.ambient;
  for (int k = 0; k < SKY.live; k++) {                         // first as if nothing stood in between: rays only for the piece of the channel that matters here. A few per cent get everywhere, thrown back by the walls and streets around: up to 200 m later, so without the sharp front
    if (SKY.s[k].air == 0 || P.s[k].ct - late < distance(X, SKY.s[k].foot) * .95) continue; float y0 = SKY.s[k].foot.y, lo = y0, hi = y0, L = 0, flat_L = 0; vec3 all = vec3(0);
    { Seg s[NSEG]; int n = segments(k, X, late, y0, s); float wide = 0, rho = max(length(X.xz - boltAxis(k, X.y)), 2.); for (int i = 0; i < n; i++) { vec3 e = shine(m, f, s[i]); float l = lum(e); all += e; wide += s[i].w * farther(s[i].r) * strong(k, s[i].h); flat_L += lum(s[i].e) * max(dot(h.ng, s[i].l), 0.) * .06; if (l > .05 * L) { if (L <= .02 * l) lo = i > 0 ? s[i - 1].h : y0; hi = s[i].h; } L += l; }
      if (n > 0) c += m.alb * waveAt(SKY.s[k].wave, strokeU(k, rho, X.y, s[n / 2].h) + late + 100, 200) * vec3(1.15, 1., .82) * (wide / rho * .022 / PI * m.open); }
    if (L * P.exposure < .002 || L < .015 * lum(c) || hides(k, o, hi - .02 * (hi - lo))) continue; if (!hides(k, o, lo + .02 * (hi - lo) + .5)) { c += all; even += flat_L; continue; }
    for (int i = 0; i < horizon; i++) { float y = mix(lo, hi, .45); if (hides(k, o, y)) lo = y; else hi = y; }
    Seg s[NSEG]; int n = segments(k, X, late, mix(lo, hi, .45), s); for (int i = 0; i < n; i++) { c += shine(m, f, s[i]); even += lum(s[i].e) * max(dot(h.ng, s[i].l), 0.) * .06; }
  }
  return c;
}
vec3 far(vec3 o, vec3 d, float late, float jit) {              // a ray that a rough mirror sent out
  Hit h = trace(o, d, .2, 30000.); vec3 c = h.kind == CITY ? shade(h, o + d * h.t, d, late + h.t, h.t * .04) * exp(-airMean() * h.t) : h.kind == NONE ? skyMirror(o, d, 0, late) : vec3(0); return c + rain(o, d, min(h.t, 30000.), late, true, 5, jit);
}
// What the sea mirrors of the world, without its reflectance F: one ray, noisy, to be blurred. m, S: the waves there
vec3 mirrored(vec3 X, vec3 d, vec2 m, vec3 S, float F, float delay, vec2 jit) {
  vec3 L = root(S), E = vec3(0); vec2 z = sqrt(-2 * log(1 - jit.x * .985)) * vec2(cos(TAU * jit.y), sin(TAU * jit.y)), s = m + vec2(L.x * z.x, L.y * z.x + L.z * z.y); vec3 n = normalize(vec3(-s.x, 1, -s.y)); if (dot(d, n) >= 0) return E;
  int keep = horizon; horizon = 1; lampsOff = true; vec3 r = reflect(d, n); if (r.y < .002) { r.y = .002 - r.y * .5; r = normalize(r); } E = far(X + vec3(0, .1, 0), r, delay + .01, fract(jit.x * 5.3 + jit.y * 3.7)); horizon = keep; lampsOff = false;
  return fresnel(dot(-d, n), IOR) * E / (1 + lum(E) * P.exposure * .3) / F;      // small things far brighter than white would be found by few pixels only
}
vec2 seaM; vec3 seaS, seaE; float seaF; bool seaRay = true;     // the waves found last, for the lamps' reflections; what they mirror of the world and how well; whether to send a ray for that
vec3 sea(vec3 X, vec3 d, float t, float delay, vec2 jit) {      // without seaE * seaF
  float a = t * pxAngle, sy = max(-d.y, 1e-3); vec2 fw = normalize(d.xz), sd = vec2(-fw.y, fw.x), m; vec3 S, v = -d; seaAt(X.xz, sd * a, fw * a / sy, m, S); S.xy += 2e-6; seaM = m; seaS = S;
  vec3 c = seaStrokes(X, v, m, S, delay, a), mn = normalize(vec3(-m.x, 1, -m.y)), E = skyLight(X, vec3(0, 1, 0), delay), W = vec3(0); seaF = max(fresnel(max(dot(v, mn), .01), IOR), .02); seaE = seaRay && P.mirrored != 0 ? mirrored(X, d, m, S, seaF, delay, jit) : vec3(0);
  for (int k = 0; k < SKY.live; k++) { if (SKY.s[k].air == 0 || seaLo[k] < 0) continue; Seg s[NSEG]; int n = segments(k, X, delay, seaLo[k], s); for (int i = 0; i < n; i++) { E += s[i].e * max(s[i].l.y, 0.); vec3 hv = v + s[i].l; vec2 z = -hv.xz / max(hv.y, 1e-3) - m; hv = normalize(hv); W += s[i].e * (fresnel(dot(v, hv), IOR) * .4 / (PI * sq(.4 + dot(z, z)) * 4 * sq(sq(hv.y)) * max(v.y, .05))); } }
  vec2 lane = vec2(dot(X.xz, vec2(-.34, .94)) * .15, dot(X.xz, vec2(.94, .34))); float gust = cloudy(vec3(lane.x, 0, lane.y), .0065, a / max(sy, .1)).x * .75 + cloudy(vec3(lane.x, 40, lane.y), .023, a / max(sy, .1)).x * .25;      // the wind lays it out in lanes, smooth water between them
  float wet = P.spray * (.35 + 1.3 * rainAt(X, 0.)) * mix(.45, 1.35, smoothstep(.25, .75, gust));      // where the rain falls hard, every drop leaves its little rings: steep ripples that throw a stroke's light to all sides, each as bright as the wave it rides on turns it
  if (P.mirrored == 0) { vec3 r = reflect(d, mn); r.y = max(r.y, .3); c += lum(skyMirror(X, normalize(r), 0., delay)) * vec3(.62, .95, 1.6) * (seaF * 1.8); }      // nobody sends rays: at least the glow of the clouds, cooler and stronger than it is, or water without a stroke's light is a hole in the picture
  return c + E * P.seaDiffuse / PI * vec3(.55, .85, 1.) + W * (30 * wet);
}
vec3 rayAt(vec2 px, out float l) { vec2 q = px / vec2(P.w, P.h) * 2 - 1; vec3 d = P.fwd + P.right * q.x * P.tx - P.up * q.y * P.ty; l = length(d); return d / l; }
vec3 surface(Hit h, vec3 d, vec2 px, float rnd) {             // through the air's extinction, without the light in the air
  vec3 X = P.pos + d * h.t; if (h.kind == NONE) { float f; return skyView(px / vec2(P.w, P.h), f).rgb * exp(-airMean() * min(f, 40000.)); } return (h.kind == SEA ? sea(X, d, h.t, 0., vec2(rnd, fract(rnd * 7.31))) + seaE * seaF : shade(h, X, d, 0., h.t * pxAngle)) * exp(-airMean() * h.t); }
// 8 x 4 neighbours share 32 well spread pairs of numbers (Sobol); few: only every second pixel (1) or fourth (2) counts
vec2 spread(ivec2 p, int few) { uint i = uint(few == 2 ? (p.x >> 2 & 1) + 2 * (p.y & 3) : (p.x >> 1 & 3) + 4 * (p.y & 3) + 16 * (p.x + p.y & 1)), r = 0, n = i; for (uint v = 1u << 31; n != 0; n >>= 1, v ^= v >> 1) if ((n & 1) != 0) r ^= v; return vec2(bitfieldReverse(i), r) / 4294967296. + 1. / 64; }
float grainAt(ivec2 p) { return fract(52.9829189 * fract(dot(vec2(p) + 5.588238 * float(P.frame & 63), vec2(.06711056, .00583715)))); }
