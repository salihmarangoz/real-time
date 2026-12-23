// The globe at night: city lights under clouds, everything the stroke's front has reached, twilight at the edge.
vec2 mapUv(vec3 n) { return vec2(atan(n.y, n.x) / TAU + .5, acos(clamp(n.z, -1., 1.)) / PI); }
struct Foot { vec3 n; vec2 uv, gx, gy; };              // a place on the globe and what a pixel covers there, in map coordinates
Foot foot(vec3 n, vec3 d, float w) {                   // w: width of the pixel's cone there, in radians of the globe
  vec3 a1 = normalize(cross(d, abs(dot(n, d)) > .99 ? vec3(0, 0, 1) : n)), a2 = cross(a1, d); float c = max(abs(dot(n, d)), .02); a2 = normalize(a2 - n * dot(a2, n)) * w / c; a1 *= w; float q = max(n.x * n.x + n.y * n.y, 1e-6), z = -1 / (sqrt(max(1 - n.z * n.z, 1e-6)) * PI);
  return Foot(n, mapUv(n), vec2((n.x * a1.y - n.y * a1.x) / q / TAU, a1.z * z), vec2((n.x * a2.y - n.y * a2.x) / q / TAU, a2.z * z));
}
bool inside(vec4 b, vec2 uv, out vec2 q, out float k) {  // coordinates in a regional map, and its weight (soft at the border)
  vec2 lo = vec2(b.x, PI / 2 - b.w), s = vec2(b.z - b.x, b.w - b.y); q = (vec2((uv.x - .5) * TAU, uv.y * PI) - lo) / s; vec2 e = min(q, 1 - q); k = smoothstep(0., .06, min(e.x, e.y)); return k > 0;
}
vec4 mapTex(int t, Foot f, float grow) { return tex2g(t, EQUIRECT, f.uv, f.gx * grow, f.gy * grow); }
// a map of the globe, replaced by a finer one where that reaches
vec4 fine(int world, int reg, vec4 box, Foot f, float grow) {
  vec4 v = mapTex(world, f, grow); vec2 q; float k; if (reg >= 0 && inside(box, f.uv, q, k)) { vec2 s = vec2(TAU, PI) / vec2(box.z - box.x, box.w - box.y); v = mix(v, tex2g(reg, ANISO_CLAMP, q, f.gx * s * grow, f.gy * s * grow), k); } return v;
}
float lightsAt(Foot f, float grow) {                   // nW / cm2 / sr
  float v = fine(P.tNight, P.tNightR, P.region, f, grow).r; vec2 q; float k; if (P.tInner >= 0 && inside(P.inner, f.uv, q, k)) { vec2 s = vec2(TAU, PI) / vec2(P.inner.z - P.inner.x, P.inner.w - P.inner.y); v = mix(v, tex2g(P.tInner, ANISO_CLAMP, q, f.gx * s * grow, f.gy * s * grow).r, k); } return v * 655.35;
}
// sodium lamps in the old quarters, white ones along the big roads and in the middle of towns
vec3 lightColor(float v, vec3 n) { float h = tex3l(P.tNoise, REPEAT, n * 41., 0).x, g = tex3l(P.tNoise, REPEAT, n * 173., 0).y; return mix(vec3(1., .47, .13), vec3(1., .83, .62), sat(log2(max(v, .1)) * .09 + (h - .5) * 1.1 + (g - .5) * .9)) * v * .022; }
// Single lamps for the filled veins of the map: points on a shaken grid, each as bright as the map at its place, drawn as spots that keep their size on the picture. q: place in km east
// and north, a and b: what a pixel covers there. The grid grows with the pixel, one size fading into the next. rgb: their light, a: how much of the picture's light they carry
vec4 lamps(vec2 q, vec2 a, vec2 b, float dim) {
  const float C = cos(.7156); vec4 I = P.inner; vec2 s = I.zw - I.xy; float far = max(length(a), length(b)), k = smoothstep(1.5, .6, far), j = max(0., log2(1.2 * far / .15)), det = a.x * b.y - a.y * b.x; if (P.tInner < 0 || k <= 0 || abs(det) < 1e-9) return vec4(0);
  mat2 toPixel = mat2(b.y, -a.y, -b.x, a.x) / det; vec3 L = vec3(0); for (int o = 0; o < 2; o++) { float size = .15 * exp2(floor(j) + o), part = o == 0 ? 1 - fract(j) : fract(j); if (part <= 0) continue; ivec2 c0 = ivec2(floor(q / size));
    for (int i = 0; i < 9; i++) { ivec2 c = c0 + ivec2(i % 3, i / 3) - 1; vec3 h = hash3(ivec3(c, 40 + int(j) + o)); vec2 p = (vec2(c) + .1 + .8 * h.xy) * size, d = toPixel * (p - q); float g = exp(-dot(d, d)); if (g < .004) continue; vec2 u = vec2(p.x / (RE * C) - I.x, I.w - p.y / RE) / s;
      if (any(lessThan(u, vec2(0))) || any(greaterThan(u, vec2(1)))) continue; float v = tex2l(P.tInner, CLAMP, u, max(0., log2(size / .12) - .7)).r * 655.35; v = max(v - .62 * dim, .06 * v); float hue = fract(h.z * 17.31);      // three of four are sodium lamps, the rest white
      L += mix(vec3(1., .50, .17), hue > .92 ? vec3(.80, .90, 1.) : vec3(1., .78, .50), step(.72, hue)) * (v * part * g * .318 * size * size / abs(det) * exp(2.4 * h.z - 1.55)); } }
  return vec4(L, k);
}
// The lights of the towns, for a camera above the storm of tops_view.comp. Tc: what the ice above lets through; a part of the rest comes out as a soft glow
vec3 streets(Ray r, float t, float px, float Tc) {
  vec3 n = normalize(r.o + r.d * t); Foot f = foot(n, r.d, t * px / RE); const vec2 KM = vec2(TAU * cos(.7156), -PI) * RE; float v = lightsAt(f, 1), dim = lightsAt(f, 7); vec4 l = lamps(vec2(f.uv.x - .5, f.uv.y - .5) * KM, f.gx * KM, f.gy * KM, dim); v = max(v - .62 * dim, .12 * v);
  return P.lights * (mix(vec3(1., .50, .17) * v, l.rgb + vec3(1., .47, .15) * (.16 * v), l.a) * .06 + vec3(1., .46, .15) * (.022 * lightsAt(f, 1 + 1.6 / (t * px)) * (pow(Tc, .3) / Tc - 1) * smoothstep(.02, .22, Tc)));
}
float groundAt(Foot f, float grow) { return fine(P.tHeight, P.tHeightR, P.region, f, grow).r * 65.535 - 11.; }        // km over the sea
// clouds: x optical thickness, y height of the top in km. Around the Marmara the storm: a real one, 1200 km wide, its relief from the satellite's picture
vec2 stormUv(vec3 n) { vec2 q = vec2(dot(n, P.stormE), dot(n, P.stormN)); float s = length(q); q *= (s > 1e-5 ? atan(s, dot(n, P.stormC)) / s : 1.) * RE / 1200; return vec2(.5 + q.x, .5 - q.y); }
vec2 stormAt(vec2 uv, float w) { float lod = max(0., log2(w * 8192 / 1200)); return vec2(200 * sq(tex2l(P.tStormD, CLAMP, uv, lod).r), 16.384 * tex2l(P.tStorm, CLAMP, uv, lod).r); }
float stormIn(vec2 uv) { vec2 e = min(uv, 1 - uv); return P.tStorm >= 0 ? smoothstep(.002, .05, min(e.x, e.y)) : 0.; }
vec2 cloudAt(Foot f, float grow) {
  float c = mapTex(P.tCloud, f, grow).r; float km = length(f.gy) * grow * 40030, fade = sat(1.6 - km / 3); if (fade > 0) { vec3 p = f.n * RE; float d = mix(.5, tex3l(P.tNoise, REPEAT, p * .021, 0).x, .6) + (tex3l(P.tNoise, REPEAT, p * .083, 0).z - .5) * .4 * sat(1.6 - km / .8); c = mix(c, sat(c + (d - .5) * .9 * smoothstep(.02, .3, c)), fade); }
  return vec2(13.3 * c / max(1 - c, .05), 1.5 + 10 * smoothstep(.05, .9, c));
}
float overHorizon(float ha, float hb, float dist) { float m = sqrt(2 * RE * max(ha, .01)) + sqrt(2 * RE * max(hb, .01)); return 1 - smoothstep(.82 * m, 1.06 * m, dist); }   // do two heights see each other past the globe's curve
// what the stroke sends to p: E(r) of the light that left it r km ago. late: km of detours on the way
vec3 flashTo(vec3 p, float hp, float fp, float late, out vec3 l) {
  vec3 v = P.S - p; float r = length(v); l = v / r; return waveAt(P.wave, r + late, .3 + fp + .5 * late) * P.flash * pow(sqrt(r * r + 24 * 24) / 100, -P.falloff) * overHorizon(length(P.S) - RE, hp, r);      // the source is a glowing dome, not a point
}
// Does the stroke see a place? In every direction from it the steepest slope up to each distance is kept in a map (made once, the stroke stands still).
// Its light comes from a glowing dome some km wide, so shadows have a soft edge
float stormShade(vec2 uv, float h) {
  vec2 q = (uv - .5) * vec2(1200, -1200); float r = length(q); if (P.tHorizon < 0 || r > 590) return 1.; float g = (h - r * r / (2 * RE) - 16) / max(r, 3.), m = tex2l(P.tHorizon, REPEAT, vec2(max(r - 1.5, 0.) / 600, atan(q.y, q.x) / TAU), 0).r, w = 1.6 / max(r, 6.) + .002; return max(smoothstep(-w, w, g - m), smoothstep(280., 580., r));      // far out the lit haze reaches behind everything
}
// tc: where the cloud ends the ray, if it is thick enough to do so
vec3 globe(Ray r, float t, float px, inout float tEnd) {
  vec3 p = r.o + r.d * t, n = normalize(p), l, E; float fp = t * px, ct = max(-dot(n, r.d), .02); Foot f = foot(n, r.d, fp / RE);
  // the cloud top along the ray: marched through the storm's relief, two steps of parallax elsewhere
  vec2 c = vec2(0, 8), suv = stormUv(n); vec3 gn = n; float ks = stormIn(suv), kin = max(ks, stormIn(stormUv(normalize(p - r.d * min(15 / ct, 300.)))));
  if (kin > 0) {
    float s0 = r.h < RE + 14.8 ? -halfChord(r, RE + 14.8) - r.b : t, a = max(s0, 0.), b = a, ds = (t - a) / 44, h = 0; bool hit = false;
    for (int i = 0; i < 44; i++) { b = a + ds * (i + 1); vec3 q = r.o + r.d * b; float al = length(q); vec2 v = stormAt(stormUv(q / al), fp); if (v.x > .15 && al - RE < v.y) { hit = true; break; } }
    if (hit) { float lo = b - ds, hi = b; for (int i = 0; i < 6; i++) { float m = .5 * (lo + hi); vec3 q = r.o + r.d * m; float al = length(q); vec2 v = stormAt(stormUv(q / al), fp); if (v.x > .15 && al - RE < v.y) hi = m; else lo = m; } gn = normalize(r.o + r.d * hi); suv = stormUv(gn); c = stormAt(suv, fp); ks = stormIn(suv); }
  }
  if (ks < 1) { vec2 w = cloudAt(foot(normalize(p - r.d * (6 / max(ct, .05))), r.d, fp / RE), 9); Foot g = foot(normalize(p - r.d * (w.y / max(ct, .05))), r.d, fp / RE); w = cloudAt(g, 1); if (c.x <= 0 || ks < .5) gn = g.n; c = vec2(mix(w.x, c.x, ks), mix(w.y, c.y, ks)); }
  float Tc = exp(-c.x * .75), mu = dot(n, P.sun); vec3 L = vec3(0), pc = gn * (RE + c.y); if (Tc < .5) tEnd = min(tEnd, dot(pc - r.o, r.d));
  vec4 dw = fine(P.tDay, P.tDayR, P.region, f, 1); vec3 day = dw.rgb; float sea = dw.a; day = mix(day, vec3(.006, .012, .022), sea);
  // the ground
  vec3 Lg = day * P.ambient; if (Tc > .003) {
    E = flashTo(p, .2, fp, 0, l) * (.25 + .75 * stormShade(stormUv(n), 0.)); vec3 ng = n; if (sea < .9 && max(E.r, E.b) > 1e-5) { vec3 e = normalize(cross(vec3(0, 0, 1), n)), u = cross(n, e); float s = max(1.2 * fp / max(ct, .05), .6); Foot fe = f, fu = f; fe.n = normalize(n + e * (s / RE)); fu.n = normalize(n + u * (s / RE)); fe.uv = mapUv(fe.n); fu.uv = mapUv(fu.n); float h0 = max(groundAt(f, 1), 0.); ng = normalize(n - (e * (max(groundAt(fe, 1), 0.) - h0) + u * (max(groundAt(fu, 1), 0.) - h0)) / s * 1.6); }
    float nl = max(dot(ng, l) + .04, 0.); Lg += E * day / PI * nl; if (sea > 0) { vec3 h = normalize(l - r.d); float a2 = .035, nh = dot(n, h); Lg += E * sea * a2 / (PI * sq(nh * nh * (a2 - 1) + 1)) * .04 * nl * 6; } Lg += day * P.sunE / PI * max(mu, 0.) * sunThrough(P, RE + .05, mu); }
  float v0 = lightsAt(f, 1), v1 = lightsAt(f, 1 + 260. / max(t * px, .2)); vec3 city = lightColor(v0, n) * Tc + lightColor(v1, n) * (1 - Tc) * .55 / (1 + .16 * c.x); L = Lg * Tc + city * P.lights;
  // the clouds: relief from the slope of their tops, light that seeps through them
  if (Tc < .997) {
    vec3 e = normalize(cross(vec3(0, 0, 1), gn)), u = cross(gn, e); float s = max(1.1 * fp, ks > .5 ? .30 : 5.); vec3 ne = normalize(gn + e * (s / RE)), nu = normalize(gn + u * (s / RE)), nw = normalize(gn - e * (s / RE)), ns = normalize(gn - u * (s / RE)); float he, hu;
    if (ks > .5) { he = .5 * (stormAt(stormUv(ne), s).y - stormAt(stormUv(nw), s).y); hu = .5 * (stormAt(stormUv(nu), s).y - stormAt(stormUv(ns), s).y); }
    else { Foot ge = foot(ne, r.d, fp / RE), gu = foot(nu, r.d, fp / RE); he = cloudAt(ge, 1.5).y - c.y; hu = cloudAt(gu, 1.5).y - c.y; }
    float thick = smoothstep(2., 14., c.x); vec3 nc = normalize(gn - (e * he + u * hu) / s * mix(.15, 1.3, thick));      // thin rims show no relief
    float rise = ks > .5 && P.nPuff > 0 ? c.y - stormAt(suv, 16.).y : 0, sh = ks > 0 ? mix(1., stormShade(suv, c.y), ks) : 1.;
    // thick cloud and its creases light up later than thin cloud and its heads: in there light takes detours, so its front is no circle drawn with compasses
    float late = thick * max(0., 3 - 3 * rise + 14 * (tex3l(P.tNoise, REPEAT, pc * .012, 0).x - .4) + 9 * (tex3l(P.tNoise, REPEAT, pc * .047, 0).z - .4)); E = flashTo(pc, c.y, fp, late, l);
    float nl = dot(nc, l), w = .12; vec3 Lc = E * vec3(.62, .82, 1.) * 1.05 / PI * (max(0., (nl + w) / (1 + w)) * (.18 + .82 * sh));
    vec3 in_ = vec3(0); for (int i = 0; i < P.nPuff; i++) { vec3 v = pc - P.puff[i].xyz; float q = dot(v, v); in_ += P.puff[i].w * exp(-q * P.puffK[i]) * mix(vec3(.78, .87, 1.), vec3(.42, .62, 1.), 1 - exp(-q / 160)); } Lc += in_ * exp(-clamp(rise * 1.5, -1.3, 1.3)) * (.55 + .45 * dot(nc, gn));      // strokes inside the cloud: light that wanders through it, bluer the longer; creases glow, heads are darker
    float mc = dot(nc, P.sun); Lc += P.sunE * .8 / PI * max(0., mc * .7 + .3 * mu + .02) * sunThrough(P, RE + c.y, mu); Lc += P.ambient * vec3(.45, .62, 1.) * (.4 + .6 * dot(nc, gn)); L += Lc * (1 - Tc);
  }
  for (int i = 0; i < P.nFar; i++) { float w = max(28., fp * .8), q = length(cross(n, P.far[i].xyz)) * RE / w; if (dot(n, P.far[i].xyz) > 0 && q < 4) L += vec3(.70, .80, 1.) * P.far[i].w * sq(28 / w) * 9 * exp(-.5 * q * q); }     // far lightning: a cloud lit from inside
  return L;
}
// Sunlight scattered by the air along the ray (twilight, the thin blue edge), and what the air lets through
vec3 airLight(Ray r, float tmax, out vec3 T) {
  T = vec3(1); float s2 = halfChord(r, RT); if (s2 <= 0 || r.b > s2) return vec3(0); bool hit = r.h < RE && tmax < 1e29; float a0 = max(-s2, r.b), a1 = hit ? min(s2, r.b + tmax) : s2; vec3 L = vec3(0), p0 = r.o - r.d * r.b; float m = dot(p0, P.sun), k = dot(r.d, P.sun), top = max((m + a0 * k) / length(p0 + r.d * a0), (m + a1 * k) / length(p0 + r.d * a1)); top = max(top, m / max(r.h, 1.)); bool lit = P.sunE > 0 && top > -.32; int N = lit ? 40 : 10; float c = dot(r.d, P.sun), pr = 3 / (16 * PI) * (1 + c * c), g = .78, pm = 3 / (8 * PI) * (1 - g * g) * (1 + c * c) / ((2 + g * g) * pow(1 + g * g - 2 * g * c, 1.5));
  float prev = a0; for (int i = 0; i < N; i++) {      // steps bunch up where the ray is lowest
    float u = (i + 1.) / N, s1 = hit ? a1 - (a1 - a0) * sq(1 - u) : 0.; if (!hit) { float lo = a0 < 0 ? -sqrt(-a0 / s2) : sqrt(a0 / s2), v = mix(lo, 1., u); s1 = sign(v) * v * v * s2; } float ds = s1 - prev, s = .5 * (s1 + prev); prev = s1; if (ds <= 0) continue; float rr = sqrt(r.h * r.h + s * s), al = max(rr - RE, 0.); vec3 air = airAt(al), e = airExt(air), Ts = exp(-e * ds);
    if (lit) { float mu = (m + s * k) / rr; vec3 q = (RAY * air.x * pr + MIE * air.y * pm) * sunThrough(P, rr, mu) + (RAY * air.x + MIE * air.y) * multi(P, rr, mu); L += T * q * (1 - Ts) / max(e, vec3(1e-9)); }
    T *= Ts; }
  return L * P.sunE;
}
// The stroke's light on the air itself: a dome of haze that runs along the ground, and ends where the air ends
vec3 airFlash(Ray r, float tmax) {
  if (P.haze <= 0) return vec3(0); float top = RE + 38, s2 = halfChord(r, top); if (s2 <= 0) return vec3(0); float t0 = max(-s2 - r.b, 0.), t1 = min(tmax, s2 - r.b); if (t1 <= t0) return vec3(0);
  vec3 m = P.S - r.o; float sm = dot(m, r.d), b = max(length(m - r.d * sm), 3.), u0 = asinh((t0 - sm) / b), u1 = asinh((t1 - sm) / b); const int N = 14; float du = (u1 - u0) / N, fa = b * cosh(u0); vec3 FA = waveF(P.wave, fa), L = vec3(0);
  for (int i = 0; i < N; i++) { float u = u0 + du * (i + 1), f = b * cosh(u); vec3 FB = waveF(P.wave, f), e = abs(f - fa) > .5 ? (FB - FA) / (f - fa) : waveAt(P.wave, .5 * (f + fa), 1.); FA = FB; fa = f; if (max(e.r, e.b) < 1e-7) continue; float um = u - du * .5, D = b * cosh(um); vec3 p = r.o + r.d * (sm + b * sinh(um)); float h = max(length(p) - RE, 0.); vec3 a = airAt(h); L += e * (RAY * a.x * 1.3 + MIE * 2.2 * a.y) * pow(max(D, 6.) / 100, -P.falloff) * D * overHorizon(length(P.S) - RE, h, D); }
  return L * du * P.haze * P.flash / (4 * PI);
}
