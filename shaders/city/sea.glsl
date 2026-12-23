// The sea: an FFT wave field, filtered over the footprint of a pixel into a mean slope and the covariance of the rest. The
// strokes' reflections are integrated along the channel in slope space (a line through a Gaussian): sharp in calm water, a
// glittering road in rough water, never noisy.
void seaAt(vec2 p, vec2 gx, vec2 gy, out vec2 m, out vec3 S) {  // S: xx, zz, xz
  gx *= max(mix(1., length(gy) / max(length(gx), 1e-6), smoothstep(2., 14., length(gy))), 1.);      // far out only waves that run across the view would survive the pixel's long footprint, as a hatch: there it is as wide as long
  m = vec2(0); S = vec3(0); float reach = max(length(gx), length(gy));      // a pixel that sees more than one tile of waves would show how they repeat: those waves count as roughness only
  float mixed = 1.6 * (sin(dot(p, vec2(.019, .007))) + sin(dot(p, vec2(-.008, .023)) + 1.3) + sin(dot(p, vec2(.013, -.017)) + 4.1));      // the 97 m tile comes twice, turned a little, now one and now the other: else its rows show from above
  vec2 g0 = p * .0011 + .3; float gust = tex3l(P.noise, REPEAT, vec3(g0.x, .2, g0.y), 0).x * .65 + tex3l(P.noise, REPEAT, vec3(g0.y * 4.3, .7, g0.x * 2.9), 0).x * .35; gust = mix(.55, 1.6, smoothstep(.3, .7, gust));      // the wind comes in gusts: patches of rough water between calmer ones
  for (int i = 0; i < 5; i++) { int c = i == 4 ? 1 : i; float an = SEA_A[c] + (i == 4 ? .3 : 0.), ca = cos(an), sa = sin(an), il = 1 / SEA_L[c], w = P.seaAmp[c] * (i == 0 ? 1. : gust) * (i == 1 ? cos(mixed) : i == 4 ? sin(mixed) : 1.); mat2 R = mat2(ca, sa, -sa, ca);
    if (reach * il > 1.1) { vec3 v = tex2l(P.sea2[c], REPEAT, vec2(.5), 9).xyz; mat2 C = transpose(R) * mat2(v.x, v.z, v.z, v.y) * R; S += w * w * vec3(C[0][0], C[1][1], C[0][1]); continue; }
    vec2 u = R * p * il + (i == 4 ? vec2(.43, .18) : vec2(0)), ux = R * gx * il, uy = R * gy * il; vec3 a = tex2g(P.sea[c], ANISO, u, ux, uy).xyz, b = tex2g(P.sea2[c], ANISO, u, ux, uy).xyz;
    a.xy *= smoothstep(1.1, .4, reach * il); vec3 v = max(b - vec3(a.x * a.x, a.y * a.y, a.x * a.y), vec3(0, 0, -1e9)); m += w * (a.xy * R); mat2 C = transpose(R) * mat2(v.x, v.z, v.z, v.y) * R; S += w * w * vec3(C[0][0], C[1][1], C[0][1]); }
}
float erfa(float x) { float a = abs(x), t = 1 + a * (.278393 + a * (.230389 + a * (.000972 + a * .078108))); t *= t; return sign(x) * (1 - 1 / (t * t)); }
float smithL(float c, float s, float var) { float v = c / max(s * sqrt(2 * var), 1e-5); if (v > 3) return 0; return (exp(-v * v) - v * sqrt(PI) * (1 - erfa(v))) / (2 * v * sqrt(PI)); }     // Gaussian slopes
vec3 root(vec3 S) { float a = sqrt(S.x), b = S.z / a; return vec3(a, b, sqrt(max(S.y - b * b, 1e-9))); }      // of a covariance
vec2 white(vec2 s, vec3 L) { float x = s.x / L.x; return vec2(x, (s.y - L.y * x) / L.z); }      // slopes in units of their scatter
float lineMean(vec2 A, vec2 B, float z) {                      // mean density of slopes along a straight line
  vec2 e = B - A; float l = length(e); if (l < .01) return exp(-.5 * dot(A, A)) * z / TAU; e /= l; float ta = dot(A, e), d2 = dot(A, A) - ta * ta; return exp(-.5 * d2) * .5 * (erfa((ta + l) * .70711) - erfa(ta * .70711)) / l * z / sqrt(TAU);
}
vec2 slopeFor(vec3 v, vec3 l) { vec3 h = v + l; return -h.xz / max(h.y, 1e-4); }
float slopeVar(vec3 S, vec2 d) { return S.x * d.x * d.x + S.y * d.y * d.y + 2 * S.z * d.x * d.y; }

// hStar for a point of the sea, exact where it matters: a texel of the map is up to 40 m long, and a bridge or a quay would throw a shadow like a comb.
// Where its four neighbours disagree, rays look for the edge between them. Not where the sea sends rays for what it mirrors: from there one sees no single shadows
float hSea(int k, vec3 X, vec2 q, float r, float dphi) {
  int M = P.s[k].map[0]; if (P.mirrored != 0) return hStar(k, q, r, 0., dphi); ivec2 n = textureSize(T3[nonuniformEXT(M)], 0).xy, i = ivec2(floor(vec2(fract(atan(q.y, q.x) / TAU) * n.x, sqrt(r / P.s[k].R) * n.y) - .5)); float a = 1e9, b = 0;
  for (int j = 0; j < 4; j++) { float h = texelFetch(T3[nonuniformEXT(M)], ivec3((i.x + (j & 1) + n.x) % n.x, clamp(i.y + (j >> 1), 0, n.y - 1), 0), 0).r; a = min(a, h); b = max(b, h); } if (b - a < 8 || a > 6 * P.s[k].low) return hStar(k, q, r, 0., dphi);
  vec3 o = vec3(X.x, 1, X.z); float z = a, c = b = min(b, a + 6 * P.s[k].low); int j = 0;      // from the top down to the first thing in the way: what shines through below a bridge's deck doesn't count
  for (; j < 7; j++) { float m = mix(c, z + 1, sq(float(j) / 6)); vec3 e = vec3(SKY.s[k].foot.x, m, SKY.s[k].foot.z) - o; float l = length(e); a = m; if (blocked(o, e / l, l - 2)) break; b = m; } if (j == 7 || j == 0) return j == 0 ? c : z;
  for (j = 0; j < 4; j++) { float m = .5 * (a + b); vec3 e = vec3(SKY.s[k].foot.x, m, SKY.s[k].foot.z) - o; float l = length(e); if (blocked(o, e / l, l - 2)) a = m; else b = m; } return b;
}
float seaLo[4];                                                // what it found for each stroke; negative: no light from there yet
vec3 seaStrokes(vec3 X, vec3 v, vec2 m, vec3 S, float delay, float wide) {      // wide: metres a pixel covers, sideways
  vec3 sum = vec3(0); float vh = length(v.xz), Lv = smithL(v.y, vh, slopeVar(S, v.xz / max(vh, 1e-4)));
  for (int k = 0; k < SKY.live; k++) {
    if (SKY.s[k].air == 0) continue; vec2 q = X.xz - SKY.s[k].foot.xz; float rho = max(length(q), 2.), hi; seaLo[k] = -1; if (!litTo(k, rho, 0., P.s[k].ct - delay, hi)) continue; hi = min(hi + 60., BASE);
    vec3 any_ = waveF(SKY.s[k].wave, strokeU(k, rho, 0., hi) + delay) - waveF(SKY.s[k].wave, 3 * FOOT + .97 * rho + delay); bool dark = max(any_.r, any_.b) < 1; float lo = max(dark ? hStar(k, q, rho, 0., wide / rho) : hSea(k, X, q, rho, wide / rho), SKY.s[k].foot.y); seaLo[k] = lo; if (dark || hi <= lo) continue;
    vec3 Sk = S, FA, L; Sk.xy += sq(wide / rho) * .1; L = root(Sk); vec2 A; float uA; bool have = false, haveF = false; Wave w = SKY.s[k].wave;
    for (int j = 0; j < SKY_AIR; j++) {
      BoltSeg g = SKY.s[k].coarse.s[j]; if (g.b.y <= lo || g.a.y >= hi || g.b.y <= g.a.y + .01) { have = haveF = false; continue; } float f0 = clamp((lo - g.a.y) / (g.b.y - g.a.y), 0., 1.), f1 = clamp((hi - g.a.y) / (g.b.y - g.a.y), 0., 1.); vec3 a = mix(g.a, g.b, f0), b = mix(g.a, g.b, f1);
      if (!have) A = white(slopeFor(v, normalize(a - X)) - m, L); vec3 l = b - X; float r = length(l); l /= r; vec2 B = white(slopeFor(v, l) - m, L); float da = dot(A, A), db = dot(B, B); have = true;
      if (min(da, db) > 30 && dot(A, B) > .9 * sqrt(da * db)) { A = B; haveF = false; continue; }      // no wave is that steep: most pixels lie far off a stroke's glittering road
      if (!haveF) { uA = 3 * max(mix(g.sa, g.sb, f0), FOOT) + distance(a, X) + delay; FA = waveF(w, uA); } float uB = 3 * max(mix(g.sa, g.sb, f1), FOOT) + r + delay, du = uB - uA; vec3 FB = waveF(w, uB), e = abs(du) > .5 ? (FB - FA) / du : waveAt(w, uB, 1.); vec2 A0 = A; A = B; uA = uB; FA = FB; haveF = true; if (max(e.r, e.b) < 1e-4) continue;
      vec3 h = normalize(v + l); float hy2 = h.y * h.y, F = fresnel(dot(v, h), IOR), G = 1 / (1 + Lv + smithL(max(l.y, 1e-3), 1, slopeVar(S, l.xz)));
      sum += e * (length(b - a) * g.wa * farther(r) / (r * r) * strong(k, .5 * (a.y + b.y)) * F * G * lineMean(A0, B, 1 / (L.x * L.z)) / (4 * hy2 * hy2 * v.y));
    }
  }
  return sum;
}
