// The house from outside, on the way to the hole in its shutter: scans, wet, in the light that main.glsl works out for the city, and what one sees through the
// hole. Rays in the room's metres, so that the last millimetres are exact; light in the city's.
#include "city/main.glsl"
#define FRONT
#define Hit RoomHit
#define Mat RoomMat
#define trace roomTrace
#define material roomMaterial
#define fresnel roomFresnel
#define hg roomHg
#include "city/room_look.glsl"
#undef Hit
#undef Mat
#undef trace
#undef material
#undef fresnel
#undef hg
layout(push_constant, scalar) uniform PC { RoomBuf b; int hdr, depth, id; PU list; ParamBuf city; int back; } pc;      // back: the city's own picture, which stays where the house isn't; negative: the house fills the screen
#define AA_FRAME R.frame
#define AA_W R.w
#define AA_H R.h
#define AA_HDR pc.hdr
#define AA_DEPTH pc.depth
#define AA_ID pc.id
#define AA_LIST pc.list
#define AA_EXPOSURE R.exposure
void aaSetup() { setup(pc.city); R = pc.b.p; }
vec3 there(vec3 v) { return R.ex * v.x + vec3(0, v.y, 0) + R.ez * v.z; }                  // a direction of the room in the city
vec3 here(vec3 v) { return vec3(dot(v, R.ex), v.y, dot(v, R.ez)); }                        // and back
float free(vec3 X, vec3 d, float t) { rayQueryEXT q; rayQueryInitializeEXT(q, AS[R.tlas], gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsOpaqueEXT, 4, X, 0, d, t); rayQueryProceedEXT(q); return rayQueryGetIntersectionTypeEXT(q, true) == gl_RayQueryCommittedIntersectionNoneEXT ? 1. : 0.; }
float reach(vec3 X, vec3 d, float t) { rayQueryEXT q; rayQueryInitializeEXT(q, AS[R.tlas], gl_RayFlagsOpaqueEXT, 4, X, 0, d, t); rayQueryProceedEXT(q); return rayQueryGetIntersectionTypeEXT(q, true) == gl_RayQueryCommittedIntersectionNoneEXT ? 1. : smoothstep(0., t, rayQueryGetIntersectionTEXT(q, true)); }      // 1: nothing nearer than t, less the nearer it is, so that no eave ends in a hard edge
const uint H_WALL = 0u, H_TRIM = 1u, H_WOOD = 2u, H_ROOF = 3u, H_IRON = 4u, H_PANE = 5u, H_BULB = 6u, H_ENAMEL = 7u, H_STONE = 8u, H_PAVE = 9u, H_LEAF = 10u, H_PETAL = 11u, H_CLAY = 12u, H_SCAN = 13u, H_CAR = 14u;
// The same past things too small for a shadow in so large a light (skip: a bit for each material): the lamp over the shutter before a stroke, a balcony's bars before a lantern
float clear(vec3 X, vec3 d, float far, uint skip) {
  float t = 0; for (int i = 0; i < 9; i++) { rayQueryEXT q; rayQueryInitializeEXT(q, AS[R.tlas], gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsOpaqueEXT, 4, X, t, d, far); rayQueryProceedEXT(q); if (rayQueryGetIntersectionTypeEXT(q, true) == gl_RayQueryCommittedIntersectionNoneEXT) return 1.; uint type = R.id.v[rayQueryGetIntersectionPrimitiveIndexEXT(q, true) + rayQueryGetIntersectionInstanceCustomIndexEXT(q, true)] & 15u; if ((skip >> type & 1u) == 0u) return 0.; t = rayQueryGetIntersectionTEXT(q, true) + .004; }
  return 0.;
}
const uint LAMP_ = 1u << H_ENAMEL | 1u << H_BULB;
const float FACE = .018;                                        // how far the shutter's outer face lies before the middle plane of the hole
const vec3 BULB = vec3(-.60, 2.495, 0);                         // over the shutter
const vec3 COAT_ = vec3(.085, .165, .165);                      // the shutter's paint, hinges and all
float above(vec3 X) { return X.y - (-9.2 + .016 * X.z + .00045 * X.z * X.z); }      // over the lane
const vec3 COATS[8] = vec3[8](vec3(.52, .60, .62), vec3(.72, .56, .34), vec3(.70, .66, .57), vec3(.68, .48, .41), vec3(.50, .57, .47), vec3(.62, .62, .60), vec3(.56, .33, .24), vec3(.66, .58, .46));      // the row's colours: ours pale blue
vec3 lampOf(int i) { return i == 0 ? R.bulb : vec3(1, .62, .30) * (150 * P.lights); }      // what it gives at one metre

// One of the scans at uv; gu, gv: how that grows per metre. sl: the slopes in the direction of u and v
vec4 scanned(int k, vec2 uv, vec3 gu, vec3 gv, RoomHit h, vec3 d, float fp, out vec3 n) {
  vec3 s = normalize(cross(h.ng, d) + 1e-5), t = cross(s, h.ng); float g = max(abs(dot(h.ng, d)), .04); s *= fp; t *= fp / g; vec2 dx = vec2(dot(gu, s), dot(gv, s)), dy = vec2(dot(gu, t), dot(gv, t));
  vec2 sl = (tex2g(R.house[k * 2 + 1], ANISO, uv, dx, dy).rg * 2 - 1) * SLOPE; n = normalize(h.n - unitOr0(gu) * sl.x - unitOr0(gv) * sl.y); return tex2g(R.house[k * 2], ANISO, uv, dx, dy);
}
// A window: glass, white net or drawn curtains, behind them a room with its lamp on, or none
void pane(inout Mat m, RoomHit h, vec3 d, float fp) {
  uint s = h.num & 255u, lit = h.num >> 8 & 3u, net = h.num >> 10 & 3u; float w = float(h.num >> 12 & 63u) / 40., h0 = hash1(s * 7u + 1u), h1 = hash1(s * 7u + 2u), h2 = hash1(s * 7u + 3u), e = max(fp, .002); vec2 q = h.uv;
  float a = q.x * 21 + 2.2 * sin(q.x * 6.1 + h0 * 40) + .5 * sin(q.y * 1.7 + h1 * 9), fold = .62 + .30 * sin(a) + .10 * sin(a * 2.7 + 1.) + .06 * sin(a * 6.3 + q.y); float side = net == 2u ? smoothstep(-.02, .02, abs(q.x) - w * (.50 + .22 * h2) + .05 * sin(q.y * 2.2 + h0 * 9) * (q.x > 0 ? 1 : -1)) : 0, sheer = net == 1u ? 1. : net == 2u ? .55 * (1 - side) : 0, blind_ = net == 3u ? smoothstep(-.01, .01, q.y - mix(1.1, 2.1, h1)) : 0;
  vec3 drape = h1 < .3 ? vec3(.42, .12, .09) : h1 < .6 ? vec3(.50, .38, .20) : vec3(.30, .36, .30); m.alb = mix(vec3(.015), mix(vec3(.42) * fold, drape * fold * .5, side), max(max(sheer * .6, side), blind_)); m.rough = .06; m.film = 1; m.f0 = .04; m.open = .8;
  if (lit > 0u) {
    float I = lit == 3u ? 1.9 : lit == 2u ? 1.15 : .42; vec3 col = h1 > .965 ? vec3(.42, .52, .78) : kelvin(.12 + .45 * h2 * h2) * mix(.55, 1.45, hash1(s * 7u + 4u)), in_ = room(vec3(q, 0), vec3(d.z, d.y, max(d.x, .05)), vec3(max(2 * w + 1.4, 3.2), 2.72, 3.4 + h1), s * 13u + 7u);
    float glow = .34 + .75 * exp(-dot(q - vec2(.3 * (h0 - .5), 1.9), q - vec2(.3 * (h0 - .5), 1.9)) * .9); vec3 cloth = vec3(1, .97, .90) * (glow * (.45 + .85 * fold)); vec3 L = mix(in_, cloth, sheer * .80); L = mix(L, drape * 1.9 * glow * fold, side); L = mix(L, vec3(.9, .74, .5) * glow * .8, blind_); m.emit = col * L * (I * P.lights); }
}
Mat outdoors(RoomHit h, vec3 X, vec3 d, float fp) {
  Mat m; m.emit = vec3(0); m.f0 = .04; m.rough = .5; m.film = .35; m.open = 1; m.hor = vec4(0); m.var = vec2(.01); m.n = h.n; m.side = vec3(0, 1, 0); m.alb = vec3(.3); float w = max(fp, 1e-4), wet = .66, ground = above(X); vec4 big = cloudy(X + 40, .22, w), fine = cloudy(X + 9, 2.1, w), a; vec3 n;
  switch (h.type) {
    case H_WALL: { a = scanned(0, h.uv / 2, h.gu / 2, h.gv / 2, h, d, fp, n); float run = tex3l(P.noise, REPEAT, vec3(h.uv.x * .37 + .1, h.uv.y * .05, float(h.num) * .3 + .2), log2(max(w * .37 * 128, 1.))).x; m.alb = COATS[h.num & 7u] * mix(vec3(1), a.rgb * 2, 1.25) * (.90 + .20 * big.x) * (.93 + .14 * fine.y) * (1 - .13 * smoothstep(.48, .74, run)) * mix(.72, 1., smoothstep(-.1, 1.1, ground + .5 * (fine.x - .5))); m.n = normalize(mix(h.n, n, 1.7)); m.rough = mix(.55, .30, smoothstep(.48, .74, run)); m.film = .30;
      if ((h.num & 8u) != 0u) { float y = h.uv.y / .155, f = fract(y), e = min(w / .155, 1.), lap = pulse(y, e, .0, .10), near = sat(1.4 - 2 * e); uint b = uint(int(floor(y)) + 400) * 31u + uint(int(floor(h.uv.x / 2.9 + .37 * floor(y))) + 90) * 7u; m.alb *= (1 - .62 * lap) * (1 + .16 * (hash1(b) - .5) * near); m.n = normalize(m.n + vec3(0, -.10 - .5 * pulse(y, e, .84, 1.), 0) * near); m.hor.z = .9 * smoothstep(.45, .10, f) * near; m.rough = .36; m.film = .4; } break; }      // painted boards that lap over each other
    case H_TRIM: m.alb = vec3(.74, .73, .69) * (.90 + .16 * big.y) * (.94 + .12 * fine.x); m.rough = .32; m.film = .45; break;
    case H_WOOD: { uint c = pcg(h.num); float x = h.uv.x, mir = x < 0 || x > 1 ? -1 : 1; x = x < 0 ? -x : x > 1 ? 2 - x : x; a = scanned(4, vec2(((c & 7u) + clamp(x, .02, .98)) / 8, h.uv.y / 1.13 + hash1(c)), h.gu * mir / 8, h.gv / 1.13, h, d, fp, n); float g = lum(a.rgb), y = X.y - 1.14, worn = n3(vec3(X.z * 190, X.y * 26, 5)) * .7 + n3(vec3(X.z * 520, X.y * 70, 9)) * .3 + .22 * smoothstep(.10, .0, min(x, 1 - x)) + .16 * exp(-y * 9), bare = smoothstep(.80, .86, worn) * sat(1.3 - w * 500);      // one coat of paint, satin; gone in small flakes along the joints and at the foot
      m.alb = mix(COAT_ * mix(.80, 1.20, sat(g * 2.4)) * (.93 + .14 * hash1(c + 5u)) * (.90 + .20 * fine.x), a.rgb * .55, bare); m.n = normalize(mix(h.n, n, 1.2)); m.rough = mix(.30, .5, bare); m.film = .5; break; }
    case H_ROOF: a = scanned(1, vec2(h.uv.x, -h.uv.y) / 2.5, h.gu / 2.5, -h.gv / 2.5, h, d, fp, n); m.alb = a.rgb * vec3(.82, .88, .95) * (.8 + .4 * big.y); m.n = n; m.rough = .42; m.film = .6; m.var = vec2(.03); wet = .7; break;
    case H_PAVE: a = scanned(2, X.xz / 2.5, vec3(1, 0, 0) / 2.5, vec3(0, 0, 1) / 2.5, h, d, fp, n); m.alb = a.rgb * (h.num == 1u ? 1.25 : .95) * (.75 + .5 * big.x); m.n = normalize(n + h.n * .6); m.rough = .20; m.film = 1.6; m.var = vec2(.02); wet = .30; break;
    case H_STONE: a = scanned(3, h.uv / 2.085, h.gu / 2.085, h.gv / 2.085, h, d, fp, n); m.alb = a.rgb * vec3(.92, .95, 1) * (.8 + .4 * big.x); m.n = n; m.film = .5; wet = .6; break;
    case H_IRON: m.alb = h.num == 3u ? vec3(.022) : h.num == 4u ? COAT_ * 1.1 : vec3(.030, .036, .034); m.rough = h.num == 3u ? .6 : .30; m.film = .7; wet = 1; break;
    case H_ENAMEL: m.alb = h.num == 1u ? vec3(.030, .036, .034) : dot(h.n, vec3(0, 1, 0)) < 0 ? vec3(.70, .69, .65) : vec3(.05, .11, .09); m.rough = .12; m.film = 1; wet = 1; break;
    case H_LEAF: { float t = n3(X * 23); m.alb = mix(vec3(.045, .105, .022), vec3(.10, .17, .045), t) * mix(1., .7, smoothstep(.55, .75, length(h.uv)) * step(.5, t)); m.rough = .35; m.film = .5; wet = 1; break; }
    case H_PETAL: m.alb = h.num == 0u ? vec3(.62, .035, .03) : h.num == 1u ? vec3(.66, .13, .27) : vec3(.72, .30, .24); m.rough = .6; m.film = .2; wet = 1; break;
    case H_CLAY: m.alb = vec3(.44, .19, .10) * (.8 + .4 * fine.x); m.film = .25; break;
    case H_SCAN: a = scanned(int(h.num), h.uv, h.gu, h.gv, h, d, fp, n); m.alb = a.rgb * (h.num == 5u ? vec3(2.2, 2.2, 2.1) : vec3(1)); m.n = n; m.rough = max(a.a, .25); m.film = h.num == 5u ? .5 : .6; break;
    case H_CAR: { uint p = h.num & 7u; vec3 c = p == 0u ? vec3(.34, .35, .36) : p == 1u ? vec3(.02, .035, .09) : p == 2u ? vec3(.55, .55, .53) : vec3(.20, .018, .016); Hit q; q.type = (h.num & 8u) != 0u ? T_GLASS : T_METAL; q.uv = h.uv; q.ng = h.ng; q.n = h.n; m.rough = .13; m.f0 = .05; m.film = 1; vehicle(c, m, q, d, fp); m.alb = c; wet = 1; break; }
  }
  if (h.type == H_PANE) pane(m, h, d, fp); else m.alb *= wet; return m;
}
// Light on the house. The strokes are lines from the ground to the cloud. Rays to a few points of one say where the house itself hides it, and between two that disagree a search finds the place, so that a shadow's edge is as soft as so long a light makes it
vec3 front(RoomHit h, vec3 X, vec3 d, float t, float fp) {
  if (h.type == H_BULB) return h.num == 2u ? vec3(1, .66, .34) * (60 * P.lights) : R.bulb / 2.6e-3;
  Mat m = outdoors(h, X, d, fp); vec3 o = X + h.ng * .002, rn = m.n, c = m.emit, Y = R.place + there(X - R.hole), n = there(m.n), eye = there(d); m.n = n; m.side = there(length(h.gu) > 1e-6 ? h.gu : vec3(0, 1, 0)); Hit q; q.B = vec3(0, 1, 0); Facet f = facet(m, q, eye); vec3 al = m.alb / PI;
  // under eaves and balconies and in the reveals less of the sky is seen: three short rays, from afar one
  float sky = reach(o, normalize(vec3(-.55, .80, .12)), 1.3); if (t < 16) sky = (sky + reach(o, normalize(vec3(-.45, .45, .77)), 1.3) + reach(o, normalize(vec3(-.45, .45, -.77)), 1.3)) / 3; float high = above(X); m.open *= mix(.35, 1., sky);
  c += (al * skyLight(Y, n, 0) + skyLight(Y, reflect(eye, n), 0) / PI * (.04 + .96 * pow(1 - sat(f.e.z), 5.)) * m.film) * (P.ambient * m.open) + al * vec3(1, .66, .40) * (P.lights * (.03 + .16 * exp(-max(high, 0.) / 4.)) * mix(.5, 1., sky));      // what the wet air over the city and the lit lane throw back
  if (pc.back >= 0) for (int k = 0; k < SKY.live; k++) {              // close by, the strokes are those that the picture inside needs, seen from its own place
    if (SKY.s[k].air == 0 || P.s[k].ct < distance(Y, SKY.s[k].foot) * .95) continue; vec2 g = Y.xz - SKY.s[k].foot.xz; float rho = max(length(g), 2.); Seg s[NSEG]; int N = segments(k, Y, 0, hStar(k, g, rho, Y.y, .01), s); if (N == 0) continue;
    vec3 sum[NSEG + 1]; sum[0] = vec3(0); for (int i = 0; i < NSEG; i++) sum[i + 1] = sum[i] + shine(m, f, s[i]); if (lum(sum[NSEG]) * R.exposure < .001) continue;
#define AT(u) here(mix(s[min(int(u), NSEG - 1)].a, s[min(int(u), NSEG - 1)].b, (u) - min(int(u), NSEG - 1)))
#define UPTO(u) mix(sum[min(int(u), NSEG - 1)], sum[min(int(u), NSEG - 1) + 1], (u) - min(int(u), NSEG - 1))
    bool close = t < 12; float du = close ? 1. : 2.5, v0 = clear(o, AT(0.), 40., LAMP_); for (float a = 0; a < NSEG - .01; a += du) { float b = a + du, v1 = clear(o, AT(b), 40., LAMP_), x0 = a, x1 = b, x; if (v0 != v1) for (int j = 0; j < (close ? 4 : 2); j++) { x = .5 * (x0 + x1); if (clear(o, AT(x), 40., LAMP_) == v0) x0 = x; else x1 = x; } x = .5 * (x0 + x1); c += v0 == v1 ? (UPTO(b) - UPTO(a)) * v0 : v0 > 0 ? UPTO(x) - UPTO(a) : UPTO(b) - UPTO(x); v0 = v1; } }
  for (int i = 0; i < 5; i++) {
    vec3 w = (i == 0 ? BULB : R.lane[i - 1]) - X, L = lampOf(i); float r2 = dot(w, w), l = sqrt(r2), near = i == 0 ? .05 : .34; w /= l; if (l > (i == 0 ? 14 : 21) || dot(w, h.ng) <= 0 || l < near) continue; if (i > 0) L *= smoothstep(21., 12., l); if (i == 0) L *= mix(.12, 1., smoothstep(.10, -.25, -w.y + .30)); if ((i == 0 ? free(o, w, l - near) : clear(o, w, l - near, LAMP_ | 1u << H_IRON)) == 0) continue;      // the shade keeps most of its light from what stands above it
    vec3 E = L / (r2 + .002); c += al * E * max(dot(rn, w), 0.) + gloss(E, w, rn, d, sqrt(sq(sq(m.rough)) + 2e-4)) * m.film; }
  // the wet lane shows the fronts, their windows and the lamps again, broken by its stones
  if (h.type == H_PAVE) { vec3 r = reflect(d, normalize(mix(h.n, rn, .35) + vec3(n3(X * 7) - .5, 0, n3(X * 7 + 31) - .5) * .09)); r.y = abs(r.y) + .01; RoomHit g = roomTrace(o, r, 0., 70., 4u); if (g.some && g.type != H_BULB) { vec3 Z = o + r * g.t; Mat w = outdoors(g, Z, r, fp + .03 * g.t); vec3 l = w.emit + w.alb * skyLight(Y, there(g.n), 0) * (P.ambient / PI); for (int i = 1; i < 5; i++) { vec3 v = R.lane[i - 1] - Z; float r2 = dot(v, v); l += w.alb / PI * lampOf(i) * (max(dot(g.n, v), 0.) / (r2 * sqrt(r2) + .1)); }
    c += l * ((.04 + .96 * pow(1 - sat(r.y), 5.)) * mix(1., 2.6, smoothstep(.40, .62, n3(X * .55 + 5)))); } }
  return c * exp(-airMean() * t);
}
// From far the bulb over the shutter is a point of light, smaller than a pixel
vec3 far(vec2 px, float before) {
  vec3 v = BULB - R.pos; float z = dot(v, R.fwd), r = length(v), m = r * 2 * R.ty / R.h, w = max(.03 / m, .9); if (z < 14 || before < z - 3) return vec3(0); vec2 q = px - (vec2(dot(v, R.right) / R.tx, -dot(v, R.up) / R.ty) / z * .5 + .5) * vec2(R.w, R.h);
  return R.bulb * (smoothstep(14., 45., r) * exp(-airMean() * r - .5 * dot(q, q) / (w * w)) / (6.2832 * w * w * m * m));
}
// The rain and the wet air round the lamps, as far as the eye sees along d
vec3 haze(vec3 d, float far) {
  vec3 c = vec3(0); for (int i = 0; i < 5; i++) { vec3 v = (i == 0 ? BULB : R.lane[i - 1]) - R.pos; float b = dot(v, d), h = sqrt(max(dot(v, v) - b * b, 0.) + .006); c += lampOf(i) * ((atan((far - b) / h) + atan(b / h)) / h * exp(-h / 2.2)); } return c * (.004 / (4 * PI));
}
vec3 sampleAt(vec2 px, float rnd, out float depth, out uint id) {
  vec2 q = px / vec2(R.w, R.h) * 2 - 1; vec3 d = R.fwd + R.right * q.x * R.tx - R.up * q.y * R.ty, c = vec3(0); float l = length(d), pa = 2 * R.ty / R.h; d /= l; RoomHit h = roomTrace(R.pos, d, .0002, 4000., 4u); ivec2 at = clamp(ivec2(px), ivec2(0), ivec2(R.w, R.h) - 1); vec3 X = R.pos + d * h.t; depth = imageLoad(I2[pc.depth], at).r; vec3 bulb = far(px, depth);
  if (!h.some || (pc.back >= 0 && depth < h.t / l - max(.6, .01 * h.t))) { id = AA_BLURRED; return pc.back < 0 ? vec3(0) : texelFetch(T2[pc.back], at, 0).rgb + bulb + haze(d, min(depth * l, h.t)); } depth = h.t / l; id = aaId(1u + (h.num * 7u + h.type & 127u), h.n);
  // the hole: a worn edge in the plank's outer face, the opening behind it, and in it the room. Between the two raw wood, lit from above by the lamp over the window like the plank itself
  float b = -R.pos.x / d.x, a = (-FACE - R.pos.x) / d.x; vec2 u = (R.pos + d * b - R.hole).yz, v = (R.pos + d * max(a, 0.) - R.hole).yz; float e = max(.5 * R.open * abs(1 - b / R.focus), .5 * pa * b), rim = .0058 + .0010 * (n3(vec3(normalize(v + 1e-7) * .15, 3.)) - .5) + .0004 * (n3(vec3(normalize(v + 1e-7) * .6, 7.)) - .5), lost = d.x > 0 ? smoothstep(rim + e, rim - e, length(v)) : 0., open = d.x > 0 ? smoothstep(R.radius + e, R.radius - e, length(u)) : 0.;
  if (open < 1) c = front(h, X, d, h.t, h.t * pa + R.open * abs(1 - h.t / R.focus)); if (lost > 0) { vec3 wood = vec3(1.3, 1.0, .72) * lum(c) * (.4 + 1.2 * n3(vec3(v * vec2(20, 90), 1.))) * mix(.15, 1., smoothstep(.7, -.8, v.x / length(v))) * smoothstep(.6, 1., length(v) / rim); c = mix(c, wood, lost); }
  if (open > 0) { vec3 in_ = vec3(0); if (b < .7) { vec3 O = R.pos + d * b; RoomHit g = roomTrace(O, d, .008 / d.x, 30., 3u); in_ = g.type == GLASS || g.type == THIN ? through(g, O, d, pa) : look(g, O + d * g.t, d, b + g.t, pa); if (open > .5) { depth = (b + g.t) / l; id = aaId(1u + (g.num & 127u), g.n); } } c = mix(c, in_, open); }
  return c + bulb + (pc.back < 0 ? vec3(0) : haze(d, h.t));
}
#include "aa.glsl"
