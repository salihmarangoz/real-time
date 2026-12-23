// Rain through the well. A drop is a water sphere that moves while the shutter is open: at natural speed it draws a thread, when
// time stops the threads shorten into beads. Every drop is integrated in closed form (time, pixel, lens), no noise.
// src/cistern/rain.h sorts the drops into screen tiles. The light is the opening of the well: P.well holds its light, a wave
// that comes down from SKYF metres above the water.
const float WELLR = .62, HOLEY = 10.5, TOPY = 15., SKYF = 31.171;
#define RTILE (32 * int(ceil(UNIT)))                       // as Rain::tile()
vec3 skyAt(float y) { return waveAt(P.well, SKYF - y, .04); }                             // radiance of the opening as something at height y sees it
// What a ray sees in the well's mouth: storm clouds, lit from inside by the last stroke of lightning
vec3 mouth(vec3 o, vec3 d) {
  vec3 e = skyAt(TOPY); if (P.storm.z <= 0) return e * .4; vec2 q = d.xz / d.y; vec3 u = vec3(q * .30 + .31, .37); u.xy += (tex3l(P.noise, REPEAT, u * .8, 0).xy - .5) * .22; float n = 0, a = .55;
  for (int i = 0; i < 4; i++) { n += a * mix(tex3l(P.noise, REPEAT, u, 0).x, 1 - tex3l(P.noise, REPEAT, u * 1.3, 0).z, .45); u = u.yxz * 2.2 + .17; a *= .5; }
  float thick = smoothstep(.34, .62, n), l = length(q - P.storm.xy), k = .02 + exp(-l * l * 30) + .30 * exp(-l * 3.); vec3 night = min(e, vec3(.10, .13, .18));          // the rest is lightning, which comes through where the cloud is thin
  return (night * (.30 - .22 * thick) + (e - night) * mix(vec3(.72, .84, 1.08), vec3(1), sat(k * 1.6 - thick)) * k * (.01 + .5 * exp(-5.5 * thick))) * P.storm.z;
}
float openPart(vec3 p) {                               // how much of the opening p sees through the shaft
  float r = length(p.xz), k = (TOPY - p.y) / max(HOLEY - p.y, .01); return p.y > HOLEY ? 1. : smoothstep(WELLR * (k + 1), WELLR * (k - 1), r * (k - 1));
}
vec3 wellLight(vec3 p, vec3 n) {                       // irradiance / pi
  float D = TOPY - p.y; if (p.y > HOLEY - .2 && length(p.xz) < WELLR + .25) { float x = D / (2 * WELLR); return skyAt(p.y) * ((x * x + .5) / sqrt(x * x + 1) - x) * sat(1 - dot(n, vec3(0, -1, 0))); }
  vec3 l = vec3(-p.x, D, -p.z); float d2 = dot(l, l); return skyAt(p.y) * sq(WELLR) / d2 * max(dot(n, l) / sqrt(d2), 0.) * openPart(p);
}
vec3 beam(vec3 o, vec3 d, float S) {                   // light in the mist under the opening: a shaft with a soft edge, softer towards the water. In closed form
  float a = dot(d.xz, d.xz); if (a < 1e-9) return vec3(0); float sc = -dot(o.xz, d.xz) / a, w = WELLR * (.42 + .040 * clamp(HOLEY - o.y - d.y * clamp(sc, 0., S), 0., HOLEY)), q = sqrt(a) / w, g = exp(-.5 * (dot(o.xz, o.xz) - sc * sc * a) / (w * w)); if (g < 1e-4) return vec3(0);
  float len = g * 1.2533 / q * (tanh(.85 * q * (S - sc)) + tanh(.85 * q * sc)), s0 = clamp(sc - 1.4 / q, 0., S), s1 = clamp(sc + 1.4 / q, 0., S), f0 = SKYF - o.y - d.y * s0, f1 = SKYF - o.y - d.y * s1;
  vec3 e = abs(f1 - f0) > .04 ? waveMean(P.well, f0, f1) : waveAt(P.well, f0, .04); return e * len * P.fog * (.02 + .03 * pow(max(d.y, 0.), 6.));
}
vec3 envAt(vec3 c, vec3 D, float al, vec3 S, vec3 up, float rho) {     // what a drop at c sees in direction D, seen with an angular width al
  float an = acos(clamp(dot(D, up), -1., 1.)), w = max(rho, al); vec3 e = S * sq(rho / w) * smoothstep(w * 1.2, w * .8, an);
  if (D.y < -.02) { vec3 q = c + D * (c.y / -D.y); e += skyAt(0) * openPart(vec3(q.x, 0, q.z)) * vec3(.0016, .0028, .0026); }
  return e;
}
vec3 hallThrough(vec3 c, vec3 d, float w);              // shade.glsl: the hall as a ray that leaves the drop at c sees it, w: its angular width
// d: ray; q: where it passes the drop, in radii from the centre; fp: how wide the ray is, in radii
vec3 bead(vec3 c, vec3 d, vec3 q, float fp) {
  vec3 S = skyAt(c.y) * openPart(c), up = vec3(-c.x, TOPY - c.y, -c.z); float H = length(up), rho = WELLR / H; up /= H; vec3 m = vec3(0), s = vec3(0);
  if (fp > .4) {                                       // mean over the whole drop: mirror plus straight through (geometric optics)
    float ct = clamp(dot(up, d), -1., 1.), th = acos(ct), F = fresnel(abs(sin(th * .5)), IOR), g = F * .25, de = th * .5, k = IOR * cos(de) - 1; if (k > .001) { float i = atan(IOR * sin(de), k), t = i - de, Fi = fresnel(cos(i), IOR); g += sq(1 - Fi) * (th < .02 ? 4. : sin(i) * cos(i) / (sin(th) * 2 * max(1 - cos(i) / (IOR * cos(t)), .02))); }
    m = S * (sq(rho) * g + P.rainGain); if (P.dark == 0 && P.srcGain > 0) { float r = length(P.L - c); m += waveAt(P.wave, r, .05) * pow(max(r, .05), -P.falloff) * .08; } }      // and the glint of the source below
  if (fp < 1.5) {
    float b2 = min(dot(q, q), .998), ci = sqrt(1 - b2), b = sqrt(b2), i = asin(b), t = asin(b / IOR), F = fresnel(ci, IOR); vec3 n = q - d * ci, qh = b > 1e-4 ? q / b : up; float de = 2 * (i - t); vec3 Q = d * cos(de) - qh * sin(de);
    s = F * envAt(c, reflect(d, n), 2 * fp / ci, S, up, rho) + sq(1 - F) * envAt(c, Q, 2 * fp * max(abs(1 - ci / (IOR * cos(t))) / max(ci, .1), .25), S, up, rho); }
  return mix(s, m, smoothstep(.4, 1.5, fp));
}
float rainFine = 0;                                    // light of the drops that are smaller than their blur: they are smooth as they are, more rays would add nothing
vec3 beadHall(vec3 c, vec3 d, vec3 q, float fp) {      // a near drop holds the whole hall, upside down
  float b2 = min(dot(q, q), .998), ci = sqrt(1 - b2), b = sqrt(b2), de = 2 * (asin(b) - asin(b / IOR)); return sq(1 - fresnel(ci, IOR)) * 2.4 * smoothstep(.3, .15, fp) * hallThrough(c, d * cos(de) - (b > 1e-4 ? q / b : vec3(0)) * sin(de), 2 * fp);
}
vec3 toCam(vec3 v) { return vec3(dot(v, P.right), dot(v, P.up), dot(v, P.fwd)); }
vec3 toWorld(vec3 v) { return P.right * v.x + P.up * v.y + P.fwd * v.z; }
// Drops in front of 'zmax' metres along the ray (o, d: world). list 0: seen directly; 1: their images in the water, for which o is the
// point on the water and d the mirrored-down reflected ray; rough: slope of the water's small waves. Returns colour, transmittance.
vec4 rain(vec2 px, vec3 o, vec3 d, int list, float zmax, float rough, inout float z) {
  int tw = (P.w + RTILE - 1) / RTILE, th = (P.h + RTILE - 1) / RTILE; ivec2 tl = clamp(ivec2(px) / RTILE, ivec2(0), ivec2(tw, th) - 1); uint k0 = P.tiles.v[tl.y * tw + tl.x + list * (tw * th + 1)], k1 = P.tiles.v[tl.y * tw + tl.x + 1 + list * (tw * th + 1)]; vec3 sum = vec3(0); float T = 1;
  vec3 oc = toCam(o - P.pos), v = toCam(d);
  for (uint k = k0; k < k1 && T > .01; k++) {
    uint id = P.tiles.v[k] + (list == 1 ? uint(P.nDrips) : 0u); vec4 A = P.drips.v[2 * id], B = P.drips.v[2 * id + 1];
    vec3 a = A.xyz, b = B.xyz, pa = a - oc, pb = b - oc; float r = A.w, ta = dot(pa, v), tb = dot(pb, v); vec3 ea = pa - v * ta, eb = pb - v * tb, D = eb - ea; float l2 = dot(D, D), sl = l2 > 1e-14 ? -dot(ea, D) / l2 : .5, sc = clamp(sl, 0., 1.), t = mix(ta, tb, sc);
    if (t < .004 || t > zmax) continue; float zc = mix(a.z, b.z, sc), w = length(vec3(max(zc, .01) * pxAngle * (.55 * UNIT), P.lensR * abs(zc - P.lensF) / max(P.lensF, .001), list == 1 ? 2 * rough * t : 0.)), R = r + w; vec3 hv = ea + D * sl; float h2 = dot(hv, hv); if (h2 > R * R && l2 > 1e-14) continue;
    float l = sqrt(l2), hw = l2 > 1e-14 ? sqrt(R * R - h2) / l : 1e6, s0 = clamp(sl - hw, 0., 1.), s1 = clamp(sl + hw, 0., 1.); if (l < w * .5) { s0 = 0; s1 = 1; } if (s1 <= s0) continue;
    int N = l * (s1 - s0) < w ? 1 : 4; float step_ = l * (s1 - s0) / float(N), amp = min(1., sq(r) / (.3 * R * R)), cov = 0; vec3 c = vec3(0);
    for (int i = 0; i < N; i++) { float s = mix(s0, s1, (float(i) + .5) / float(N)); vec3 e = ea + D * s; float rh = length(e), sg = amp * smoothstep(R, max(r - w, 0.), rh); if (sg <= 0) continue; vec3 cw = P.pos + toWorld(mix(a, b, s)); if (list == 1) cw.y = -cw.y; vec3 dw = list == 1 ? vec3(d.x, -d.y, d.z) : d, q = -toWorld(e) / r; if (list == 1) q.y = -q.y; float fp = (w + .5 * step_) / r; c += sg * bead(cw, dw, q * min(1., .98 / max(length(q), 1e-4)), fp); cov += sg * mix(1., .25, smoothstep(.15, .5, fp) * float(list == 0) * smoothstep(3., 1., t)); }      // out of focus a near drop is as bright as what lies behind it
    float fpn = (w + .5 * step_) / r; if (fpn < .3 && list == 0 && cov > 0) { float s = clamp(sl, s0, s1); vec3 q = -toWorld(ea + D * s) / r; c += cov * beadHall(P.pos + toWorld(mix(a, b, s)), d, q * min(1., .98 / max(length(q), 1e-4)), fpn); }
    float g = (s1 - s0) / float(N); sum += T * c * g; if (w > r * .4) rainFine += T * lum(c) * g; if (w < r * .4 && l < r && cov * g > .5 && list == 0) z = min(z, t); T *= 1 - min(cov * g, 1.);
  }
  return vec4(sum, T);
}
vec2 rainRings(vec2 p, float fp) {                     // rings where the rain falls, frozen with the matter
  if (dot(p, p) > 4) return vec2(0); vec2 s = vec2(0); const float C = .11; ivec2 g = ivec2(floor(p / C));
  for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) { ivec2 q = g + ivec2(x, y); vec3 h = hash3(ivec3(q, 7)); vec2 c = (vec2(q) + .2 + .6 * h.xy) * C; if (dot(c, c) > sq(.60 + .1 * h.z)) continue; float T = .30 + .25 * h.z, a = fract(P.matter / T + h.x * 7.) * T, R = .22 * a + .004, wl = .010 + .05 * a, k = TAU / wl; vec2 e = p - c; float r = length(e) + 1e-4; s += e / r * .35 * exp(-a / .11) * exp(-sq((r - R) / (wl * 1.1))) * cos(k * (r - R)) * exp(-.5 * sq(fp * k * .5)); }
  return s;
}
float rainRough(vec2 p, float fp) { return .010 + .11 * smoothstep(1.1, .35, length(p)) * smoothstep(.001, .008, fp); }
