// The cumulonimbus: density and the light in it. Included by sky.glsl.
// SKY.storm holds the distance to the cloud's surface (metres, negative inside); detail noise carves the last metres of it.
const float SIGMA = .045;                                    // extinction per metre inside
float stormDist(vec3 p) { vec3 u = (p - SKY.lo) / (SKY.cell * vec3(SKY.n)), e = max(abs(u - .5) - .5, 0.) * SKY.cell * vec3(SKY.n); return tex3l(SKY.storm, CLAMP, u, 0).x + length(e); }
// The skin after the detail noise: billows of 130 m and less, sitting on the surface. lod: size of what can be seen, in metres
float crisp = 0;                                             // 1 near the eye, where it looks for wisps a few metres wide: clouds() sets it
struct Skin { float d, base; vec3 n, q, p; float A, lod, fold, boil; };     // distance to it, to the smooth surface below (positive on heads, negative in creases), outward normal of that; q, A: where and how much detail
Skin cloudSkin(vec3 p, float lod) {
  Skin s; float d = s.base = stormDist(p); s.n = vec3(0, 1, 0); s.q = s.p = p; s.A = 0; s.lod = lod; s.fold = s.boil = 1; if (d > 110) { s.d = d - 70; return s; } float e = SKY.cell; vec3 g = vec3(stormDist(p + vec3(e, 0, 0)), stormDist(p + vec3(0, e, 0)), stormDist(p + vec3(0, 0, e))) - d; g /= max(length(g), 1.); vec3 q = p - g * d * .8; s.n = g;
  float A = mix(1., 1.2, smoothstep(9500., 11000., p.y)) * mix(.6, 1.15, smoothstep(-.7, .05, g.y)); vec4 n = tex3l(SKY.detail, REPEAT, q / 650., log2(max(lod / 5.1, 1.))), m = tex3l(SKY.detail, REPEAT, q / 173. + .31, log2(max(lod / 1.35, 1.)));
  s.boil = mix(1., mix(.25, 1.7, smoothstep(.3, .7, tex3l(SKY.detail, REPEAT, p / 1900., 0).w)), smoothstep(1700., 2300., p.y));      // inside, some flanks are smooth and others boil
  s.d = d - A * (95 * (n.x - .5) + 26 * s.boil * (m.x - .5)) - 10 * (m.y - .5); s.q = q; s.A = A;
  if (crisp > 0 && abs(s.d) < 40) { vec4 w = tex3l(SKY.detail, REPEAT, p / 47. + .17, log2(max(lod / .37, 1.)) + 1.1); s.d -= crisp * (9 * (w.x - .5) + 14 * (w.y - .5)); s.fold = max(1 + crisp * (1.5 * (w.x - .62) + 1.2 * (w.y - .5)), .2); } return s;
}
vec3 relief(Skin s) {                                        // the normal with its billows; the smallest count less, light evens them out from below
  vec3 G = s.A * (7.5 * tex3l(SKY.slope, REPEAT, s.q / 650., log2(max(s.lod / 5.1, 2.5))).xyz + 2 * s.boil * tex3l(SKY.slope, REPEAT, s.q / 173. + .31, log2(max(s.lod / 1.35, 3.))).xyz - 3.75 - s.boil); if (crisp > 0) G += crisp * s.A * (2.4 * tex3l(SKY.slope, REPEAT, s.p / 47. + .17, log2(max(s.lod / .37, 2.)) + .6).xyz - 1.2); return normalize(s.n - G + .8 * s.n * dot(s.n, G));
}
float ice(float y) { return mix(1., .38, smoothstep(7000., 10000., y)); }      // the anvil is ice: thinner, light goes farther in it
float shadowRho(vec3 p, float lod) { float d = stormDist(p); return d > 70 ? 0. : ice(p.y) * sat(-(d - 95 * (tex3l(SKY.detail, REPEAT, p / 650., log2(max(lod / 5.1, 1.))).x - .5)) / 28); }      // cheaper: for shadows
float cloudRho(float d, float y) { return ice(y) * sat(-d / mix(mix(20., 32., smoothstep(9000., 11500., y)), 9., crisp)); }
float cloudDensity(vec3 p, float lod) { return cloudRho(cloudSkin(p, lod).d, p.y); }

// A far light (daylight, to judge shapes): single scattering in three octaves, and an even sky
vec3 sunLight(vec3 p, vec3 d) {
  float tau = 0, ds = 18, x = 6, c = dot(d, SKY.sun); for (int i = 0; i < 9; i++) { tau += cloudDensity(p + SKY.sun * (x + .5 * ds), ds * .5) * SIGMA * ds; x += ds; ds *= 1.6; }
  float s = 0, a = 1, b = 1; for (int o = 0; o < 4; o++) { s += b * exp(-tau * a) * mix(1 / (4 * PI), hg(c, .8 * a), .7 * a); a *= .38; b *= .62; } return SKY.sunE * (s * vec3(1, .94, .85) + vec3(.16, .22, .34) / (4 * PI) * (.3 + .7 * sat(p.y / 9000)));
}
// What a droplet at p glows with towards the eye (light scattered per extinction, towards -d): scattered light from the
// transport grids, and the channels' own light with its shadows. k.base says how far p sticks out of the smooth surface that
// the grids know: a head there is brighter than the crease beside it where the light comes from outside, darker where it seeps out
vec3 cloudLight(vec3 p, vec3 d, Skin k) {
  vec3 S = vec3(0), N = relief(k); float out_ = clamp(k.base, -70., 70.) / 42;
  for (int i = 0; i < SKY.live; i++) {
    vec3 ext = 1 / (SKY.s[i].cell * vec3(SKY.s[i].n)), u = (p - SKY.s[i].lo) * ext, e = min(u, 1 - u); float in_ = smoothstep(0., .1, min(e.x, min(e.y, e.z))); vec2 vis = vec2(exp(min(k.base, 0.) / 110), 0);
    if (in_ > 0) { vec3 a = tex3l(SKY.s[i].light, CLAMP, u - N * ext * 60, 0).rgb, b = tex3l(SKY.s[i].light, CLAMP, u + N * ext * 60, 0).rgb; float la = lum(a), lb = lum(b), up = (lb - la) / max(la + lb, 1e-12); S += .5 * (a + b) * (in_ / (4 * PI) * exp(out_ * clamp(2.5 * up, -1., 1.) + up)); vis = mix(vis, tex3l(SKY.s[i].vis, CLAMP, u, 0).xy, in_); }
    vec3 w0 = vec3(0), w1 = vec3(0), a = vec3(0), b = vec3(0); float r = 1e9; if (vis.x > .003 && SKY.s[i].air != 0) a = boltField(i, 0, p, w0, r) * vis.x; if (vis.y > .003) b = boltField(i, 2, p, w1, r) * vis.y;
    float la = lum(a), lb = lum(b); if (la + lb < 1e-9) continue; vec3 w = (w0 * la + w1 * lb) / (la + lb); float an = clamp(length(w), .05, 1.); w /= max(length(w), 1e-4);
    float tau = 0, x = 7, ds = 14; for (int k = 0; k < 5 && x - .5 * ds < r; k++) { tau += shadowRho(p - w * x, ds) * SIGMA * min(ds, r - x + .5 * ds); x += ds * 1.4; ds *= 1.8; }
    float c = dot(w, -d), s = 0, f = 1, m = 1, slant = mix(1., 1.7 * sat((dot(N, -w) + .3) / 1.3), an);      // light that has turned more than once leaves a thick cloud as it leaves chalk
    for (int o = 0; o < 3; o++) { s += m * exp(-tau * f) * mix(1 / (4 * PI), hg(c, .78 * f), an * f) * (o == 0 ? 1. : slant); f *= .35; m *= .6; } S += (a + b) * (s * SKY.s[i].gain * 1.1); }
  S *= SKY.cloudGain; if (SKY.sunE > 0) S += sunLight(p, d); return S;
}
// Thin mist between the walls. Steps are dense where the ray passes the channel, like in skyAir
float mist(float y) { return 7e-5 * exp(-max(y - BASE, 0.) / 4000) * smoothstep(BASE - 100, BASE + 200, y); }      // scattering per metre
void mistAir(vec3 o, vec3 d, float t0, float t1, inout vec3 L, inout float T) {
  if (d.y > 0) t0 = max(t0, (BASE - 100 - o.y) / d.y); else if (d.y < 0) t1 = min(t1, (BASE - 100 - o.y) / d.y); if (t1 <= t0) return; float mean = .5 * (mist(o.y + d.y * t0) + mist(o.y + d.y * t1)), dh = max(dot(d.xz, d.xz), 1e-5), t2 = min(t1, t0 + 12000); const int N = 14; vec3 all_ = vec3(0);
  for (int i = 0; i < SKY.live; i++) {
    vec2 c = SKY.s[i].foot.xz - o.xz; float sm = clamp(dot(c, d.xz) / dh, t0, t2); for (int j = 0; j < 2; j++) { c = boltAxis(i, o.y + d.y * sm) - o.xz; sm = clamp(dot(c, d.xz) / dh, t0, t2); }
    float b = max(length(c - d.xz * sm), 14.) / sqrt(dh), u0 = asinh((t0 - sm) / b), u1 = asinh((t2 - sm) / b), du = (u1 - u0) / float(N); vec3 sum = vec3(0);
    for (int k = 0; k < N; k++) { float u = u0 + du * (float(k) + .5), s = sm + b * sinh(u); vec3 p = o + d * s, v = (p - SKY.s[i].lo) / (SKY.s[i].cell * vec3(SKY.s[i].n)), w; if (any(lessThan(v, vec3(0))) || any(greaterThan(v, vec3(1)))) continue; vec3 e = boltField(i, 2, p, w) * (tex3l(SKY.s[i].vis, CLAMP, v, 0).y * SKY.s[i].gain); float an = min(length(w), 1.);
      sum += (e * mix(1 / (4 * PI), airPhase(dot(w, -d) / max(an, 1e-4)), an) + tex3l(SKY.s[i].light, CLAMP, v, 0).rgb / (4 * PI)) * (mist(p.y) * cosh(u) * exp(-mean * (s - t0))); }
    all_ += sum * (du * b); }
  float tr = exp(-mean * (t1 - t0)); L = L * tr + all_ * SKY.cloudGain; T *= tr;
}
// the city's sodium light on the base, seen from below: strongest over the old town, gone where the grid has failed. late: metres the light has travelled since
vec3 baseGlow(vec3 p, float late) {
  float r = length(p.xz - vec2(300, -900)), g = (exp(-sq(r / 5200)) * .85 + .15 * exp(-r / 9000)) * (.45 + 1.1 * tex3l(SKY.noise, REPEAT, vec3(p.xz / 16000, .3).xzy, 0).x), off = distance(p.xz, SKY.gridFrom.xz) + .4 * BASE + late; return SKY.glow * g * (SKY.gridFront < 0 ? 1. : smoothstep(SKY.gridFront - 700, SKY.gridFront + 700, off));
}
vec3 baseGlow(vec3 p) { return baseGlow(p, 0); }
vec3 glowOn(vec3 p, Skin k) { return max(SKY.glow.r, SKY.glow.b) <= 0 || p.y > BASE + 900 ? vec3(0) : baseGlow(p, 0) * (exp(-max(p.y - BASE + 110, 0.) / 150) * 1.6 * (.2 + .8 * sat(-k.n.y)) * exp(clamp(k.base, -70., 70.) / 55)); }      // what hangs lowest and looks down is brightest
// Marches a ray through the cloud. L: light scattered towards o, T: what is left of what lies behind, front: how far away it is
float cloudFrom = 0;                                         // where on the ray the march begins, if not at o
void clouds(vec3 o, vec3 d, float tmax, float rnd, float px, inout vec3 L, inout float T, out float front) {
  vec3 hi = SKY.lo + SKY.cell * vec3(SKY.n), a = (SKY.lo - o) / d, b = (hi - o) / d, mn = min(a, b), mx = max(a, b); float t = max(max(mn.x, mn.y), max(mn.z, cloudFrom)), t1 = min(min(mx.x, mx.y), min(mx.z, tmax)), fs = 0, fw = 0, last = 1e9, rho0 = 0, first = t, hit = t1; front = 1e9; if (t1 <= t) return;
  bool in_ = false; vec3 got = vec3(0); float left = 1;
  for (int k = 0; k < 220 && t < t1 && left > .012; k++) {
    crisp = smoothstep(3200., 1200., t) * smoothstep(1700., 2300., o.y + d.y * t); float lod = max(px * t, mix(2., .6, crisp)), fine = mix(max(9., t * px * 1.2), 4.5, crisp); vec3 p = o + d * t; Skin s = cloudSkin(p, lod);
    if (s.d > 0) { last = max(s.d * .7, max(6., t * px * 2)); t += last; in_ = false; rho0 = 0; continue; }
    if (!in_ && last < 1e8) { float x0 = t - last, x1 = t; for (int j = 0; j < 4; j++) { float m = .5 * (x0 + x1); if (cloudSkin(o + d * m, lod).d > 0) x0 = m; else x1 = m; } t = x1; p = o + d * t; s = cloudSkin(p, lod); }      // start exactly on the surface: no terraces
    if (hit == t1) hit = t; in_ = true; float ds = fine * (1 + 2 * (1 - left)) / ice(p.y), rho = cloudRho(s.d, p.y), A = 1 - exp(-.5 * (rho + rho0) * SIGMA * (1 + crisp) * ds); rho0 = rho;
    if (A * left > .003) { got += (cloudLight(p, d, s) + glowOn(p, s)) * (A * left * s.fold); fs += t * A * left; fw += A * left; } left *= 1 - A; t += ds;
  }
  if (left < .02) { got /= 1 - left; left = 0; } if (fw > 1e-3) front = fs / fw; mistAir(o, d, first, hit, got, left); L += T * got; T *= left;
}
