// The dark room (src/city/room.h): what all its shaders share. Everything in the room's metres.
#ifndef FRONT
#include "bindless.glsl"
#endif
layout(buffer_reference, scalar, buffer_reference_align = 2) buffer PH { float16_t v[]; };
struct RoomParams {
  vec3 pos, fwd, right, up; float tx, ty; int w, h, frame, tlas; PU3 idx; PU nrm; PV2 uv; PU id; PH move; PV3 glow, lamp; uint clear;      // clear: from this triangle on they are glass and liquid
  vec3 hole; float radius; vec3 pf, pr, pu; float ptx, pty; vec3 wf, wr, wu; float wtx, wty; int pic, bright, noise;      // the camera in the hole and its picture of the city, for the walls and for the air (room_take.comp); w: the widest one, which says where light comes from at all
  vec3 a, q1, q2; float base, al0, al1, be0, be1; int polar[6], gone[6], veil;      // planes through this camera and the hole: see beam()
  int tex[96]; float gain, air, bounce, blaze, exposure, open, focus, halo, zoom; vec3 place, ex, ez, bulb;      // open, focus: this camera's lens (metres), for the hole; tex: colour and slope of PLASTER, FLOOR, PAINTED, BEAM, COAT, then the scanned things, in the order of room.cpp; place, ex, ez: the hole and the room's x and z in the city; bulb: the lamp outside; halo: how much light the dust close to the hole throws back on the shutter; zoom: how far the camera is from the hole, as a share of how far it was when the shutter opened
  int house[16]; vec3 lane[4];                                 // outside (room_front.glsl): colour and slope of what the house is made of; the street lamps
};
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer RoomBuf { RoomParams p; };
RoomParams R; vec2 pinhole = vec2(0); bool shaded = false, noGlass = false;       // through which point of the opening (up, right; metres) this ray's light comes, so that shadows are as soft as the opening is wide; does something stand in the way of it; noGlass: glass doesn't count for that (it costs as much as everything else)
const uint PLASTER = 0, FLOOR = 1, PAINTED = 2, BEAM = 3, COAT = 4, WALNUT = 5, GLASS = 6, CHINA = 8, METAL = 9, DARK = 10, LINEN = 11, STORE = 12, DRIED = 13, SCAN = 14, THIN = 15;
const uint BRASS = 1u << 18, SHELF = 1u << 20, CORD = 0u, PEPPER = 1u, APPLE = 2u, GARLIC = 3u, LEAF = 4u, ONION = 5u;      // numbers: METAL that is brass; WALNUT that is the storeroom's shelf; DRIED: what hangs on the wall, number >> 20 says what
const int TX = 16, TY = 9, TILES = TX * TY, RING = 64, WAYS = 48, STRIDE = WAYS + 4; const float MOVE = 4096;      // the picture in tiles; lamp: the light of each, then what comes back round the hole (rim), then the tiles mixed in WAYS ways
// move: per corner of the mesh how much light of each mixture gets there over the walls, times MOVE, then the mean direction it comes from

// ---- the city's picture
vec3 smoothPic(vec2 uv, float l) {                             // cubic B-spline from four bilinear taps: no texel shows where a small part of the picture fills the screen
  vec2 S = vec2(textureSize(T2[R.pic], int(l))), x = uv * S - .5, f = fract(x), i = x - f; vec2 w0 = (1 - f) * (1 - f) * (1 - f) / 6, w1 = (4 - 6 * f * f + 3 * f * f * f) / 6, w3 = f * f * f / 6, w2 = 1 - w0 - w1 - w3, a = w0 + w1, b = w2 + w3, p = (i - .5 + w1 / a) / S, q = (i + 1.5 + w3 / b) / S;
  return (tex2l(R.pic, CLAMP, p, l).rgb * a.x + tex2l(R.pic, CLAMP, vec2(q.x, p.y), l).rgb * b.x) * a.y + (tex2l(R.pic, CLAMP, vec2(p.x, q.y), l).rgb * a.x + tex2l(R.pic, CLAMP, q, l).rgb * b.x) * b.y;
}
vec2 wideUv(vec3 c) { return vec2(dot(c, R.wr) / R.wtx, -dot(c, R.wu) / R.wty) / dot(c, R.wf) * .5 + .5; }
vec2 picUv(vec3 c, out float l, float wide) { float z = max(dot(c, R.pf), .02); l = clamp(log2(max(wide * float(R.h) / (2 * R.pty) / sq(z), 1.)), 0., 7.); return clamp(vec2(dot(c, R.pr) / R.ptx, -dot(c, R.pu) / R.pty) / z * .5 + .5, .002, .998); }      // beyond the picture its edge goes on
vec3 view(vec3 c, float wide) { float l; vec2 u = picUv(c, l, wide); float f = floor(l); vec3 a = smoothPic(u, f); return l > f ? mix(a, smoothPic(u, f + 1), l - f) : a; }      // the city as the hole sees it in direction c (from inside to outside), averaged over an angle of 'wide'
// The same as light for the room: what stands outside the widest picture gives none. Fine: for surfaces; else for the air
vec3 city(vec3 c, float wide, bool fine) {
  if (dot(c, R.wf) < .02) return vec3(0); vec2 e = wideUv(c); e = min(e, 1 - e); float in_ = smoothstep(0., .05, min(e.x, e.y)), l; if (in_ <= 0) return vec3(0); if (fine) return (.8 * view(c, wide) + .2 * view(c, wide * 2.7)) * in_;      // the plaster spreads it a little
  vec2 u = picUv(c, l, wide); return tex2l(R.bright, CLAMP, u, max(l - 1, 0.)).rgb * in_;
}

// ---- rays. Mask 1: the room, 2: glass and liquids in it, 4: the house from outside
struct Hit { float t, bend; bool some, enter; vec3 n, ng, gu, gv, glow, from; vec2 uv; uint type, num; };      // gu, gv: how u and v grow per metre; glow: light that has come over the walls, from: its mean direction; enter: the ray meets the outside of a thing; bend: how sharply the surface is rounded there, 1 / metres, more than 0 on an edge
Hit trace(vec3 o, vec3 d, float t0, float t1, uint mask) {
  Hit h; h.t = t1; h.bend = 0; h.some = h.enter = false; h.n = h.ng = -d; h.gu = h.gv = h.glow = h.from = vec3(0); h.uv = vec2(0); h.type = DARK; h.num = 0u; rayQueryEXT q; rayQueryInitializeEXT(q, AS[R.tlas], gl_RayFlagsOpaqueEXT, mask, o, t0, d, t1); rayQueryProceedEXT(q); if (rayQueryGetIntersectionTypeEXT(q, true) == gl_RayQueryCommittedIntersectionNoneEXT) return h;
  h.some = true; h.t = rayQueryGetIntersectionTEXT(q, true); uint k = rayQueryGetIntersectionPrimitiveIndexEXT(q, true) + rayQueryGetIntersectionInstanceCustomIndexEXT(q, true), id = R.id.v[k]; uvec3 i = R.idx.v[k]; vec2 b = rayQueryGetIntersectionBarycentricsEXT(q, true); vec3 w = vec3(1 - b.x - b.y, b), v[3]; rayQueryGetIntersectionTriangleVertexPositionsEXT(q, true, v);
  vec3 e1 = v[1] - v[0], e2 = v[2] - v[0], n = cross(e1, e2), m[3] = vec3[3](unpackN(R.nrm.v[i.x]), unpackN(R.nrm.v[i.y]), unpackN(R.nrm.v[i.z])); float n2 = max(dot(n, n), 1e-20); h.ng = n / sqrt(n2); h.n = normalize(m[0] * w.x + m[1] * w.y + m[2] * w.z); h.enter = dot(h.ng, d) < 0; if (!h.enter) h.ng = -h.ng; if (dot(h.n, h.ng) < 0) h.n = -h.n; h.type = id & 15u; h.num = id >> 4;
#ifndef BAKE
  vec3 e3 = e2 - e1; h.bend = max(dot(m[1] - m[0], e1) / max(dot(e1, e1), 1e-9), max(dot(m[2] - m[0], e2) / max(dot(e2, e2), 1e-9), dot(m[2] - m[1], e3) / max(dot(e3, e3), 1e-9)));
  vec2 u0 = R.uv.v[i.x], u1 = R.uv.v[i.y] - u0, u2 = R.uv.v[i.z] - u0; h.uv = u0 + u1 * b.x + u2 * b.y; vec3 g1 = cross(e2, n) / n2, g2 = cross(n, e1) / n2; h.gu = g1 * u1.x + g2 * u2.x; h.gv = g1 * u1.y + g2 * u2.y;
  if (mask < 4u) for (int j = 0; j < 3; j++) { h.glow += w[j] * R.glow.v[i[j]]; uint m = i[j] * STRIDE + WAYS; h.from += w[j] * vec3(R.move.v[m], R.move.v[m + 1], R.move.v[m + 2]); }
#endif
  return h;
}
// The jars. A GLASS number says after 6 bits of chance what is behind that surface
uint filled(uint num) { return num >> 6 & 7u; }
const vec4 LIQUIDS[8] = vec4[8](vec4(0, 0, 0, 1.52), vec4(2.2, 1.3, 6, 1.34), vec4(9, 130, 100, 1.38), vec4(1.5, 6, 24, 1.38), vec4(5, 24, 105, 1.49), vec4(6.8, 8.2, 38, 1.47), vec4(55, 150, 300, 1.48), vec4(6, 70, 24, 1.35));      // what is swallowed per metre, and how much it bends: glass, brine, syrup of sour cherries, light syrup, honey, olive oil, molasses, brine with beetroot
// What a ray to the hole meets: nothing gets through wood; glass leaves dark edges, a liquid its colour
vec3 shadow(vec3 o, vec3 d, float t) {
  rayQueryEXT q; rayQueryInitializeEXT(q, AS[R.tlas], gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsOpaqueEXT, 1, o, 0, d, t); rayQueryProceedEXT(q); if (rayQueryGetIntersectionTypeEXT(q, true) != gl_RayQueryCommittedIntersectionNoneEXT) return vec3(0); if (noGlass) return vec3(1);
  vec3 way = vec3(0); float c = 1; rayQueryEXT g; rayQueryInitializeEXT(g, AS[R.tlas], gl_RayFlagsNoOpaqueEXT, 2, o, 0, d, t);
  while (rayQueryProceedEXT(g)) { uint k = rayQueryGetIntersectionPrimitiveIndexEXT(g, false) + R.clear; vec3 v[3]; rayQueryGetIntersectionTriangleVertexPositionsEXT(g, false, v); float a = dot(normalize(cross(v[1] - v[0], v[2] - v[0])), d); if ((R.id.v[k] & 15u) == THIN) c *= .72 + .24 * smoothstep(0., .8, abs(a)); else { way += LIQUIDS[filled(R.id.v[k] >> 4)].rgb * (rayQueryGetIntersectionTEXT(g, false) * sign(a)); c *= .97 * smoothstep(.05, .45, abs(a)); } }      // the bulb's thin glass: the opening is wider than its dark rim
  return c * exp(-max(way, vec3(0)));
}

// ---- surfaces: scans
float n3(vec3 p) { return tex3l(R.noise, REPEAT, p, 0).x; }
struct Mat { vec3 alb, n; float rough; vec3 f0, thru; };           // f0: what it mirrors when one looks straight at it; thru: how much light comes through from behind, for thin skins
const float SLOPE = 1.5;                                        // greatest slope in the maps
vec3 unitOr0(vec3 v) { float l = length(v); return l > 1e-6 ? v / l : vec3(0); }
// What strings.py makes: cord, dried red peppers, garlic, apples, onions
void dried(Hit h, vec3 X, float r, inout Mat m) {
  uint k = h.num >> 20; float a = n3(vec3(h.uv * vec2(1.6, .9), r * 5)), b = n3(vec3(h.uv * vec2(7, 3), r * 9 + .5));
  if (k == CORD) { m.alb = vec3(.46, .37, .25) * (.75 + .5 * hash1(uint(h.uv.y * 700.))); m.rough = .9; }
  else if (k == PEPPER) { m.alb = mix(vec3(.44, .052, .020), vec3(.20, .022, .012), sat(1.3 * a - .2 + .6 * step(r, .3))) * (.7 + .6 * b); m.thru = vec3(.16, .014, .003) * (.5 + b); m.rough = .38 + .2 * b; }
  else if (k == APPLE) { float s = n3(vec3(sin(h.uv.x * TAU) * 6, cos(h.uv.x * TAU) * 6, h.uv.y * 1.4 + 9 * r)), side = .5 + .5 * sin(h.uv.x * TAU + 40 * r); m.alb = mix(vec3(.50, .40, .10), vec3(.40, .030, .022), smoothstep(.25, .62, .55 * s + .45 * side - .25 * smoothstep(.16, .02, h.uv.y) + .10)); m.alb *= .8 + .4 * a; m.rough = .28; }
  else if (k == ONION) { float s = n3(vec3(sin(h.uv.x * TAU) * 9, cos(h.uv.x * TAU) * 9, h.uv.y * .8 + 9 * r)); m.alb = mix(vec3(.56, .30, .11), vec3(.36, .13, .05), s) * (.75 + .5 * r); m.alb = mix(m.alb, vec3(.50, .40, .26), smoothstep(.10, .03, h.uv.y)); m.rough = .36; }
  else if (k == GARLIC) { m.alb = mix(vec3(.66, .61, .54), vec3(.40, .27, .29), smoothstep(.50, .72, n3(vec3(h.uv.x * 11, h.uv.y * .8, r)) * .8 + .2 * b)); m.thru = vec3(.02); m.rough = .55; }
  else { m.alb = mix(vec3(.105, .125, .050), vec3(.17, .145, .065), a) * (.75 + .5 * r); m.thru = vec3(.035, .045, .010); m.rough = .55; }
}
// What is in the jars and what closes them, in the order of jars.py: colour and roughness
const vec4 STORES[33] = vec4[33](vec4(.150, .165, .042, .35), vec4(.320, .320, .095, .35), vec4(.260, .036, .020, .3), vec4(.130, .011, .013, .25), vec4(.520, .185, .030, .35), vec4(.030, .020, .022, .22), vec4(.230, .220, .060, .3), vec4(.440, .420, .290, .45),
  vec4(.400, .145, .034, .4), vec4(.640, .480, .280, .6), vec4(.740, .690, .570, .45), vec4(.560, .190, .060, .7), vec4(.470, .300, .130, .8), vec4(.270, .034, .014, .4), vec4(.120, .125, .040, .5), vec4(.620, .420, .150, .5),
  vec4(.420, .120, .030, .35), vec4(.600, .530, .370, .7), vec4(.420, .035, .140, .4), vec4(.560, .400, .170, .25), vec4(.680, .670, .640, .3), vec4(.330, .018, .014, .24), vec4(.520, .520, .510, .3), vec4(.660, .640, .600, .35),
  vec4(.480, .120, .040, .6), vec4(.680, .660, .610, .9), vec4(.700, .660, .540, .8), vec4(.420, .270, .150, .8), vec4(.400, .290, .160, .9), vec4(.300, .300, .310, .35), vec4(.340, .160, .060, .35), vec4(.480, .050, .110, .4), vec4(.100, .090, .012, .3));
const uint CUCUMBER = 0, LENTIL = 11, PASTE = 13, COMB = 15, TAPE = 17, GOLD = 19, ENAMEL = 20, TIN = 22, CHECK = 23, CLOTH = 25, PAPER = 26, STEEL = 29, OILY = 32;
float stripes(float x, float p, float w) { return mix(.5, smoothstep(.25 * p + .5 * w, .25 * p - .5 * w, abs(fract(x / p) - .5) * p), smoothstep(p, .4 * p, w)); }      // as wide as the gaps between them
void store(Hit h, vec3 X, vec3 d, float r, float w, inout Mat m) {
  uint k = h.num >> 6 & 63u; vec4 s = STORES[k]; float a = n3(X * 23 + 7 * r), b = n3(X * 110 + 3 * r), near = smoothstep(.005, .001, w); m.alb = s.rgb; m.rough = s.a;
  if (k == OILY) m.alb = mix(m.alb, vec3(.36, .33, .03), pow(1 - abs(dot(h.n, d)), 3.)); else if (k < GOLD && k != TAPE || k > STEEL) { bool dry = k > 8u && k < PASTE; m.alb *= dry ? .84 + .32 * r : (.72 + .56 * r) * (.62 + .76 * a) * (1 + .5 * near * (b - .5)); m.n = normalize(h.n + (vec3(b, n3(X.yzx * 110), n3(X.zxy * 110)) - .5) * (k == LENTIL || k == LENTIL + 1u ? 1.6 : .5) * near); }
  if (k == CUCUMBER) m.alb = mix(m.alb, vec3(.30, .30, .11), .7 * stripes(h.uv.x, .2, .05) * smoothstep(.35, .7, a)); else if (k == LENTIL || k == LENTIL + 1u) m.alb *= .6 + .8 * n3(X * 260); else if (k == PASTE) m.alb *= (.7 + .6 * n3(X * vec3(14, 60, 14) + 5 * r)) * (1 - .5 * smoothstep(.72, .80, n3(X * 190)));
  else if (k == CHECK || k == CLOTH) { vec2 q = k == CLOTH ? h.uv : h.ng.y > .6 ? X.xz : vec2(h.uv.x, X.y); float p = k == CLOTH ? .011 : .013, u = .5 * (stripes(q.x + r, p, w) + stripes(q.y, p, w)); m.alb = mix(m.alb, r < .6 ? vec3(.42, .025, .025) : vec3(.045, .085, .25), u); }
  else if (k == ENAMEL && r > .4) { float q = length(h.uv), ink = smoothstep(.0008 + w, .0008 - w, abs(q - .0275)) + step(q, .016) * smoothstep(.42, .55, n3(vec3(h.uv * 45, r))); m.alb = mix(m.alb, r < .7 ? vec3(.30, .05, .04) : vec3(.05, .15, .09), .75 * min(ink, 1.) * smoothstep(.25, .5, a)); }      // a lid that came with something bought, its print half rubbed off
  else if (k == PAPER || k == TAPE) { float y = k == TAPE ? h.uv.y * 1.9 - .45 : h.uv.y * 3.2 - .55, l = floor(y), x = h.uv.x * 34, v = (fract(y) - .45) * 7.5, ink = .5 * sin(x + 3 * sin(x * .43 + 9 * r + l)) + .4 * sin(x * 2.3 + 5 * r + 2 * l); m.alb *= .9 + .2 * a; if (l >= 0 && l < (k == TAPE ? 1 : 2) && h.uv.x > .12 + .08 * l && h.uv.x < .84 - .22 * l) m.alb = mix(m.alb, vec3(.05, .06, .13), .75 * smoothstep(.75, .25, abs(v - ink))); }
}
const vec3 QUILT[6] = vec3[6](vec3(1), vec3(1.09, 1.17, 1.32), vec3(.86, .47, .52), vec3(.50, .72, 1.10), vec3(1.09, 1.17, 1.32), vec3(1.20, 1.29, 1.42));      // LINEN's number >> 20: the curtain; cotton, white; faded rose; pale blue; white with small flowers; flour. All on the curtain's weave
Mat material(Hit h, vec3 X, vec3 d, float fp) {
  Mat m; m.n = h.n; m.rough = .6; m.alb = vec3(.03); m.f0 = vec3(.04); m.thru = vec3(0); int k; vec2 uv; vec3 gu = vec3(0), gv = vec3(0); float r = hash1(h.num * 7u + 1u);
  if (h.type == PLASTER) {                                      // one large map without repeats: as it is on the picture's wall, mirrored and shifted on the others
    k = 0; bool side = abs(h.ng.z) > .5; float s = side ? X.z < 0 ? 1.02 - X.x / 6.4 : .10 + X.x / 6.4 : X.x > 2 ? (X.z + 2.9) / 6.4 : 1 - (X.z + 2.9) / 6.4; uv = vec2(s, X.y / 3.12); gu = (side ? vec3(1, 0, 0) : vec3(0, 0, 1)) * ((side ? X.z > 0 : X.x > 2) ? 1 : -1) / 6.4; gv = vec3(0, 1 / 3.12, 0); if (abs(h.ng.y) > .7) { uv = vec2((X.z + 2.9) / 6.4, X.x / 4.7); gu = vec3(0, 0, 1 / 6.4); gv = vec3(1 / 4.7, 0, 0); } }
  else if (h.type == FLOOR || h.type == PAINTED || h.type == BEAM) {      // every board takes one of eight planks, from anywhere along it, one way up or the other
    k = int(h.type); uint c = pcg(h.num); float f = (c & 8u) != 0u ? 1 : -1, l = h.type == PAINTED ? 1.5 : 2.; float x = h.uv.x, m = x < 0 || x > 1 ? -1 : 1; x = x < 0 ? -x : x > 1 ? 2 - x : x; uv = vec2(((c & 7u) + clamp(f > 0 ? x : 1 - x, .015, .985)) / 8, h.uv.y / l + r); gu = h.gu * f * m / 8; gv = h.gv / l; }
  else if (h.type == COAT || h.type == WALNUT) { k = h.type == COAT ? 4 : (h.num & SHELF) != 0u ? 5 : 10; uint c = pcg(h.num); uv = vec2(((c & 7u) + clamp(abs(h.uv.x), .015, .985)) / 8, h.uv.y / 2 + r); gu = h.gu / 8; gv = h.gv / 2; }
  else if (h.type == SCAN) { k = 5 + int(h.num & 63u); uv = h.uv; gu = h.gu; gv = h.gv; }
  else if (h.type == LINEN) { k = 11; uv = h.uv / .5 + r; gu = h.gu / .5; gv = h.gv / .5; }
  else { if (h.type == STORE) store(h, X, d, r, max(fp / max(abs(dot(h.ng, d)), .1), 1e-4), m); else if (h.type == DRIED) dried(h, X, r, m); else if (h.type == CHINA) { m.alb = vec3(.62, .60, .56); m.rough = .12; } else if (h.type == METAL) { bool brass = (h.num & BRASS) != 0u; m.alb = brass ? vec3(.03, .02, .008) : vec3(.05, .036, .022); m.f0 = brass ? vec3(.80, .58, .29) : vec3(.10); m.rough = brass ? .28 : .45; } return m; }
  vec3 s = normalize(cross(h.ng, d) + 1e-5), t = cross(s, h.ng); float g = max(abs(dot(h.ng, d)), .04); s *= fp; t *= fp / g; vec2 dx = vec2(dot(gu, s), dot(gv, s)), dy = vec2(dot(gu, t), dot(gv, t));      // the pixel's ellipse on the surface
  int smp = h.type == PLASTER ? ANISO_CLAMP : ANISO; vec4 a = tex2g(R.tex[k * 2], smp, uv, dx, dy); vec2 sl = (tex2g(R.tex[k * 2 + 1], smp, uv, dx, dy).rg * 2 - 1) * SLOPE; if (h.type == PLASTER) sl *= 1.7; m.alb = a.rgb; m.rough = a.a; m.n = normalize(h.n - unitOr0(gu) * sl.x - unitOr0(gv) * sl.y);
  if (h.type == PAINTED && X.x > 0 && X.x < .02) { vec2 q = X.yz - R.hole.yz; float l = length(q), k = smoothstep(.16, .02, l) * smoothstep(.002, .0006, fp / g); if (k > 0) m.n = normalize(m.n + k * vec3(0, .12 * (n3(vec3(q.y * 300, q.x * 60, 2.)) - .5), .6 * (.65 * n3(vec3(q.y * 800, q.x * 22, 4.)) + .35 * n3(vec3(q.y * 2600, q.x * 70, 6.)) - .5))); }      // the light that grazes the board from the hole shows its grain and the brush's marks
  if (h.type == LINEN) { uint q = h.num >> 20; m.alb *= QUILT[q]; if (q == 0u) m.thru = .22 * m.alb * m.alb;
    if (q == 4u) { vec2 c = h.uv / .040, i = floor(c), o = fract(c) - .5 - .3 * (vec2(hash1(uint(i.x + 91 * i.y) + 7u), hash1(uint(i.x + 91 * i.y) + 77u)) - .5); float w = max(fp / g / .040, .02), l = length(o); m.alb = mix(m.alb, vec3(.56, .20, .23), .75 * smoothstep(w, -w, l - .17 - .05 * cos(5 * atan(o.y, o.x)))); m.alb = mix(m.alb, vec3(.24, .33, .16), .6 * smoothstep(w, -w, length(o - vec2(.24, -.16)) - .07)); } }
  if (h.type == FLOOR) { m.alb *= .84 + .32 * r; float path = smoothstep(.42, .72, n3(vec3(X.xz * vec2(1.3, .8), 5.))); m.rough *= 1 - .35 * path; m.alb *= 1 - .10 * path; } if (h.type == PAINTED || h.type == COAT) m.alb *= .975 + .05 * r;
  return m;
}

// ---- light on a surface: from the hole, and from the lit walls (room_bake.comp, room_glow.comp)
vec3 holeLight(vec3 X, vec3 ng, float wide, out vec3 w) {      // w: where the hole is; how much arrives on a surface that faces it
  shaded = false; w = R.hole - X; float r2 = dot(w, w), r = sqrt(r2), ch; w /= r; ch = -w.x; if (ch < .02 || dot(ng, w) <= 0) return vec3(0);
  vec3 e = city(w, max(2 * R.radius * ch / r, wide), true); if (lum(e) * R.exposure < 1e-6) return vec3(0); vec3 v = w * r + vec3(0, pinhole), s = shadow(X + ng * 1e-3, normalize(v), length(v) * (1 - .045 / max(X.x, .05))); shaded = s == vec3(0); return e * s * (R.gain * ch / r2);
}
// The same in two steps, for a jar: how much would arrive if nothing stood in the way, whatever the surface looks at; and does it (0 or 1)
vec3 holeOpen(vec3 X, out vec3 w) { w = R.hole - X; float r2 = dot(w, w), r = sqrt(r2), ch; w /= r; ch = -w.x; return ch < .02 ? vec3(0) : city(w, 2 * R.radius * ch / r, true) * (R.gain * ch / r2); }
float reached(vec3 X, vec3 ng) { vec3 v = R.hole + vec3(0, pinhole) - X; return dot(ng, v) <= 0 ? 0. : shadow(X + ng * 1e-3, normalize(v), length(v) * (1 - .045 / max(X.x, .05))).r; }
// Light that gets through a thin skin or a cloth: on its far side, or through the fold before it. What stands within a hand's breadth is this thing itself and doesn't count as shadow: what it swallows is in Mat::thru
vec3 behind(vec3 X, vec3 ng) { vec3 w = R.hole - X; float r2 = dot(w, w), r = sqrt(r2), ch; w /= r; ch = -w.x; if (ch < .02 || !shaded && dot(ng, w) > 0) return vec3(0); vec3 e = city(w, 2 * R.radius * ch / r, true); return lum(e) * R.exposure < 1e-6 ? vec3(0) : e * shadow(X + w * .10, w, r - .15) * (R.gain * ch / r2 * abs(dot(ng, w))); }
// The dust in the beam close to the hole lights the wood round it, from the side: a line of light that starts at the hole gives 1 / distance. Per angle round the hole: room_lamp.comp
vec3 rim(vec3 X, vec3 n) { vec2 q = X.yz - R.hole.yz; float r = length(q); if (X.x > .17 || r > 2.6) return vec3(0); float f = fract(atan(q.y, q.x) / TAU + 1) * RING - .5; int i = int(floor(f)); vec3 w = normalize(vec3(.35, -q / max(r, 1e-4))); return mix(R.lamp.v[TILES + (i + RING) % RING], R.lamp.v[TILES + (i + 1) % RING], f - i) * (max(dot(n, w), 0.) / max(r, .008) * smoothstep(2.6, 1.4, r)); }
vec3 indirect(Hit h, vec3 n) { float l = length(h.from); if (l < 1e-6) return h.glow; vec3 f = h.from / l; return h.glow * clamp(mix(1., max(dot(n, f), 0.) / max(dot(h.n, f), .15), .8), 0., 2.); }
vec3 radiance(Hit h, vec3 X, vec3 d, float fp, float wide) { Mat m = material(h, X, d, fp); vec3 w, e = holeLight(X, h.ng, wide, w); return m.alb / PI * (e * max(dot(m.n, w), 0.) + indirect(h, m.n) + rim(X, m.n)); }

// ---- the light in the air. The light that the hole lets in grows weaker with the square of the distance, but seen from the camera the way
// grows by the same square for every step of the angle be at the hole: both cancel, and what a ray gathers is a plain integral of the
// city's picture along a line, over be. All rays in one plane through camera and hole (al) share that line. So a map holds its running
// integral for every plane, and the glow of a ray is a difference of two entries: sharp however thin the sheet of light is.
vec2 lineAt(float al, float be) { return vec2((al - R.al0) / (R.al1 - R.al0), (be - R.be0) / (R.be1 - R.be0)); }
vec4 lineF(float l, float al, float be) { vec2 u = lineAt(al, be); int i = int(l); return mix(tex2l(R.polar[i], EQUIRECT, u, 0), tex2l(R.polar[min(i + 1, 5)], EQUIRECT, u, 0), l - i); }      // levels are halved in al only; a: the integral of luminance times be, for where in a step the light is
// Shadows in the air: a second map holds the same integral for the light that something on its way stops, near things (at about VEIL.x) and
// farther ones (VEIL.y) apart. That light is missing where the ray is farther from the hole than the thing: within a or beyond b
const vec2 VEIL = vec2(2.35, 3.85);
float stopped(float l, float al, float x, float y, vec2 a, vec2 b) {
  int g = R.gone[int(l + .5)]; float s = 0; for (int k = 0; k < 2; k++) { if (x < a[k]) s += tex2l(g, EQUIRECT, lineAt(al, min(y, a[k])), 0)[k] - tex2l(g, EQUIRECT, lineAt(al, x), 0)[k]; if (y > b[k]) s += tex2l(g, EQUIRECT, lineAt(al, y), 0)[k] - tex2l(g, EQUIRECT, lineAt(al, max(x, b[k])), 0)[k]; } return s;
}
float hg(float c, float g) { return (1 - g * g) / (4 * PI * pow(max(1 + g * g - 2 * g * c, 1e-4), 1.5)); }
float dustPhase(float c) { return .4 * hg(c, .75) + .6 * hg(c, .1); }
float smoke(vec3 X) { return (.30 + 1.7 * smoothstep(.32, .74, n3(X * .29 + .4))) * (.45 + 1.1 * n3(X * 1.3 + .12 * n3(X * .7))); }      // the dust hangs in veils
vec3 beam(vec3 o, vec3 d, float t, float px) {
  float cg = -dot(d, R.a); vec3 q = d + R.a * cg; float sg = length(q); if (sg < 1e-6) return vec3(0); q /= sg; float ga = atan(sg, cg), al = atan(dot(q, R.q2), dot(q, R.q1)); vec3 v = o + d * t - R.hole; float b1 = min(atan(dot(v, q), dot(v, R.a)), R.be1), b0 = R.be0;
  if (b1 <= b0 || al < R.al0 || al > R.al1) return vec3(0); const int N = 12; float da = (R.al1 - R.al0) / 2048., off = R.base * sg; vec3 sum = vec3(0); vec2 as = asin(min(off / VEIL, 1.)), near = as - ga, past = PI - as - ga;
  for (int i = 0; i < N; i++) {
    float x = mix(b0, b1, float(i) / N), y = mix(b0, b1, float(i + 1) / N), m = .5 * (x + y), s = sin(m + ga), dist = off / s, blur = 2 * R.radius / dist / max(sin(m), .02), l = clamp(log2(max(blur, px / sg) / da), 0., 4.99);
    vec4 f = lineF(l, al, y) - lineF(l, al, x); float L = lum(f.rgb); if (L < 1e-12) continue; f.rgb *= sat(1 - stopped(l, al, x, y, near, past) / L); m = clamp(f.a / L, x, y); vec3 X = o + d * (R.base * sin(m) / sin(m + ga)); sum += f.rgb * (dustPhase(cos(m + ga)) * smoke(X)); }
  return sum * (R.gain * R.air / max(off, R.radius) * smoothstep(.55, 1.25, off / R.radius));      // the hole itself stays clear
}
