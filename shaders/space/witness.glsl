// The countdown's spacecraft: mesh, materials, light. Metres, in the craft's own axes. Needs a global `Witness W` (see witness_main.glsl, witness_bake.comp).
#extension GL_EXT_control_flow_attributes : require
#include "bindless.glsl"
struct Vtx { vec3 p; uint n; vec2 uv; uint bounce, rest; };        // see src/space/craft.h
layout(buffer_reference, scalar, buffer_reference_align = 4) buffer VtxBuf { Vtx v[]; };
struct Mat { vec3 color; float rough, metal; int kind, grain; vec3 axis; float crinkle, tilt, gap, aspect, corner, bus, busw; vec3 gapColor; float stretch, scratches, wire, weave, ior, seed, haze, hazeA, through; int tints; vec4 tint[8]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer MatBuf { Mat m[]; };
const int FOIL = 0, CELLS = 1, MIRROR = 2, METAL = 3, PAINT = 4, BLACK = 5, GLASS = 6, RETRO = 7, MESH = 8, ABLATIVE = 9;
struct Witness {
  vec3 pos, fwd, right, up; float tx, ty; int w, h, frame; float exposure, px;     // the camera; px: angle of a pixel
  float focus, lens;                                    // distance that is sharp, diameter of the lens's opening
  vec3 L, E; float soft, glowR;                         // direction to the stroke, its light now, half the angle it covers, the same for the cloud it lights up
  mat3 sky;                                             // the craft's axes in the Earth-fixed frame (columns)
  VtxBuf v; PU3 i; PU id; MatBuf mat; PF extra; int tlas, cube, foil, scratch, noise, back;
  vec3 bF, bR, bU; float bx, by;                        // the camera of the picture behind (Earth-fixed) and its field
  vec3 earth, strike; float now, speed, hit[8], fast, slow; int strokes;        // from here to the Earth's middle and to the stroke (km, craft's axes); time, how far light goes in a second, when each stroke gets here; how fast its light fades
  vec3 zF, zR, zU; float zT; int zoom; float star;      // a finer picture of the part of the sky that matters most in the mirrors (craft's axes); star: the stroke's own disc in a perfect mirror
  bool eye; vec3 eyeAt[4], eyeAxis[4];                  // camera lenses to look into: middle of the front face, where it looks
  float lamp;                                           // light that the craft's own mirrors gather at the camera and that the things around it throw back; eye: how bright the sky is in the glass
  float restGain; int spp; vec2 src; float srcI, srcR, gleam, burn; int more; float rim; vec3 rimAt[2], rimLit[2];
  vec3 pos1, fwd1, right1, up1; float tx1, ty1;         // the camera a little later, for the shutter
  vec4 run; float last, lateness; vec3 old, rate, full, stays;      // how the light's front runs over the craft, see strokeAt()
  // the stroke as the lens sees it: pixel, brightness, radius of its disc; its brightness in mirrors made of tiles or sheets; how much darker the ground of the writing is; more rays at most; two weak lights behind the craft that draw its outline until the stroke gets here: how bright now, where, colour
};
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer WitnessBuf { Witness w; };
Witness W; WitnessBuf WB;                             // WB: the same, in memory. Arrays are read from there: an index into W itself would drive all of it out of the registers
float discPx(float z) { return z > 1e29 ? 0. : .5 * W.lens * (z - W.focus) / (max(z, 1e-3) * W.focus) / W.px; }        // how far a point is spread by the lens: radius in pixels, negative: nearer than what is sharp
vec3 colorAt(Mat m, vec2 uv) {                         // some materials change their colour along uv.y (metal that was hot), others carry soot
  if (m.tints < 0) return mix(m.color, vec3(.02, .018, .016), sat(uv.x)); if (m.tints == 0) return m.color; uv.y += .07 * (hash1(int(floor(uv.x))) - .5); vec3 c = m.tint[0].yzw; for (int i = 1; i < m.tints; i++) c = mix(c, m.tint[i].yzw, sat((uv.y - m.tint[i - 1].x) / (m.tint[i].x - m.tint[i - 1].x))); return c;
}

vec3 e9(uint u) { return vec3(u & 511u, u >> 9 & 511u, u >> 18 & 511u) * exp2(float(u >> 27) - 24); }
struct Hit { float t; int mat; uint more; vec3 p, n, ng, du, dv; vec2 uv; vec3 bounce, rest; float curv; };       // more: cube and part of a corner cube; du, dv: how the place moves with uv; curv: how fast the normal turns, 1/m
void surface(uint tri, vec2 b, vec3 o, vec3 d, float t, out Hit h) {
  uvec3 k = W.i.v[tri]; Vtx A = W.v.v[k.x], B = W.v.v[k.y], C = W.v.v[k.z]; vec3 w = vec3(1 - b.x - b.y, b), e = B.p - A.p, f = C.p - A.p, na = unpackN(A.n), nb = unpackN(B.n), nc = unpackN(C.n); uint m = W.id.v[tri]; h.t = t; h.mat = int(m & 255u); h.more = m >> 8;
  h.p = A.p * w.x + B.p * w.y + C.p * w.z; h.ng = normalize(cross(e, f)); h.n = normalize(na * w.x + nb * w.y + nc * w.z); if (dot(h.ng, h.n) < 0) h.ng = -h.ng; if (dot(h.ng, d) > 0) { h.ng = -h.ng; h.n = -h.n; } if (dot(h.n, d) > -1e-3) h.n = normalize(h.n - d * (dot(h.n, d) + 2e-3));
  vec2 x = B.uv - A.uv, y = C.uv - A.uv; float D = x.x * y.y - x.y * y.x; D = abs(D) > 1e-14 ? 1 / D : 0; h.du = (e * y.y - f * x.y) * D; h.dv = (f * x.x - e * y.x) * D; h.uv = A.uv * w.x + B.uv * w.y + C.uv * w.z;
  h.bounce = e9(A.bounce) * w.x + e9(B.bounce) * w.y + e9(C.bounce) * w.z; h.rest = e9(A.rest) * w.x + e9(B.rest) * w.y + e9(C.rest) * w.z; h.curv = max(length(nb - na) / length(e), max(length(nc - na) / length(f), length(nc - nb) / length(f - e)));
}
bool trace(vec3 o, vec3 d, float a, float b, out Hit h) {
  rayQueryEXT q; rayQueryInitializeEXT(q, AS[W.tlas], gl_RayFlagsOpaqueEXT, 255, o, a, d, b); rayQueryProceedEXT(q); if (rayQueryGetIntersectionTypeEXT(q, true) == gl_RayQueryCommittedIntersectionNoneEXT) return false;
  surface(rayQueryGetIntersectionPrimitiveIndexEXT(q, true), rayQueryGetIntersectionBarycentricsEXT(q, true), o, d, rayQueryGetIntersectionTEXT(q, true), h); return true;
}
bool blocked(vec3 o, vec3 d) { rayQueryEXT q; rayQueryInitializeEXT(q, AS[W.tlas], gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsOpaqueEXT, 255, o, 0, d, 1e4); rayQueryProceedEXT(q); return rayQueryGetIntersectionTypeEXT(q, true) != gl_RayQueryCommittedIntersectionNoneEXT; }
vec3 lift(Hit h) { return h.p + h.ng * max(2e-5, h.t * 1e-5); }

// ---- the stroke's light where it falls. Its front runs over the craft within a few pictures: white and sharp in front, blue behind that, and then what stays for a
// while. run: which way and how far (0..1 over the craft), lateness: seconds for all of it; last: time since the newest stroke, old: what is left of the ones before
// it, for the three parts of a flash that fade at three speeds (rate)
vec3 LIT;                                              // that light at the place being looked at
vec3 strokeAt(vec3 p) {
  float late = sat(dot(W.run.xyz, p) + W.run.w) * W.lateness, x = W.last - late; vec3 o = W.old * exp(late * W.rate); if (x > 0) o += exp(-x * W.rate) * min(x * 120, 1.);
  return W.full * (2.2 * o.x * vec3(1.06, 1.02, .94) + .6 * o.y * vec3(.55, .80, 1.32) + o.z * W.stays);
}

// ---- the sky in a mirror: d in the craft's axes, w: how wide a cone the mirror gathers (radians). The stroke's glow on the clouds comes along
const vec3 STROKE = vec3(.79, .83, 1.);
// What the stroke does to the clouds round about, as we get to see it: later, the longer the way from it to the cloud and from there to us. So the light runs
// over the Earth's disc as a growing ring, an echo. Its front is as soft as the way it goes while the shutter is open; early: km that a cloud top is ahead of
// the clouds around it, being nearer to us. What glows on after the flash is far too weak for the clouds: so it is a ring, not a disc
float echo(vec3 d, float early) {
  float b = dot(W.earth, d), h = length(cross(W.earth, d)); const float R = 6381; if (b < 0 || h > R || W.strokes == 0) return 0; float t = b - sqrt((R - h) * (R + h)), x = W.now - (length(d * t - W.strike) + t - length(W.strike) - early) / W.speed, e = 0;
  for (int i = 0; i < W.strokes; i++) { float a = x - WB.w.hit[i]; if (a > 0) e += min(a * 120, 1.) * (1.4 * exp(-a / (.8 * W.fast)) + .6 * exp(-a / (2.5 * W.fast)) + .06 * exp(-a / W.slow)); } return e;
}
// a level of the fine picture without its squares showing: four taps a little finer
vec4 fine(vec2 uv, float l) { if (l < .5) return tex2l(W.zoom, CLAMP, uv, l); vec2 s = exp2(l) / vec2(textureSize(T2[W.zoom], 0)); l -= .6; return .25 * (tex2l(W.zoom, CLAMP, uv + s * vec2(.2, .6), l) + tex2l(W.zoom, CLAMP, uv + s * vec2(-.6, .2), l) + tex2l(W.zoom, CLAMP, uv + s * vec2(.6, -.2), l) + tex2l(W.zoom, CLAMP, uv + s * vec2(-.2, -.6), l)); }
vec3 env(vec3 d, float w) {
  vec4 c = vec4(0); float z = dot(d, W.zF), k = 0, early = 0; if (W.zoom >= 0 && z > 0) { vec2 u = vec2(dot(d, W.zR), -dot(d, W.zU)) / (z * W.zT); k = smoothstep(1., .96, max(abs(u.x), abs(u.y))) * smoothstep(.9, .3, w / W.zT); if (k > 0) { float l = max(0., log2(w * .5 * float(textureSize(T2[W.zoom], 0).x) / W.zT)); c = fine(u * .5 + .5, l); if (c.a > 0) { early = k * clamp(log2(c.a / max(tex2l(W.zoom, CLAMP, u * .5 + .5, l + 4.5).a, 1e-9)), -1., 1.); c.a *= exp2(1.5 * early); early *= 9; } } }
  if (k < 1) c = mix(texcl(W.cube, CLAMP, d, max(0., log2(w * float(textureSize(TC[W.cube], 0).x) / 1.5708))), c, k); return c.rgb * W.restGain + STROKE * (c.a * echo(d, early));
}

// ---- reflection
vec3 fresnel(vec3 f0, float c) { return f0 + (1 - f0) * pow(1 - sat(c), 5.); }
float ggx(float a2, float nh) { return a2 / (PI * sq(nh * nh * (a2 - 1) + 1)); }
float smithV(float a, float nl, float nv) { return .5 / max(mix(2 * nl * nv, nl + nv, a), 1e-4); }
// the stroke in a surface of roughness a (alpha); s2: variance of the slope inside the pixel
float gloss(vec3 n, vec3 v, vec3 l, float a, float s2) { float nl = dot(n, l); if (nl <= 0) return 0; vec3 h = normalize(l + v); float a2 = min(a * a + 2 * s2 + sq(W.soft * .5), 1.); return ggx(a2, sat(dot(n, h))) * smithV(sqrt(a2), nl, max(dot(n, v), 1e-3)) * nl; }
// the same with grooves along t: wide across them, narrow along them
float glossAlong(vec3 n, vec3 t, vec3 v, vec3 l, float at, float ab, float s2) {
  float nl = dot(n, l); if (nl <= 0) return 0; vec3 h = normalize(l + v), b = cross(n, t); at = sqrt(at * at + 2 * s2 + sq(W.soft * .5)); ab = sqrt(ab * ab + 2 * s2 + sq(W.soft * .5)); float x = dot(h, t) / at, y = dot(h, b) / ab, z = sat(dot(h, n)); return smithV(sqrt(at * ab), nl, max(dot(n, v), 1e-3)) * nl / (PI * at * ab * sq(x * x + y * y + z * z));
}
