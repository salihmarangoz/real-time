// The strokes' light in wet air and on surfaces. A piece's emission is a difference of the wave table, so fronts are exact;
// a point sees only the part of the channel above the roofs (hStar).
const int NSEG = 5;
struct Seg { vec3 l; float r; vec3 e; float w, h; vec3 a, b; };           // direction to it, its distance, light arriving per area facing it, its angular length, the height of its upper end; directions to its ends

// cuts the visible, lit part of stroke k below the cloud into pieces, as seen from X 'late' metres ago
int segments(int k, vec3 X, float late, float hs, out Seg g[NSEG]) {
  vec2 q = X.xz - boltAxis(k, X.y); float rho = max(length(q), 2.), hi, y0 = SKY.s[k].foot.y; if (!litTo(k, rho, X.y, P.s[k].ct - late, hi)) return 0; float lo = max(hs, y0); hi = min(hi, BASE); if (hi - lo < .01) return 0;
  float a = atan((lo - X.y) / rho), b = atan((hi - X.y) / rho), t0 = a, u = strokeU(k, rho, X.y, lo) + late; vec3 F = waveF(SKY.s[k].wave, u);
  for (int i = 0; i < NSEG; i++) { float f = float(i + 1) / float(NSEG), t1 = mix(a, b, 1 - sq(1 - f)), h1 = X.y + rho * tan(t1), u1 = strokeU(k, rho, X.y, h1) + late, tm = .5 * (t0 + t1), r = rho / cos(tm), du = u1 - u; vec3 F1 = waveF(SKY.s[k].wave, u1);
    g[i].l = vec3(-q.x / rho * cos(tm), sin(tm), -q.y / rho * cos(tm)); g[i].a = vec3(-q.x / rho * cos(t0), sin(t0), -q.y / rho * cos(t0)); g[i].b = vec3(-q.x / rho * cos(t1), sin(t1), -q.y / rho * cos(t1)); g[i].r = r; g[i].h = h1; g[i].w = t1 - t0; g[i].e = (abs(du) > .5 ? (F1 - F) / du : waveAt(SKY.s[k].wave, .5 * (u + u1), 1.)) * ((t1 - t0) / rho * farther(r) * strong(k, X.y + rho * tan(tm))); F = F1; u = u1; t0 = t1; }
  return NSEG;
}
// The rain between o and o + d S: light of the strokes scattered towards the eye; near gets the part before Sn. late: every
// metre further on is a metre earlier (all parts of a path but the first), and the glow close round the channel is blurred, for these are the few rays of rough mirrors. Steps are even in asinh of the distance to the channel;
// each takes the mean emission over all the path lengths in it, for the shell of light behind a short pulse is thinner than a step.
vec3 rain2(vec3 o, vec3 d, float Sn, float S, float delay, bool late, int N, float jit, out vec3 near) {
  vec3 sum = vec3(0); near = vec3(0); float dh = max(length(d.xz), 1e-3), ext = airMean(); if (d.y > 1e-4) S = min(S, (BASE + 160 - o.y) / d.y);
  for (int k = 0; k < SKY.live; k++) {
    if (SKY.s[k].air == 0) continue; vec3 J = SKY.s[k].foot, a = J - o; J.y += FOOT * .5; float b = dot(a, d), aa = dot(a, a), C = P.s[k].ct - delay + 1, s0 = 0, s1 = S; if (C <= 1) continue; C += FOOT;
    if (!late) { float q = C * C - aa + b * b; if (q <= 0) continue; q = sqrt(q); s0 = max(0., b - q); s1 = min(S, b + q); } else { if (C * C <= aa) continue; s1 = min(S, (C * C - aa) / (2 * (C - b))); }      // inside the sphere of first light
    if (s1 <= s0) continue; float sm = dot(a.xz, d.xz) / (dh * dh), side = abs(a.x * d.z - a.z * d.x) / dh; vec2 x = a.xz; for (int j = 0; j < 2; j++) { x = boltAxis(k, o.y + d.y * clamp(sm, s0, s1)) - o.xz; sm = dot(x, d.xz) / (dh * dh); } float B = max(abs(x.x * d.z - x.y * d.x) / dh, 40.) / dh, v0 = asinh((s0 - sm) / B), dv = (asinh((s1 - sm) / B) - v0) / N, fold = late ? 1. : curtains(o, d, clamp(sm, s0, s1), B * dh, s0, s1);      // the rain hangs in folds
    for (int i = 0; i < N; i++) {
      float v = v0 + dv * (i + jit), s = sm + B * sinh(v), ds = B * cosh(v) * dv; vec3 X = o + d * s; vec2 qf = X.xz - J.xz, q = X.xz - boltAxis(k, X.y); float rf = max(length(qf), 2.), r = max(length(q), late ? 40 + .2 * s : boltAxis3(k, X.y).z), dl = delay + (late ? s : 0.), hi; if (!litTo(k, r, X.y, P.s[k].ct - dl, hi)) continue;
      float lo = max(hStar(k, qf, rf, X.y, side * ds * dh / (rf * rf)), J.y - FOOT * .5); hi = min(hi, BASE); if (hi <= lo) continue; float dens = airDensity(X, ds) * curtain(X); if (dens < 1e-7) continue;
      float ta = atan((lo - X.y) / r), tb = atan((hi - X.y) / r), tp = ta, uA = strokeU(k, r, X.y, lo) + dl; vec2 dir = -q / r; vec3 FA = waveF(SKY.s[k].wave, uA), e = vec3(0);
      for (int j = 1; j < 4; j++) { float t = mix(ta, tb, j == 1 ? .5 : j == 2 ? .85 : 1.), h = X.y + r * tan(t), u = strokeU(k, r, X.y, h) + dl, tm = .5 * (t + tp), cm = cos(tm), du = u - uA, c = dot(d, vec3(dir.x * cm, sin(tm), dir.y * cm)), wide = max(ds * abs(c - (late ? 1. : 0.)), .5); vec3 F = waveF(SKY.s[k].wave, u); e += (abs(du) > wide ? (F - FA) / du : waveAt(SKY.s[k].wave, .5 * (u + uA), wide)) * ((t - tp) * strong(k, h) * airPhase(c)); FA = F; uA = u; tp = t; }
      vec3 c = e * (fold * ds / r * dens * farther(r) * exp(-ext * s)); sum += c; near += c * clamp((Sn - s) / ds + .5, 0., 1.);
    }
  }
  return sum;
}
vec3 rain(vec3 o, vec3 d, float S, float delay, bool late, int N, float jit) { vec3 n; return rain2(o, d, S, S, delay, late, N, jit, n); }
// The street lamps' light in the wet air: the map of the ground, blurred the more the higher the air
vec3 smog(vec3 o, vec3 d, float S, float jit) {
  if (P.smog <= 0 || P.lights <= 0) return vec3(0); if (d.y > 1e-4) S = min(S, (1000 - o.y) / d.y); S = min(S, 12000.); vec3 L = vec3(0); float ext = airMean(); const int N = 12;
  for (int i = 0; i < N; i++) { float u = (float(i) + jit) / N, s = S * u * u, ds = S * 2 * u / N, y = max(o.y + d.y * s, 0.); vec3 X = o + d * s; L += streets(X, log2(max(max(y, 14.), ds * .35) * .5)) * grid(X, 0) * (airDensity(X, ds) * curtain(X) * (exp(-y / 45) + .25 * exp(-y / 300)) * exp(-ext * s) * ds); }
  return mix(vec3(lum(L)), L, .65) * P.smog / (4 * PI);      // many kinds of lamps shine into the same air
}
