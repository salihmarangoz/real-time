// What a ray sees in the dark room: surfaces, glass and what is in it, the hole
#include "city/room.glsl"
float fresnel(float c, float f0) { return f0 + (1 - f0) * pow(1 - sat(c), 5.); }
vec3 fresnel3(float c, vec3 f0) { return f0 + (1 - f0) * pow(1 - sat(c), 5.); }
vec3 gloss(vec3 e, vec3 w, vec3 n, vec3 d, float a, vec3 f0) { // GGX, for the hole itself as a lamp; a: roughness squared
  vec3 v = -d, h = normalize(v + w); float nl = dot(n, w), nv = max(dot(n, v), .02), nh = dot(n, h); if (nl <= 0) return vec3(0); a = a * a; float q = nh * nh * (a - 1) + 1; return e * nl * fresnel3(dot(v, h), f0) * a / (PI * q * q) / (2 * (nl * sqrt(nv * nv * (1 - a) + a) + nv * sqrt(nl * nl * (1 - a) + a)) + 1e-5);
}
vec3 gloss(vec3 e, vec3 w, vec3 n, vec3 d, float a) { return gloss(e, w, n, d, a, vec3(.04)); }
// A surface seen along d after a way of t: what its colour gives back, and what it mirrors. One mirror ray; where the surface is rough, the picture on the wall is taken blurred to match
bool inShadow = false;                                             // does this surface lie in the shadow of something
vec3 look(Hit h, vec3 X, vec3 d, float t, float pa) {
  Mat m = material(h, X, d, t * pa); vec3 w, e = holeLight(X, h.ng, 0, w); inShadow = shaded; vec3 c = m.alb / PI * (e * max(dot(m.n, w), 0.) + indirect(h, m.n) + rim(X, m.n)); if (m.thru.r > 0) c += m.thru / PI * behind(X, h.ng); if (h.type == PLASTER || h.type == LINEN) return c;
  uint k = h.num >> 6 & 63u; c += gloss(e, w, m.n, d, sqrt(sq(sq(m.rough)) + (h.type == CHINA ? sq(t * pa / .02) : h.type == STORE ? sq(t * pa / .06) : 1e-4)), m.f0) * (h.type == STORE && (k == GOLD || k == TIN || k == STEEL) ? m.alb * 18 : vec3(1)); if (h.type == BEAM || h.type == PAINTED || h.type == SCAN || h.type == DARK || h.type == DRIED || h.type == STORE) return c;
  bool floor_ = h.type == FLOOR, metal = h.type == METAL; vec3 f = metal ? fresnel3(-dot(m.n, d), m.f0) : vec3((fresnel(-dot(m.n, d), .04) - (h.type == CHINA ? 0. : .045)) * mix(1., .30, m.rough) * (floor_ ? .8 : 1.)); if (f.r <= .001) return c; vec3 n = normalize(mix(h.n, m.n, floor_ ? .15 : .5)), r = reflect(d, n); if (dot(r, h.ng) <= .01) r = normalize(r + h.ng * (.02 - dot(r, h.ng))); Hit q = trace(X + h.ng * 1e-3, r, 0, floor_ ? 1.2 : 12, 1u); if (!q.some) return c; if (floor_) f *= exp(-q.t / .35);      // oiled boards mirror what stands on them, not the room
  vec3 Y = X + r * q.t; float s = sq(m.rough) * .9 * q.t; return c + f * radiance(q, Y, r, max(s, (t + q.t) * pa), s / max(Y.x, .3));
}
// Glass and what is in it: bent at every surface; a liquid takes its colour out of the light, and is a little cloudy. The first surface also mirrors the room and the hole
const vec3 CLOUDY[8] = vec3[8](vec3(0), vec3(1.1, 1.15, .8), vec3(1.5, .1, .1), vec3(2.1, 1, .25), vec3(1.7, .8, .09), vec3(4.4, 3.4, .7), vec3(.8, .2, .05), vec3(4, .5, 1.2));      // how much light comes back out of a metre of it
vec3 through(Hit h, vec3 o, vec3 d, float pa) {
  vec3 w = vec3(1), c = vec3(0), in_ = vec3(0), e, s; float way = 0; uint now = 0u; bool lit = false; noGlass = true;      // in_: the light that gets into the jar, now: the liquid we are in; e, s: what the hole sends here, from where; lit: it does get here
  for (int i = 0; i < 7; i++) {
    vec3 X = o + d * h.t; way += h.t; if (!h.some) break; if (now > 0u) { vec3 a = exp(-.5 * h.t * LIQUIDS[now].rgb); w *= a; c += w * in_ / PI * CLOUDY[now] * h.t; w *= a; }
    if (h.type != GLASS && h.type != THIN) { Mat m = material(h, X, d, way * pa); if (h.type != STORE) e = holeLight(X, h.ng, 0, s); else e *= lit ? reached(X, h.ng) * exp(-.006 * LIQUIDS[now].rgb) : vec3(0); c += w * m.alb / PI * (e * max(dot(m.n, s), 0.) + indirect(h, m.n) + rim(X, m.n) + (h.type == STORE ? (now > 0u ? .4 : .6) * in_ : vec3(0))); break; }      // what lies in a liquid lies close to the glass
    uint l = filled(h.num); float n = LIQUIDS[l].w; bool thin = h.type == THIN; vec3 u = thin ? d : refract(d, h.n, h.enter ? 1 / n : n), r = reflect(d, h.n); bool on = dot(u, u) > .5;
    if (i == 0 || thin) {
      float f = fresnel(-dot(h.n, d), .042); if (i == 0) { e = holeOpen(X, s); lit = lum(e) * R.exposure > 1e-6 && reached(X, h.ng) > 0; in_ = (lit ? e * sat(2 * dot(h.n, s)) : vec3(0)) + h.glow; } if (lit) c += w * gloss(e, s, h.n, d, .015 + way * pa / .04);
      if (i == 0 && f > .08) { if (dot(r, h.ng) < .02) r = normalize(r + h.ng * .05); Hit q = trace(X + h.ng * 1e-4, r, 0, 12, 1u); if (q.some) c += f * radiance(q, X + r * q.t, r, (way + q.t) * pa, 0); } w *= 1 - f; }
    now = !thin && h.enter == on ? l : 0u; d = on ? u : r; o = X + d * 2e-5; h = trace(o, d, 0, 12, 3u); }
  noGlass = false; return c;
}
// The hole: the bolt of a ring pull sat here. A clean bore of 8 mm, countersunk from the inside, 20 mm wide and 6 mm deep, in bare wood; the paint ends at its edge. Returns how much of the pixel it covers; glow: light on the board round it.
// So near to the lens the edges of bore and countersink are out of focus when the city is sharp, and the other way round: what share of the lens looks through is worked out here,
// and how the bore's edge moves while the shutter is open: the lens must not smear the bright city over it. open: here the picture stands still
float hole(vec3 o, vec3 d, float pa, vec3 glow, inout float t, out vec3 c, out bool open) {
  c = vec3(0); open = false; if (d.x >= -1e-4) return 0.; float a = max((.006 - o.x) / d.x, 0.), b = -o.x / d.x; if (b < 0 || a > t + 1e-3) return 0.;
  vec2 p = (o + d * a).yz - R.hole.yz, q = (o + d * b).yz - R.hole.yz, v = p / max(length(p), 1e-6); float wide = .010 + .0007 * (n3(vec3(v * 1.7, 1.)) - .5) + .0002 * (n3(vec3(v * 5, 5.)) - .5), top = mix(R.radius, wide, min(o.x / .006, 1.)); float r0 = length(q), r1 = length(p), e = max(.5 * R.open * abs(1 - o.x / R.focus), .5 * pa * b) + .4 * R.radius * (1 - R.zoom), at = R.radius * .5 * (1 + R.zoom), in_ = smoothstep(at + e, at - e, r0);
  float cover = a > 0 ? smoothstep(wide + e, wide - e, r1) : 1.; if (cover <= 0 && in_ <= 0) return 0.;
  float s = sat((r0 - R.radius) / max(top - R.radius - (r1 - r0), 1e-5)); vec2 u = normalize(mix(q, p, s) + 1e-7); vec3 n = normalize(mix(vec3(1, -u), vec3(1, 0, 0), .7 * smoothstep(.80, 1., s))), near = rim(vec3(0, R.hole.yz + u * max(mix(R.radius, top, s), .0045)), n);      // where on the cone; its outer edge is a hair round
  vec2 at_ = mix(q, p, s); float fibre = .65 * n3(vec3(at_.y * 2400, at_.x * 170, 3.)) + .35 * n3(vec3(at_.y * 7000, at_.x * 400, 7.));
  vec3 wood = mix(vec3(.16, .085, .045), vec3(.040, .022, .012), fibre) * (.7 + .3 * s) / PI * (glow * (.55 + .45 * s) + near) + vec3(.85, .45, .21) * lum(near) * .10 * smoothstep(.002, .02, o.x) * exp(-max(r0 - R.radius, 0.) / .0006);
  t = mix(b, a, s); c = mix(wood, in_ > 0 ? view(d, max(pa, R.open / R.focus)) * R.blaze : vec3(0), in_); open = r0 * .5 * (1 + R.zoom) < at + e; return max(cover, in_);
}
