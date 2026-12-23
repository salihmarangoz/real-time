// Shading of the hall, fog, water: everything a camera ray needs. Uses the global P (Params).
#include "gobo.glsl"
#include "carve.glsl"
#ifndef CARVED
#define CARVED true                                    // false: maps that nobody looks at closely do without the Column of Tears' relief (NVIDIA's compiler 595.112 dies on it in crown_env.comp)
#endif
#ifndef GRAZE
#define GRAZE 0.                                       // metres. Where light only grazes a rough wall, its facets shade each other in teeth: there the shadow ray starts that much farther out, and the light fades. Columns always do that
#endif
#ifndef FACET
#define FACET h.ng                                     // which normal decides whether light grazes: the triangle's, or h.n, the smooth one, where a relief comes near
#endif
#ifndef MARBLE
#define MARBLE 1.                                      // how light the columns are
#endif
#ifndef BROAD
#define BROAD 0.                                       // so many pixels of the mist picture wide, at least, the fog looks at the crown's light. With fine steps its rays are narrower than a pixel and look like ropes
#endif
#ifndef FOG_N
#define FOG_N 20                                       // steps through the fog on rays that have no mist picture
#endif
#ifndef MIST_N
#define MIST_N 56                                      // on the rays that make it, and on camera rays that find nothing in it
#endif
Params P;
bool sunlit;                                            // set by shade(): the direct light reached the point, and one sees it
float pxAngle;                                          // angle of a pixel, for texture and ripple footprints
const int NONE = 0, HALL = 1, PLANE = 2, MESH = 3;
struct Hit { float t; int kind; vec3 n, ng, tg, nb; float hand; vec2 uv, lm; uint mat, seed, yaw; bool carved; vec3 q, d; float high; };      // nb: the smooth shape's normal, without the carving; carved: the Column of Tears (carve.glsl), q is the place in its own space, high 0 in a groove, 1 on a ridge
#ifdef RAIN
#include "rain.glsl"
#endif
#ifdef MEDUSA
#include "medusa_head.glsl"
#endif

// ---- the still water: rings from drops that fell before, and faint long waves
const vec4 DRIP[6] = vec4[6](vec4(0, 0, 5.1, 1.), vec4(3.4, 5.2, 2.6, .8), vec4(-6.1, 1.9, 3.7, .7), vec4(1.2, -7.4, 4.4, .9), vec4(-3.3, -4.1, 1.7, .8), vec4(8.6, -1.2, 3.1, .6));
// rings of one drop: capillary and gravity waves, each length runs with its own group speed, the short ones in front
vec2 splashSlope(vec2 p, float fp) {
  vec2 q = p - P.splash.xy; float r = length(q) + 1e-4, t = P.splash.z, s = 0; if (t <= 0) return vec2(0);
  for (int i = 0; i < 14; i++) { float l = .0045 * pow(1.33, float(i)), k = TAU / l, om = sqrt(9.81 * k + 7.3e-5 * k * k * k), cg = (9.81 + 2.19e-4 * k * k) / (2 * om), w = l * 1.6 + .10 * cg * t; s += exp(-sq((r - cg * t) / w)) * cos(k * r - om * t) * exp(-t * 4e-6 * k * k) * exp(-.5 * sq(fp * k * .5)) * smoothstep(.0045, .012, l) / (1 + sq(l / .05)); }
  return q / r * s * P.splash.w * sqrt(.02 / (r + .02));
}
vec2 waterSlope(vec2 p, float fp) {
  vec2 s = P.splash.w > 0 ? splashSlope(p, fp) : vec2(0);
  vec2 b = vec2(0);
  for (int i = 0; i < 6; i++) { vec2 q = p - DRIP[i].xy; float d = length(q) + 1e-3, R = DRIP[i].z + P.matter * .35, w = .55 + .1 * R, k = TAU / .16, e = exp(-sq((d - R) / w)) * DRIP[i].w * .020 / sqrt(1 + d) * exp(-.5 * sq(fp * k * .5)); b += q / d * e * cos(k * (d - R)); }
  for (int i = 0; i < 9; i++) { float a = float(i) * 2.4 + .3, k = TAU / (.35 * pow(1.42, float(i))); vec2 d = vec2(cos(a), sin(a)); b += d * .0042 * exp(-.5 * sq(fp * k * .5)) * cos(dot(p, d) * k + float(i * i) * 1.7 + P.matter * sqrt(9.8 * k)); }
  s += b * P.waves;
#ifdef RAIN
  if (P.waves >= 1) s += rainRings(p, fp);
#endif
  return s;
}
vec3 waterN(vec2 p, float fp) { vec2 s = waterSlope(p, fp); return normalize(vec3(-s.x, 1, -s.y)); }

Hit trace(vec3 o, vec3 d, float tmin, float tmax, uint mask) {
  Hit h; h.t = tmax; h.kind = NONE; h.n = h.ng = h.nb = vec3(0, 1, 0); h.d = d; h.carved = false; h.high = 1; rayQueryEXT q; rayQueryInitializeEXT(q, AS[P.tlas], gl_RayFlagsOpaqueEXT, mask, o, tmin, d, tmax); rayQueryProceedEXT(q);
  if (rayQueryGetIntersectionTypeEXT(q, true) != gl_RayQueryCommittedIntersectionNoneEXT) {
    h.t = rayQueryGetIntersectionTEXT(q, true); uint ci = rayQueryGetIntersectionInstanceCustomIndexEXT(q, true), pi = rayQueryGetIntersectionPrimitiveIndexEXT(q, true); vec2 b = rayQueryGetIntersectionBarycentricsEXT(q, true); vec3 w = vec3(1 - b.x - b.y, b);
#ifdef MEDUSA
    if (ci == HEAD_ID) { vec3 tv[3]; rayQueryGetIntersectionTriangleVertexPositionsEXT(q, true, tv); headHit(h, pi, w, tv); } else
#endif
    { Rec r = P.rec.r[ci]; uvec3 id = r.i.t[pi]; Vtx A = r.v.v[id.x], B = r.v.v[id.y], C = r.v.v[id.z]; h.kind = HALL; h.n = rotY(normalize(unpackN(A.n) * w.x + unpackN(B.n) * w.y + unpackN(C.n) * w.z), r.yaw); h.tg = rotY(unpackN(A.t) * w.x + unpackN(B.t) * w.y + unpackN(C.t) * w.z, r.yaw);
      h.uv = A.uv * w.x + B.uv * w.y + C.uv * w.z; h.lm = A.lm * w.x + B.lm * w.y + C.lm * w.z + vec2(r.lm); h.mat = A.mat & 3u; h.hand = (A.mat & 256u) != 0u ? -1. : 1.; h.seed = r.seed;
      vec3 tv[3]; rayQueryGetIntersectionTriangleVertexPositionsEXT(q, true, tv); h.ng = rotY(normalize(cross(tv[1] - tv[0], tv[2] - tv[0])), r.yaw); if (dot(h.ng, h.n) < 0) h.ng = -h.ng; h.nb = h.n;
      if (CARVED && (A.mat & 512u) != 0u) { h.q = rayQueryGetIntersectionObjectRayOriginEXT(q, true) + rayQueryGetIntersectionObjectRayDirectionEXT(q, true) * h.t; if (h.q.y > .1 && h.q.y < 6.4) { h.carved = true; h.yaw = r.yaw; h.nb = rotY(normalize(vec3(h.q.x, 0, h.q.z)), r.yaw); h.n = rotY(carve(h.q, h.t * pxAngle / max(abs(dot(h.nb, d)), .12), h.high), r.yaw); } } }
    if (!h.carved) h.nb = h.n;
  }
  if (P.dropR > 0 && (mask & 2u) != 0u) {              // the drop that carries the light: a sphere, a little flattened and alive
    vec3 q = (o - P.dropP) / vec3(1, .965, 1), e = d / vec3(1, .965, 1); float a = dot(e, e), b = dot(q, e), c = dot(q, q) - sq(P.dropR), D = b * b - a * c; if (D > 0) { float s = sqrt(D), t = (-b - s) / a; if (t < tmin) t = (-b + s) / a; if (t > tmin && t < h.t) { h.t = t; h.kind = MESH; h.n = h.ng = h.nb = normalize((q + e * t) / vec3(1, .965, 1)); } } }
  if ((mask & 2u) != 0u && abs(d.y) > 1e-7) { float tw = -o.y / d.y; if (tw > tmin && tw < h.t) { vec2 w = o.xz + d.xz * tw; if (max(abs(w.x), abs(w.y)) > P.waterMeshR) { h.t = tw; h.kind = PLANE; h.ng = vec3(0, 1, 0); h.n = h.nb = waterN(w, tw * pxAngle / max(abs(d.y), .03)); } } }
  return h;
}
// Seen from above, the building is cut level at CUT like in an architect's section, and light doesn't notice. Moves the start of a camera ray
// to the cut; solid(): the ray started inside masonry
const float CUT = 8.8;
float enter(inout vec3 o, vec3 d) { if (P.open == 0) return 0.; float s = d.y < -1e-3 ? max((CUT - o.y) / d.y, 0.) : 1e4; o += d * s; return s; }
bool solid(Hit h, vec3 d) { return P.open != 0 && (h.kind == NONE || (h.kind == HALL && dot(h.ng, d) > 0)); }
bool blocked(vec3 o, vec3 d, float t) { rayQueryEXT q; rayQueryInitializeEXT(q, AS[P.tlas], gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsOpaqueEXT, 1, o, 0, d, t); rayQueryProceedEXT(q); return rayQueryGetIntersectionTypeEXT(q, true) != gl_RayQueryCommittedIntersectionNoneEXT; }

// How much of a light in direction l, r metres away, gets to the surface. On a column the smooth shape decides where light only grazes it: one rough facet lit and the next one not would be a row of dashes
float reaches(Hit h, vec3 p, vec3 l, float r, float fp) {
  if (CARVED && h.carved) { float s, v = carveLit(h.q, rotY(l, (4u - h.yaw) & 3u), max(fp, h.t * pxAngle / max(abs(dot(h.nb, h.d)), .12)), s); return v > .004 && !blocked(p + h.nb * .004 + l * s, l, r - s - .03) ? v : 0.; }
  bool stone = h.kind == HALL && h.mat == 2u; vec3 n = stone ? h.nb : FACET; float c = dot(n, l), far = stone ? .03 : GRAZE; if (c <= 0) return 0.; return blocked(p + n * (.004 + far * sq(1 - c)), l, r - .03) ? 0. : smoothstep(0., far > 0 ? .25 : .10, c);
}
float fall(float r) { return pow(max(r, .05), -P.falloff); }
// What the crown does to the source's light in direction w, where it is f metres old; ang: the angle the sample covers. Matter
// jumps: light that left before a jump still carries the old pattern (goboDelay: table over f of new state, old state, share of the new).
float lid(float up, float f) { if (P.lid.x <= 0) return 1.; float top = f > P.lidAge.x ? P.lid.x : f > P.lidAge.y ? P.lid.y : P.lid.z; return smoothstep(top + .02, top - .02, up); }
// lens: from 32 to 40 the lamp is under water: contrast, gain and chroma of its lines (contrast 0: as in all other bars), and how much of the light straight up is held back, which would blind a camera over it.
vec3 gobo(vec3 w, float f, float ang) {
  if (P.gobo < 0) return vec3(lid(w.y, f)); if (w.y <= 0) return vec3(P.lens.x > 0 ? 0. : 1.); w = normalize(vec3(w.x, max(w.y, .012), w.z)); vec4 s = texelFetch(T2[P.goboDelay], ivec2(clamp(f * P.wave.inv, 0., WAVE_N - 1), 0), 0); vec2 uv = hemiE(w); float lod = log2(max(ang, 1e-6) / sqrt(hemiO(w)) * float(textureSize(T2A[P.gobo], 0).x)) - .5;
  vec3 g = tex2al(P.gobo, CLAMP, vec3(uv, s.x), lod).rgb; if (s.z < 1) g = mix(tex2al(P.gobo, CLAMP, vec3(uv, s.y), lod).rgb, g, s.z); if (P.lens.x > 0) { g = pow(g * P.lens.y, vec3(P.lens.x)) * (1 - P.lens.w * smoothstep(.80, .95, w.y)); return max(mix(vec3(lum(g)), g, P.lens.z), vec3(0)); } g = pow(g, vec3(2.5, 2.7, 3.0)) * .8; return mix(vec3(lum(g)), g, .6);
}

const vec3 DUSK = vec3(.026, .052, .108);               // what the eye still makes out of a hall gone dark, of the bounced light it had
struct Mat { vec3 alb, n; float rough, ao, wet; };
Mat material(Hit h, vec3 p, vec3 d, float fp) {
  Mat m; int k = int(h.mat); vec3 N = h.n, T = normalize(h.tg - N * dot(N, h.tg)), B = cross(N, T) * h.hand; float c = max(abs(dot(N, d)), .08);
  vec3 a1 = normalize(cross(d, abs(d.y) < .99 ? vec3(0, 1, 0) : vec3(1, 0, 0))), a2 = cross(a1, d); a1 = fp * (a1 - d * dot(a1, N) / (dot(d, N) < 0 ? -c : c)); a2 = fp * (a2 - d * dot(a2, N) / (dot(d, N) < 0 ? -c : c));
  int kk = min(k, 2); float s = 1. / P.tile[kk]; vec2 uv = h.uv * s, gx = vec2(dot(a1, T), dot(a1, B)) * s, gy = vec2(dot(a2, T), dot(a2, B)) * s; vec4 ta = tex2g(P.texA[kk], ANISO, uv, gx, gy), tb = tex2g(P.texB[kk], ANISO, uv, gx, gy);
  vec2 nm = (tb.xy * 2 - 1) * (k == 2 ? .8 : 1.); m.n = normalize(T * nm.x - B * nm.y + N * sqrt(max(.05, 1 - dot(nm, nm)))); m.alb = ta.rgb * ALBEDO[k]; m.ao = ta.a; m.rough = tb.z;
  vec4 n1 = tex3l(P.noise, REPEAT, p * .071 + float(h.seed & 7u) * .13, 0), n2 = tex3l(P.noise, REPEAT, p * .43, 0);
  if (k == 0) { float salt = smoothstep(.52, .78, n1.x + (n2.y - .5) * .5) * .75; m.alb = mix(m.alb, vec3(.62, .60, .55) * (.6 + .4 * tb.w), salt * (.35 + .65 * tb.w)); m.alb *= .72 + .6 * n1.w; }
  if (k == 1) m.alb *= .65 + .75 * n1.y;
  if (k == 2) {                                         // Marmara marble: grey bedding bands along the shaft, streaks from the capital down, faint rings of old water levels
    float o = float(h.seed & 255u) * .137, an = float(h.seed >> 8 & 255u) * .0245, kind = hash1(h.seed * 31u); vec3 ax = vec3(cos(an), .14, sin(an)), w = p + (tex3l(P.noise, REPEAT, p * vec3(.21, .16, .21) + o, 0).xyz - .5) * vec3(.75, .9, .75); float q = dot(w, ax) + w.y * .22 * (kind - .3);
    float bands = tex3l(P.noise, REPEAT, vec3(q * .50 + o, w.y * .085, w.z * .1 + o), 0).x * .6 + tex3l(P.noise, REPEAT, vec3(q * 1.3, w.y * .22 + o, w.x * .3), 0).x * .4, cloud = tex3l(P.noise, REPEAT, p * vec3(.9, .5, .9) + o, 0).x;
    vec3 pale = kind < .6 ? vec3(.47, .46, .435) : kind < .85 ? vec3(.40, .38, .345) : vec3(.33, .34, .335); float vein = smoothstep(.055, .0, abs(bands - .5)) * smoothstep(.35, .6, cloud); m.alb = pale * mix(vec3(1), vec3(.66, .69, .73), smoothstep(.40, .66, bands)) * (.80 + .40 * cloud) * (1 - .30 * vein);
    float phi = atan(h.n.z, h.n.x), streak = tex3l(P.noise, REPEAT, vec3(cos(phi) * .42, p.y * .030, sin(phi) * .42) + o, 0).x, fine = tex3l(P.noise, REPEAT, vec3(cos(phi) * 1.3, p.y * .05, sin(phi) * 1.3) + o + n2.x * .05, 0).y;
    m.alb *= mix(vec3(1), vec3(.66, .64, .59), smoothstep(.50, .74, streak * .85 + fine * .15)); m.alb = mix(m.alb, vec3(.55, .54, .51), smoothstep(.50, .80, fine) * smoothstep(.42, .60, streak) * .30);
    float y = p.y + (n1.x - .5) * .30 + (n2.y - .5) * .06; for (int i = 0; i < 3; i++) { float l = vec3(1.18, 1.52, 2.35)[i]; m.alb *= 1 - .16 * smoothstep(.0, .05, l - y) * smoothstep(.7, .0, l - y) * (.4 + n2.z); m.alb += .05 * exp(-sq((y - l) / .015)) * n2.x; }
    m.alb *= mix(1., lum(ta.rgb) / .24, .22) * (.84 + .16 * smoothstep(.10, .45, tb.w)); m.rough = mix(m.rough, .42, .6); m.alb *= MARBLE; }
  if (k == 3) { m.alb = vec3(.10, .095, .075) * (.6 + .8 * n2.x); m.rough = .8; }
  float line = p.y - .32 - .5 * (n1.y - .5) - .16 * (n2.x - .5); m.wet = smoothstep(.45, -.1, line) + .5 * smoothstep(.62, .8, n1.y) * step(.5, float(k == 0 || k == 1)); m.wet = sat(m.wet); if (k == 2 && dot(p.xz - vec2(7.39248, 2.46416), p.xz - vec2(7.39248, 2.46416)) < .7) m.wet = max(m.wet, .35 + .5 * smoothstep(.35, .6, n2.x));      // the Column of Tears is never dry
  m.alb *= mix(vec3(1), h.carved ? vec3(.44, .435, .43) : vec3(.42, .45, .40), m.wet); m.alb = mix(m.alb, vec3(.05, .065, .035), .6 * smoothstep(.12, -.05, line + .25) * smoothstep(.4, .6, n2.y)); m.rough = mix(m.rough, h.carved ? .34 : .22, m.wet * .85); m.n = normalize(mix(m.n, N, m.wet * .35)); m.alb = min(m.alb, vec3(.85)); return m;
}
vec3 brdf(Mat m, vec3 v, vec3 l) {                      // diffuse + GGX, without the cosine
  vec3 h = normalize(v + l); float a = max(sq(m.rough), .02), a2 = a * a, nh = sat(dot(m.n, h)), nv = max(dot(m.n, v), .05), nl = max(dot(m.n, l), 1e-3), vh = sat(dot(v, h));
  float D = a2 / (PI * sq(nh * nh * (a2 - 1) + 1)), G = .5 / (nl * sqrt(a2 + (1 - a2) * nv * nv) + nv * sqrt(a2 + (1 - a2) * nl * nl)), F = .04 + .96 * pow(1 - vh, 5.); return m.alb * (1 - F) / PI + vec3(D * G * F);
}
#ifdef DRIPS
#include "drips.glsl"
#endif
// The hall's echo at a light map position, 'delay' metres ago: impulse response times this frame's table (echo.comp)
vec3 echoAt(vec2 lm, float delay, vec3 n, vec3 ng) {
  vec2 uv = lm / vec2(textureSize(T2[P.irDist], 0)); float r = tex2l(P.irDist, CLAMP, uv, 0).r, v = ((r + delay) * float(ECHO_ROWS - 1) / ECHO_MAX + .5) / float(ECHO_ROWS); if (r <= 0 || v >= 1) return vec3(0); vec3 s = vec3(0);
  for (int l = 0; l < IRL; l++) { vec4 h = tex2al(P.ir, CLAMP, vec3(uv, l), 0); for (int c = 0; c < 3; c++) s[c] += dot(h, tex2l(P.echo, CLAMP, vec2((float(l * 3 + c) + .5) / float(IRL * 3), v), 0)); }
  vec3 D = tex2l(P.irDir, CLAMP, uv, 0).xyz; float g = max(dot(ng, D), .12);                                     // relief: the bent normal against the direction most of it comes from
  return s * pow(max(r, .5), -P.falloff) * clamp(1 + (dot(n, D) - dot(ng, D)) / g * .8, .15, 2.2);
}
// all the light that would ever bounce here from one flash of the lamp: how the hall looks in the dark, without a shadow or a front
float restAt(vec2 lm) {
  vec2 uv = lm / vec2(textureSize(T2[P.irDist], 0)); float r = tex2l(P.irDist, CLAMP, uv, 0).r, s = 0; if (r <= 0) return 0.; for (int l = 0; l < IRL; l++) s += dot(tex2al(P.ir, CLAMP, vec3(uv, l), 0), vec4(1)); return s * pow(max(r, .5), -.4);
}
// light leaving surface point p towards -d, as it was 'delay' metres ago
vec3 shade(Hit h, vec3 p, vec3 d, float delay, float fp) {
  Mat m = material(h, p, d, fp); m.ao *= mix(.3, 1., h.high); vec3 c = vec3(0), v = -d; sunlit = false; bool below = p.y < -.002;
  vec3 l = P.L - p; float r = length(l); l /= r; float nl = dot(m.n, l), f = r + delay + (below ? .33 * -p.y / max(l.y, .05) : 0.);
#ifdef RAIN
  if (p.y > HOLEY && nl > 0) nl += .15;                  // the well's bricks stand out unevenly; light from far below catches their lower edges
#endif
  if (P.dark == 0) {
  if (nl > 0) { vec3 e = waveAt(P.wave, f, .02 + fp * 1.5); float k = max(e.r, max(e.g, e.b)) > 1e-6 ? reaches(h, p, l, r, fp) : 0.; if (k > 0) { sunlit = !h.carved && lum(e) * fall(r) * P.exposure > .06; c += brdf(m, v, l) * nl * k * e * fall(r) * gobo(-l, f, fp / r) * (below ? .55 * (1 - fresnel(max(l.y, .02), IOR)) * exp(p.y / max(l.y, .05) * vec3(1.6, .7, .8)) : vec3(1)); } }
  if (P.L.y > .1 && !below && P.bare == 0) {            // by way of the water's surface
    vec3 M = vec3(P.L.x, -P.L.y, P.L.z), l2 = M - p; float r2 = length(l2); l2 /= r2; float n2 = dot(m.n, l2), F = fresnel(max(-l2.y, 0.), IOR);
    if (n2 > 0 && F > .005) { vec3 e = waveAt(P.wave, r2 + delay, .05 + fp); if (max(e.r, max(e.g, e.b)) > 1e-6) { float t = p.y / -l2.y; vec3 q = p + l2 * t, k = P.L - q; float kl = length(k), w = reaches(h, p, l2, t + .03, fp); if (w > 0 && !blocked(q + vec3(0, .002, 0), k / kl, kl)) { vec2 s = waterSlope(q.xz, .03), sx = waterSlope(q.xz + vec2(.02, 0), .03), sz = waterSlope(q.xz + vec2(0, .02), .03);
      float D = 2 * t * length(q - M) / r2; vec2 a = (sx - s) / .02 * D, b = (sz - s) / .02 * D; float J = abs((1 - a.x) * (1 - b.y) - a.y * b.x); c += brdf(m, v, l2) * n2 * w * e * F * fall(r2) * min(1 / max(J, .08), 6.); } } }          // focusing by the ripples' curvature
  }
  float dark = P.dusk > 0 ? 1 - smoothstep(-.3, .3, f - P.dusk) : 0.; c += m.alb * m.ao * echoAt(h.lm, dark > 0 ? max(delay, P.dusk - r + 1) : delay, m.n, h.nb) * P.giGain * mix(P.echoTint, DUSK, dark);
  }
#ifdef RAIN
  c += m.alb * m.ao * wellLight(p, m.n) * (below ? exp(p.y * vec3(1.6, .7, .8)) * (.7 + .6 * tex3l(P.noise, REPEAT, vec3(p.x, P.matter * .8, p.z) * 2.3, 0).y) : vec3(1));
#endif
#ifdef DRIPS
  c += dripShade(m, h, p, v, delay, fp);
#endif
  if (P.night > 0) c += m.alb * m.ao * DUSK * (P.night * restAt(h.lm) * (below ? .2 : 1.));
  return c;
}
#ifdef RAIN
vec3 hallThrough(vec3 c, vec3 d, float w) { Hit h = trace(c, d, .004, 60., 1u); if (h.kind != HALL) return vec3(0); vec3 p = c + d * h.t; return shade(h, p, d, 0, h.t * w) * (d.y < 0 && p.y < 0 ? .1 : 1.); }
#endif
// Light scattered towards the eye on a segment of length S. Steps are even in asinh of the distance to the source; the
// emission between two steps is a difference of the wave table, so thin shells stay exact. late: the light seen at s is s
// metres older (every segment but the first).
// spU, spV: a pixel's width and height per metre of distance. The mist pass sets them: every step then samples another spot of its pixel, which antialiases the shafts for nothing
vec3 spU = vec3(0), spV = vec3(0); float spBase = 0;
vec3 fog(vec3 o, vec3 d, float S, float delay, bool late, int N, float jit) {
  if (P.dark != 0 || P.fog <= 0) return vec3(0);
  vec3 lo = P.L - o; float sm = dot(lo, d), b = sqrt(max(dot(lo, lo) - sm * sm, sq(P.srcRadius))), u0 = asinh(-sm / b), u1 = asinh((S - sm) / b), du = (u1 - u0) / N, fA = length(lo) + delay; vec3 sum = vec3(0), FA = waveF(P.wave, fA);
  for (int i = 0; i < N; i++) {
    float u = u0 + du * (i + 1), s = sm + b * sinh(u), r = b * cosh(u), f = r + delay + (late ? s : 0.); vec3 FB = waveF(P.wave, f), e = abs(f - fA) > .03 ? (FB - FA) / (f - fA) : waveAt(P.wave, .5 * (f + fA), .04);
    if (max(e.r, max(e.g, e.b)) > 1e-6) {
      float um = u - du * (1 - jit), sh = sinh(um), rm = b * cosh(um), ss = sm + b * sh; vec3 p = o + d * ss + (spU * (fract(i * .754877666 + jit) - .5) + spV * (fract(i * .569840296 + jit) - .5)) * (spBase + ss), w = (p - P.L) / rm;
      if (texcl(P.shadow, NEAREST, w, 0).r > rm - .06) { float cs = -sh * b / rm, g1 = .55, ph = mix(1., (1 - g1 * g1) / pow(1 + g1 * g1 - 2 * g1 * cs, 1.5), .6) / (4 * PI), dens = .35 + 1.3 * tex3l(P.noise, REPEAT, p * vec3(.045, .07, .045), 0).x * tex3l(P.noise, REPEAT, p * .17, 0).y * 2. + .8 * exp(-max(p.y, 0.) * .9);
        sum += e * gobo(w, .5 * (f + fA), max(du / cosh(um), BROAD * length(spU) * (spBase + ss) / rm)) * dens * ph * fall(rm) * rm * exp(-P.fog * ss * .6); }
    }
    if (P.L.y > .1 && !late) {                          // the source's image in the water sends its own shells
      float um = u - du * (1 - jit), ss = sm + b * sinh(um); vec3 p = o + d * ss, w = p - vec3(P.L.x, -P.L.y, P.L.z); float r2 = length(w); w /= r2; float F = fresnel(max(w.y, 0.), IOR), wd = b * cosh(um) * du;
      if (F > .004 && p.y > 0) { vec3 e2 = waveAt(P.wave, r2 + delay, max(.05, wd * .5)); if (max(e2.r, max(e2.g, e2.b)) > 1e-6 && texcl(P.shadowM, NEAREST, w, 0).r > r2 - .08) sum += e2 * F * fall(r2) * b * cosh(um) * (.35 + .8 * exp(-max(p.y, 0.) * .9) + .6 * tex3l(P.noise, REPEAT, p * .17, 0).y) / (4 * PI) * 1.2 * exp(-P.fog * ss * .6); }
    }
    FA = FB; fA = f;
  }
  return sum * du * P.fog;
}
// everything the mist sends to the eye on a camera ray of length S
vec3 mist(vec3 o, vec3 d, float S, float jit) {
  vec3 L = fog(o, d, S, 0., false, MIST_N, jit);
#ifdef DRIPS
  L += dripFog(o, d, S, 0., false);
#endif
  return L;
}
// the same from the half-size picture of mist.glsl, a box of 2 x 2 of its pixels: that averages the four offsets of its steps exactly; the distances keep columns apart
vec3 mistAt(vec2 px, vec3 o, vec3 d, float S, float jit) {
  if (P.mistTex < 0) return fog(o, d, S, 0., false, FOG_N, jit);
  vec2 q = px * .5 - .5; ivec2 i = ivec2(floor(q)), hi = textureSize(T2[P.mistTex], 0) - 1; vec2 f = q - vec2(i); vec4 s = vec4(0); float tol = .02 + .03 * S; i = ivec2(round(q)); f = q - vec2(i) + .5; vec2 W[3] = vec2[3]((1 - f) * .5, vec2(.5), f * .5);
  for (int k = 0; k < 9; k++) { ivec2 c = ivec2(k % 3, k / 3); vec4 m = texelFetch(T2[P.mistTex], clamp(i + c - 1, ivec2(0), hi), 0); s += vec4(m.rgb, 1) * (W[c.x].x * W[c.y].y + .001) * exp(-abs(m.a - S) / tol); }
  return s.a > .02 ? s.rgb / s.a : mist(o, d, S, jit);
}
