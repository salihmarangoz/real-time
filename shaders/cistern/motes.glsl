// Light made of points. The hall's air is full of the finest dust; where light on its way passes, every mote lights up. Nothing is
// stored: the hall is cut into blocks and those into cells, and where a mote is, how big and how bright, comes out of its number. Matter
// hangs still, so every mote stays where it is, and one sees the light move through them.
#extension GL_KHR_shader_subgroup_ballot : require
#extension GL_KHR_shader_subgroup_arithmetic : require
#include "scene.glsl"
struct Mote { vec2 c; uint move, size, rg, bs; float z; uint seed; };                     // on the picture, in pixels; move: its streak while the shutter is open; size: radius, share of the lens in it; bs: blue, and who asks whether something stands before it: 0 nobody, 1 every pixel of its disc, 2 the same for an image in the water; z: depth
layout(buffer_reference, scalar, buffer_reference_align = 16) buffer MoteBuf { uint vertices, instances, first, base; Mote m[]; };        // starts with the arguments of the draw: three vertices to a mote
layout(buffer_reference, scalar, buffer_reference_align = 16) buffer ListBuf { uint x, y, z, count; uvec4 i[]; };                    // starts with the arguments of the dispatch: rows of ROW groups
const uint ROW = 256;
layout(push_constant, scalar) uniform PC {                                                // matches Motes::Push
  ParamBuf b; MoteBuf motes; ListBuf blocks, chunks; vec3 pos0, fwd0, right0, up0;        // blocks: number, image in the water << 31. chunks: cell in block (64: the whole block), block << 7, image << 31. Then how many motes, the first << 11, rest << 23, and which drips shine on it. pos0 ...: the camera when the shutter opened
  int depth, deep, deepW, open, drift, crowd, pulse, crest, disc; float lens, focus, many, gain, tail, see, grain, most, reach, near; uint cap, capList; float web; int sum, picture; float blaze, rich;
  // deep: farthest depth in ever bigger squares, deepW: the same for images in the water; open: the same for the lamp's shadows; pulse, crest: motes_pulse.comp
} A;
const float FINE = 4, COARSE = 256;                       // motes_sum.comp: where the fixed-point scales end, in units of what the film takes for white
#ifdef AIR
#include "shade.glsl"
const float TILE = 7.3, VEIL = 2.4;                       // as in Motes::load; A.web times as big
const float PITCH = 4.92832, BLOCK = PITCH / 4, CELL = BLOCK / 4; const ivec3 BLOCKS = ivec3(116, 9, 52);
#ifdef LASER
const vec3 CORNER = vec3(-58, -3, -26) * BLOCK;          // there the hall is 3 m lower, and silt hangs in the water too
#else
const vec3 CORNER = vec3(-58, 0, -26) * BLOCK;
#endif
 const uint CHUNK = 1024;
const float POWER = .6, BEST = 60;                        // sizes: a share u of the motes is worth more than u^-POWER; many faint ones, a few that blaze
vec3 cornerOf(uint block) { return CORNER + vec3(block % BLOCKS.x, block / BLOCKS.x % BLOCKS.y, block / (BLOCKS.x * BLOCKS.y)) * BLOCK; }
vec3 cellOf(uint c) { return vec3(c & 3u, c >> 2 & 3u, c >> 4) * CELL; }
float mist(vec3 x) { return .35 + 2.6 * tex3l(P.noise, REPEAT, x * vec3(.045, .07, .045), 0).x * tex3l(P.noise, REPEAT, x * .17, 0).y + .8 * exp(-max(x.y, 0.) * .9); }          // the air's density, as in fog()
float angular(float c, float R, float r0, float r1) { return cos(max(acos(clamp(c, -1., 1.)) - R / max(r0, R) - R / max(r1, R), 0.)); }
const mat3 TURN = mat3(.896052, 0, .443948, .135435, .952334, -.273356, -.422787, .305059, .853341);          // the field stands askew in the hall, so its pattern never comes twice in a row of arches
vec4 drift(vec3 q) { vec4 d = tex3l(A.drift, REPEAT, TURN * q / (TILE * A.web), 0); return vec4(q + VEIL * A.web * (d.xyz * TURN), d.w); }          // where a mote has been carried, and how close its neighbours are: motes_drift.comp
// Two sets of motes: a fine one, told by cells, for what is near, and a coarse one, told by blocks, where so few are drawn that a 64th of them is enough. In both a box holds as many
const float FEW = 1. / 64; float perBox() { return A.many * CELL * CELL * CELL; }
float worth(float u) { return mix(1., min(pow(u, -POWER) * (1 - POWER), BEST), A.blaze); }                   // 1 on average; blaze 0: all are equal
float phase(float c) { const float g = .72; return (.45 + .55 * (1 - g * g) / pow(1 + g * g - 2 * g * c, 1.5)) / (4 * PI); }        // c: cosine between the way the light goes and the way to the eye; dust throws most of it forwards
const float KINDS[4] = float[4](.7, .9, 1.1, 1.4), DARK = 2.5 * 1.4;                      // some motes go dark sooner than others: at DARK * tail the last
float rest = 1;                                           // see mostLight
float fade(float x) { x = sat(1 - max(x, 0.) * .4); return x * x * sqrt(x); }               // much like exp(-x), but it ends: at 2.5
float focal() { return .5 * P.h / P.ty; }                 // pixels per unit of tangent
float spread(float R, float lens, float move) { return PI * R * R * max(1., move / mix(1.77 * R, 2 * R, smoothstep(2.5, 5., lens / UNIT))); }          // how many pixels a point is spread over, at its brightest: motes.frag
const float WET = 2.2; float circle(float z, bool image) { return sqrt(sq(A.lens * focal() * (1 / z - 1 / A.focus)) + (image ? sq(WET * UNIT) : 0.)); }              // radius of what the lens makes of a point z metres away, in pixels; the finest ripples, too small to follow, blur its image in the water
// can the camera see a ball of air? near: at least so far away
bool inView(vec3 v, float R) { float z = dot(v, P.fwd); return z > -R && abs(dot(v, P.right)) < max(z, 0.) * P.tx + R * sqrt(1 + P.tx * P.tx) && abs(dot(v, P.up)) < max(z, 0.) * P.ty + R * sqrt(1 + P.ty * P.ty); }
// Does something in the hall stand before a ball of air, or before its image in the water (which the ripples move about a little)?
bool hidden(vec3 v, float R, bool image) {
  float z = dot(v, P.fwd), r = R * focal() / (z - R) * 1.1 + (image ? 24. * UNIT : 0.), l = ceil(log2(max(r / 12, 1.))), m = 0; if (z < 2 * R || l > 5) return false; int far = image ? A.deepW : A.deep;
  vec2 c = vec2(dot(v, P.right), -dot(v, P.up)) * focal() / z + .5 * vec2(P.w, P.h), s = 8 * vec2(textureSize(T2[far], 0)); for (int k = 0; k < 16; k++) m = max(m, tex2l(far, NEAREST, clamp((c + r * (vec2(k & 3, k >> 2) / 1.5 - 1)) / s, vec2(0), vec2(.9999)), l).r); return m < z - R;
}
// How much later light reaches the eye by way of the water: shortest and longest way from a ball of air, whose image is l away, to the water
vec2 later(float y, float R, float l) { vec2 h = vec2(max(y - R, 0.), y + R); return vec2(max(l - R, 0.), l + R) * h / (h + P.pos.y) + vec2(-.1, .1); }
float mirror(float y, float R, float l) { return fresnel(max(y - R + P.pos.y, 0.) / (l + R), IOR); }          // and the most that the water throws back of it
// And between it and the lamp? w: from the lamp
bool shaded(vec3 w, float R) {
  float r = length(w), a = R / max(r - R, .01), l = ceil(log2(max(a * 256, 1.))), m = 0; if (l > 5) return false; w /= r; mat3 B = basis(w); for (int k = 0; k < 9; k++) m = max(m, texcl(A.open, NEAREST, w + B[0] * (a * float(k % 3 - 1)) + B[1] * (a * float(k / 3 - 1)), l).r); return r - R > m;
}
#ifdef LASER
// Bars 44-48: flashes in three colours, each with a shadow cube of its own, and pulses on their way: a lamp in the tip of each that shines only backwards (laser.glsl), as far as q.w. Three vectors a lamp: place and how far its light
// has come; colour and shadow cube; a pulse's direction, w > 0. In the water light needs IOR times as long; the ways through the surface are taken as straight
vec4 dripOf(int i) { return P.drips.v[3 * i]; }
vec3 dripTint(float u, vec4 q, int i) { vec3 c = P.drips.v[3 * i + 1].rgb; return mix(c, vec3(lum(c) * 1.15), .6 * exp(-u / .10)); }          // the very front is nearly white
float dripClear(vec3 w, int i) { int c = floatBitsToInt(P.drips.v[3 * i + 1].a); return c < 0 ? 1e9 : texcl(c, NEAREST, w, 0).r; }
float past(int i, vec4 q, vec3 x, float r, float R, float way) { vec4 d = P.drips.v[3 * i + 2]; return d.w <= 0 ? q.w - way - r * mix(1., IOR, sat(max(-min(x.y, q.y), 0.) / max(abs(x.y - q.y), .01))) + R : way > 0 || r - R > q.w || q.y * x.y < -abs(q.y) * R ? -1e9 : dot(q.xyz - x, d.xyz) + R; }
#elif defined(DRIPS)
vec4 dripOf(int i) { return P.drips.v[i]; }
vec3 dripTint(float u, vec4 q, int i) { return dripCol(u); }
float dripClear(vec3 w, int i) { return dripOpen(w); }
float past(int i, vec4 q, vec3 x, float r, float R, float way) { return q.w - way - r + R; }          // how far the front is behind a ball of air of radius R at x, r from the lamp, at most (R < 0: at least), if one sees it by a detour of 'way'
#endif
#ifdef DRIPS
// Lamps in a row that go off as fast as light runs or faster (P.dripRow: its speed over theirs) push one common front before them. Motes answer to that alone: what comes a step after it passes
// unseen, or the air of a wake would be full of shells, one behind the other. lag: how far lamp i's light is behind the first that comes to x, r: from it to x
float lag(int i, vec4 q, vec3 x, float r) {
  if (P.dripRow <= 0) return 0.; float b = P.dripRow, p2 = dot(q.yz - x.yz, q.yz - x.yz), w = sqrt(max(1 - b * b, 1e-6)), near = clamp(floor((x.x + b * sqrt(p2) / w) / PITCH), -14., 13.) * PITCH; vec2 to = vec2(near, near + PITCH) - x.x, f = sqrt(to * to + p2) - b * to;
  return r - b * (q.x - x.x) - min(f.x, f.y);
}
const float STEP0 = .3, STEP1 = 1.6; float first(int i, vec4 q, vec3 x, float r) { return 1 - smoothstep(STEP0, STEP1, lag(i, q, x, r)); }
#endif
// The most light that a mote of a box around c can send to the eye (which lies at -v from it, l away, by a detour of 'way' metres), and which drips it comes from. R: the box's radius; corners: if there are any, they tell how deep it is along the light
// rest: the four strongest drips are enough, if they shine for the others too; so much brighter
vec3 corners[8]; int nCorners = 0;
float mostLight(vec3 c, float R, vec2 way, vec3 v, float l, inout uvec2 drips) {
  float e = 0;
#ifdef DRIPS
  uvec2 from = drips; drips = uvec2(0); float top[4] = float[4](0., 0., 0., 0.); int which[4] = int[4](-1, -1, -1, -1);
  for (int k = 0; k < 2; k++) for (uint m = from[k]; m != 0u; m &= m - 1u) {
    int b = k * 32 + findLSB(m), j = 3; vec4 q = dripOf(b); vec3 w = c - q.xyz; float r = length(w), D = R; if (past(b, q, c, r, R, way.x) < -.02 - .5 * P.motion || lag(b, q, c, r) - 2 * (1 + P.dripRow) * R > STEP1) continue; if (nCorners > 0) { D = 0; for (int i = 0; i < 8; i++) D = max(D, abs(dot(corners[i], w))); D = min(D / max(r, .01) * 1.1 + .01, R); }
    if (past(b, q, c, r, D, way.x) < -.02 - .5 * P.motion) continue; float u = max(past(b, q, c, r, -D, way.y), 0.), s = fade(u / (A.tail * KINDS[3])) * fall(max(r - R, .2)) * phase(angular(-dot(w, v) / (r * l), R, r, l)); if (s < 1e-4) continue;
#ifndef LASER
    if (shaded(w, R)) continue;
#endif
    s *= lum(dripTint(u, q, b)); e += s;
    if (s > top[3]) { for (; j > 0 && s > top[j - 1]; j--) { top[j] = top[j - 1]; which[j] = which[j - 1]; } top[j] = s; which[j] = b; } }
  for (int j = 0; j < 4; j++) if (which[j] >= 0) drips[which[j] >> 5] |= 1u << (which[j] & 31); rest = e > 0 ? min(e / (top[0] + top[1] + top[2] + top[3]), 8.) : 1.;
#else
  float N = float(textureSize(T2[A.crest], 0).x), j = ceil(log2(max((2 * R + way.y - way.x) / A.reach * N, 1.)));
  for (int k = 0; k < 2; k++) { vec3 w = c - vec3(P.L.x, k == 0 ? P.L.y : -P.L.y, P.L.z); float r = length(w), f0 = max(max(r - R, 0.) + way.x, 0.), f1 = r + R + way.y; if (f0 > A.reach || k == 1 && P.L.y < .1) break;
    if (k == 0 && shaded(w, R)) continue; e += max(tex2l(A.crest, NEAREST, vec2(f0 / A.reach, .5), j).r, tex2l(A.crest, NEAREST, vec2(f1 / A.reach, .5), j).r) * (k == 0 ? 1. : fresnel(max(w.y - R, 0.) / r, IOR)) * fall(max(r - R, .2)) * phase(angular(-dot(w, v) / (r * l), R, r, l)); }
#endif
  return e * min(mist(c) * 1.3, 1.9);
}
// Of all motes that near, the share that is drawn: far away no more to a pixel and metre of depth than the grain allows, the less the farther, near by no more discs over one another than about 14 grains to a metre of depth; a third of that in the water
float shareAt(float d, bool image) { return min((image ? .33 : 1.) * min(12 / d, 1.) * A.grain / (A.many * (sq(d * UNIT / focal()) + sq(A.lens * (1 - min(d / A.focus, 1.))) * .22)), 1.); }
float coarse(float share) { return 1 - smoothstep(FEW, 1.7 * FEW, share); }             // which of the two sets they are taken from: 0 the fine one, 1 the coarse one
// And in faint light no more than can be seen: one: how bright a mote is on the picture if all are drawn. The wide soft ones in the water must be many and faint, or they are dots
float shareIn(float most, float one, bool image) { return min(most, one / (image ? .15 * A.see : A.see)); }
float instead(float share) { float s = share * .8; return share >= 1 ? 1. : 1 / ((1 - A.blaze) * s + A.blaze * pow(s, 1 - POWER)); }          // what the drawn ones then are worth more, each
float oneOf(float e, float z, float lens) { return rest * e * A.gain * P.fog / A.many * sq(focal() / z) / (PI * (1.3 * sq(UNIT) + lens * lens)) * P.exposure; }
// A mote at x as the camera sees it, straight or in the water: where on the picture, how it moves there while the shutter is open, how the lens shows it, and what share of its light arrives
struct Spot { vec2 c, move; vec3 toEye; float z, total, delay, lens, r, slim, all, open; bool big, image; };          // slim: how much a streak thins it out; all: by way of water and mist and near the lens; open: how much of it stands before the hall
bool spot(vec3 x, bool image, out Spot s) {
  vec3 X = image ? vec3(x.x, -x.y, x.z) : x, v = X - P.pos; float f = focal(), z = dot(v, P.fwd), F = 1, zp = z; s.total = length(v); s.delay = 0; s.image = image; vec2 size = vec2(P.w, P.h);
  vec2 flat_ = vec2(dot(v, P.right), -dot(v, P.up)) * f / z; s.c = flat_ + .5 * size; s.lens = circle(z, image); s.r = sqrt(1.3 * sq(UNIT) + s.lens * s.lens); s.toEye = -v / s.total;
  if (image) {                                            // the place on the water where it is seen, with the ripples: walk until the mirrored ray meets the mote
    float k = P.pos.y / (P.pos.y + x.y); vec3 w = mix(P.pos, X, k); w.y = 0;
    for (int i = 0; i < 3; i++) { vec3 d = normalize(w - P.pos), u = reflect(d, waterN(w.xz, .01)); w.xz += clamp((x.xz - w.xz - u.xz * (x.y / max(u.y, .02))) * k, vec2(-.6), vec2(.6)); }
    vec3 a = w - P.pos; zp = dot(a, P.fwd); if (zp < .05) return false; s.c = vec2(dot(a, P.right), -dot(a, P.up)) * f / zp + .5 * size; float la = length(a); s.delay = length(x - w); z = zp * (la + s.delay) / la; F = fresnel(P.pos.y / la, IOR); s.toEye = (w - x) / s.delay; if (F < .02) return false; }
  vec3 v0 = X - A.pos0; s.move = flat_ - vec2(dot(v0, A.right0), -dot(v0, A.up0)) * f / max(dot(v0, A.fwd0), .03); float move = length(s.move); s.slim = PI * s.r * s.r / spread(s.r, s.lens, move); s.z = z;
  s.all = F * exp(-P.fog * s.total * .6) * smoothstep(.2 * A.near, A.near, z) * (1 - smoothstep(A.most * .6, A.most, s.lens / UNIT)); if (s.all <= 0) return false;
  // hidden by the hall? Small ones ask the four pixels around them, big ones ask at every pixel. Most are, so this comes before the light
  vec2 uv = s.c / size; s.big = s.r + move > 5 * UNIT; s.open = 1; if (s.big) return true; if (any(lessThan(uv, vec2(0))) || any(greaterThan(uv, vec2(1)))) return false; vec4 near = textureGather(sampler2D(T2[A.depth], SMP[CLAMP]), uv); vec2 t = fract(s.c - .5); vec4 W = vec4((1 - t.x) * t.y, t.x * t.y, t.x * (1 - t.y), (1 - t.x) * (1 - t.y)), o;
  if (image) { vec4 before = step(vec4(zp * .995), near), beyond = step(vec4(zp * 1.02 + .05), near); o = before * mix(vec4(1), step(vec4(z * .985), near), beyond); } else o = step(vec4(z * .998), near); s.open = dot(W, o); return s.open > 0;
}
// Its picture: e the light on it, size what it throws back, in square metres
Mote lit(Spot s, vec3 e, float size, uint seed) {
  float top = max(e.r, max(e.g, e.b)); vec3 hue = pow(e / top, vec3(mix(1., A.rich, smoothstep(0., .4, min(e.r, min(e.g, e.b)) / top)))), col = hue * (lum(e) / lum(hue) * s.all * s.open * size * sq(focal() / s.z) / (PI * s.r * s.r));
  return Mote(s.c, packHalf2x16(s.move), packHalf2x16(vec2(s.r, smoothstep(2.5, 5., s.lens / UNIT))), packHalf2x16(col.rg), packHalf2x16(vec2(col.b, s.big ? s.image ? 2 : 1 : 0)), s.z, seed);
}
void put(uint box, float share, uvec2 drips) {            // one entry per CHUNK motes
  uint n = uint(ceil(min(share, 1.) * perBox())), k = (n + CHUNK - 1) / CHUNK, at = atomicAdd(A.chunks.count, k); for (uint j = 0; j < k && at + j < A.capList; j++) A.chunks.i[at + j] = uvec4(box, uint(rest * 60) << 23 | (j * CHUNK) << 11 | min(n - j * CHUNK, CHUNK), drips); if (k > 0) atomicMax(A.chunks.y, (min(at + k, A.capList) + ROW - 1) / ROW);
}
#endif
