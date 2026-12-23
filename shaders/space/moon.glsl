// On the Moon, in the Earth's shadow. The light: a ring of fire 1.9 degrees wide and thinner than a pixel, all sunsets of the world at
// once; and the flash inside its black disc. Shadows are rays, no noise but a fine dither, no history.
#include "bindless.glsl"
#include "milky.glsl"
struct Vtx { vec3 p; uint n; vec2 uv; };                // uv: albedo, openness to the sky
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer VtxBuf { Vtx v[]; };
struct Rec { VtxBuf v; PU3 i; float scale; uint seed, kind; float spare; };         // kind 0: ground, 1: rock
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer RecBuf { Rec r[]; };
struct Params {
  vec3 pos, fwd, right, up; float tx, ty; int w, h, frame; float exposure, px;
  vec3 earth, ex, ey; float radius; vec3 sun, flashDir; vec2 ecl; mat3 icrs, ecef; float ring; vec3 flash; float corona, cities;
  RecBuf rec; int tlas, tRing, tNoise, tNight, tMilky; float milky, time, ringSee, point; int nFar; vec4 far[24];      // point: the flash as the lens sees it; far: other lightning on the night side, direction and strength
};
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer ParamBuf { Params p; };
layout(push_constant, scalar) uniform PC { ParamBuf b; int hdr, depth, id; PU list; } pc;
Params P;
bool blocked(vec3 o, vec3 d) { rayQueryEXT q; rayQueryInitializeEXT(q, AS[P.tlas], gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsOpaqueEXT, 255, o, 0, d, 1e6); rayQueryProceedEXT(q); return rayQueryGetIntersectionTypeEXT(q, true) != gl_RayQueryCommittedIntersectionNoneEXT; }

// Lunar soil (Hapke 1986 without the crater term): scatters back to where the light comes from, no darkening towards the limb
float regolith(float mu0, float mu, float cg) {         // times pi, for albedo 1; cg: cosine of the angle between light and eye
  float g = acos(clamp(cg, -1., 1.)), B = 1 / (1 + tan(min(g, 3.) * .5) / .07), Pg = 1 + .29 * cg + .195 * (3 * cg * cg - 1); return .5 * mu0 / (mu0 + max(mu, 1e-3)) * ((1 + B) * Pg + .25) * mix(1., .75, smoothstep(1.6, 3., g));
}
// The sky: what a ray that leaves the ground sees
float spot(vec3 d, vec3 to, float px, float w) { vec3 v = d - to; w = sqrt(w * w + .38 * sq(px * UNIT)); return exp(-dot(v, v) / (2 * w * w)) / (TAU * w * w) * 1e-7; }    // a small light of width w, its flux exact
vec3 ringMean() { vec3 c = tex2l(P.tRing, REPEAT, vec2(.5), 20.).rgb; return mix(vec3(lum(c)), c, .75); }      // what it sends to the ground: a quarter less red than it is, or one would think of Mars
vec3 ringAt(float a) { return tex2l(P.tRing, REPEAT, vec2(a / TAU, .5), 0).rgb; }
vec3 sky(vec3 d, float px) {
  vec3 L = milkyWay(P.tMilky, d * P.icrs, px) * P.milky; float z = dot(d, P.earth); if (z <= 0) return L; vec2 q = vec2(dot(d, P.ex), dot(d, P.ey)); float r = atan(length(q), z), a = atan(q.y, q.x), R = P.radius;
  // The Sun's outer corona: anybody in a shadow this deep would see it. Dust lit by the Sun (isophotes are ellipses along the ecliptic,
  // flatter outwards, Koutchmy and Lamy 1985), and, near the minimum of activity, streamers in two wings over its equator. That plane lies level at the Moon's poles
  if (r > R) { vec2 s = vec2(dot(P.sun, P.ex), dot(P.sun, P.ey)), v = (q - s) / .00465, ax = P.ecl; float x = dot(v, ax), y = dot(v, vec2(-ax.y, ax.x)), e = length(v), fl = mix(.80, .50, smoothstep(3., 50., e)), f = length(vec2(x, y / fl));
    float K = 0; for (int i = 0; i < 9; i++) { vec4 h = vec4(hash1(i * 4 + 11), hash1(i * 4 + 12), hash1(i * 4 + 13), hash1(i * 4 + 14)); float side = (i & 1) == 0 ? 1. : -1., an = (h.x - .5) * .62 * (i < 5 ? .7 : 1.6), u = x * side * cos(an) + y * sin(an), w = -x * side * sin(an) + y * cos(an); if (u <= .5) continue; float wd = .28 + .85 * h.y * exp(-u * .14) + u * (.016 + .03 * h.z); K += (.35 + h.w) * exp(-.5 * w * w / (wd * wd)) * pow(e, -2.55); }
    L += P.corona * (vec3(1., .955, .90) * (1.5 * pow(f, -2.3) + .006 * pow(f / 12 + .6, -1.5)) + vec3(.95, .98, 1.) * 2.2 * K * smoothstep(60., 6., e)); }
  if (r < R) { L = vec3(0);                                                // the night side: cities, and lightning somewhere all the time
    vec2 k = q / sin(R); float zz = sqrt(max(0., 1 - dot(k, k))); vec3 n = normalize(k.x * P.ex + k.y * P.ey - zz * P.earth), g = n * P.ecef; float lod = log2(max(px / R / max(zz, .1) / TAU * float(textureSize(T2[P.tNight], 0).x), 1.)); float v = tex2l(P.tNight, EQUIRECT, vec2(atan(g.y, g.x) / TAU + .5, acos(clamp(g.z, -1., 1.)) / PI), lod).r; L += P.cities * v * 655.35 * .02 * vec3(1., .57, .26);
    for (int i = 0; i < P.nFar; i++) L += spot(d, P.far[i].xyz, px, 7e-5) * P.far[i].w * vec3(.75, .84, 1.);
    if (P.point > 0) L += P.point * vec3(.72, .82, 1.) * (spot(d, P.flashDir, px, 2e-5) + .35 * spot(d, P.flashDir, px, 1.1e-4)); }
  // the ring: a line of flux along the limb, as wide as the lens draws a point
  float w = .62 * UNIT * px, x = (r - R) / w; if (abs(x) < 5) L += ringAt(a) * (P.ringSee * P.ring * exp(-.5 * x * x) / (R * w * 2.5066)); return L;
}
struct Hit { float t; vec3 n, ng; float alb, open; uint seed, kind; };
bool trace(vec3 o, vec3 d, out Hit h) {
  rayQueryEXT q; rayQueryInitializeEXT(q, AS[P.tlas], gl_RayFlagsOpaqueEXT, 255, o, 0, d, 1e6); rayQueryProceedEXT(q); if (rayQueryGetIntersectionTypeEXT(q, true) == gl_RayQueryCommittedIntersectionNoneEXT) return false;
  Rec r = P.rec.r[rayQueryGetIntersectionInstanceCustomIndexEXT(q, true)]; uvec3 i = r.i.v[rayQueryGetIntersectionPrimitiveIndexEXT(q, true)]; vec2 b = rayQueryGetIntersectionBarycentricsEXT(q, true); vec3 w = vec3(1 - b.x - b.y, b); Vtx A = r.v.v[i.x], B = r.v.v[i.y], C = r.v.v[i.z]; mat4x3 M = rayQueryGetIntersectionObjectToWorldEXT(q, true); mat3 N = mat3(M);
  h.t = rayQueryGetIntersectionTEXT(q, true); h.n = normalize(N * (unpackN(A.n) * w.x + unpackN(B.n) * w.y + unpackN(C.n) * w.z)); vec3 v[3]; rayQueryGetIntersectionTriangleVertexPositionsEXT(q, true, v); h.ng = normalize(N * cross(v[1] - v[0], v[2] - v[0])); if (dot(h.ng, h.n) < 0) h.ng = -h.ng; vec2 uv = A.uv * w.x + B.uv * w.y + C.uv * w.z; h.alb = uv.x; h.open = uv.y; h.seed = r.seed; h.kind = r.kind; return true;
}
vec3 sampleAt(vec2 px, float jit, out float z, out uint id) {
  vec2 s = px / vec2(P.w, P.h) * 2 - 1; vec3 d = P.fwd + P.right * s.x * P.tx - P.up * s.y * P.ty; float l = length(d); d /= l; z = 1e30; id = 0u; Hit h; if (!trace(P.pos, d, h)) { float q = 1 / l; return sky(d, P.px * q * q); }
  z = h.t / l; id = aaId(1u + (h.seed & 127u), h.kind == 0u ? P.earth : h.n);      // on soil only light and shadow make edges, not every tilt of the ground
  vec3 p = P.pos + d * h.t, n = h.n; float fp = h.t * P.px;
  // grit: dust and pebbles too small for the mesh, as steeper slopes and as pits that keep the grazing light out
  float pit = 1; if (fp < .02) { vec3 b = (tex3l(P.tNoise, REPEAT, p * 2.3, 0).xyz - .5) * smoothstep(.02, .006, fp) + (tex3l(P.tNoise, REPEAT, p.zxy * 7.1, 0).xyz - .5) * .8 * smoothstep(.007, .002, fp); n = normalize(n + (b - n * dot(b, n)) * .55); pit = 1 - .45 * smoothstep(.02, .5, length(b) - .08); }

  vec3 v = -d, o = p + h.ng * max(2e-4, h.t * 2e-5), E = vec3(0); float mu = max(dot(n, v), .02), tint = tex3l(P.tNoise, REPEAT, p * .13, 0).x; vec3 alb = h.alb * mix(vec3(1.02, 1., .97), vec3(1., .985, .955), tint) * (.9 + .2 * tex3l(P.tNoise, REPEAT, p * 1.7, 0).y) * pit
    * exp2(.55 * smoothstep(30., 8., fp) * (tex3l(P.tNoise, REPEAT, p * .0041, 0).z - .5) + .45 * smoothstep(5., 1.2, fp) * (tex3l(P.tNoise, REPEAT, p * .027, 0).x - .5));      // older and younger dust, in patches of some hundred and some ten metres
  // rays to the ring: four, and eight more between them where those disagree, so in the soft edges of shadows. The samples that refine
  // a pixel send two each: seven pairs, all in different directions
#ifdef EDGE
  const int FIRST = 2, ALL = 2, SOFT = 2;
#else
  const int FIRST = 4, ALL = 12, SOFT = 14;
#endif
  vec3 F = vec3(0); int seen = 0, up = 0, n0 = FIRST; for (int k = 0; k < ALL; k++) {
    if (k == 4) { if (seen == 0 || seen == up) break; n0 = ALL; }
    float a = TAU * (k < FIRST ? k + jit : (k - 4) % 4 + (k < 8 ? 1. : 2.) / 3 + jit) / FIRST; vec3 q = normalize(P.earth + tan(P.radius) * (cos(a) * P.ex + sin(a) * P.ey)); float c = dot(n, q); if (c <= 0 || dot(h.ng, q) <= 0) continue; up++; if (!blocked(o, q)) { seen++; F += regolith(c, mu, dot(q, v)); } }
  E = F * ringMean() / n0;
  vec3 c = E * alb * P.ring * 2, mean = ringMean(); float back = .5 - .5 * dot(n, P.earth);
  c += mean * TAU / PI * P.ring * alb * h.open * (.006 + .07 * sq(back));       // what the lit ground around sends into the shadows: it stands opposite the light, so it shows their relief
  if (P.flash.b > 0) {                                                       // the flash has a width, so its shadows have soft edges: two rays from opposite sides of it, and more where those disagree
    float a = dot(n, P.flashDir), lit = 0, m = 0; if (a > 0) for (int k = 0; k < SOFT; k++) { if (k == 2 && lit != 1) break; float w = TAU * (k * .5 + k / 2 * .381966 + jit); vec3 q = normalize(P.flashDir + .004 * sqrt(fract(jit * 7.3 + k * .618034)) * (cos(w) * P.ex + sin(w) * P.ey)); m++; if (dot(h.ng, q) > 0 && !blocked(o, q)) lit++; }
    lit /= max(m, 1.);
    lit *= mix(1., .2, smoothstep(2500., 5000., h.t) * smoothstep(.3, .1, mu));      // far away the crests turn their lit side from us: a line thinner than a pixel, that would break into dashes
    c += P.flash * alb * (lit * regolith(max(a, 0.), mu, dot(P.flashDir, v)) + h.open * .007 * sq(back)) / PI; }
  return c;
}
void aaSetup() { P = pc.b.p; }
#define AA_FRAME 0      // the camera stands still in every shot here, so the pattern may too: no shimmer in the soft shadows
#define AA_W P.w
#define AA_H P.h
#define AA_HDR pc.hdr
#define AA_DEPTH pc.depth
#define AA_ID pc.id
#define AA_LIST pc.list
#define AA_EXPOSURE P.exposure
#include "aa.glsl"
