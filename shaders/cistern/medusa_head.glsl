// The Medusa block: geometry, what the light of the shot does to it (baked by medusa_bake.comp, the source stands still), her stone.
// The sculpture's own frame: x right, y up, z out of the stone, metres. In the hall she stands on her head.
const uint HEAD_ID = 0xfffffeu;
struct HeadV { vec3 p; uint n, att, vis, spread, pad; uint ir[8]; };                      // att: skin, wound, flow, cavity; vis: straight light, light by way of the water, openness; spread: light that comes back out of the marble; ir: bounced light over extra path, 16 half floats
layout(buffer_reference, scalar, buffer_reference_align = 4) buffer HeadVB { HeadV v[]; };
struct Head {                                          // matches struct Medusa::Ref in medusa.h
  HeadVB v; IdxBuf i; vec3 at; float water; mat3 R;       // a point s of the sculpture is at 'at' + R (s - (0, water, 0)) in the hall; water: her height at the waterline
  Wave glow; int shore, mask; vec2 shoreO; float shoreS; int tlas;       // glow: the emission as the marble gives it back; shore: distance to the stone on the water; mask: the head's shadow in the mist
  vec3 mR, mU, mF; float mTan; float gain, wet, bounce, ripple;
  vec3 tear; float end, night, neck;                     // the middle of the drop that hangs at her eye (tear.glsl); where the light ends that lit it, metres from the lamp; how much of the night one sees; 1: the drop's shoulders go over into its neck, 0: it is the round one of bar 18, and the neck only stands on it
};
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer HeadBuf { Head h; };
Head HD;
vec3 hallOf(vec3 s) { return HD.at + HD.R * (s - vec3(0, HD.water, 0)); }
vec3 headOf(vec3 p) { return (p - HD.at) * HD.R + vec3(0, HD.water, 0); }
vec3 turn(vec3 n) { return HD.R * n; }
const int HBINS = 16;
float hEdge(float k) { return .04 * (exp(k * .1655) - 1) / .18; }                         // extra path of bin k in metres: 0, .04, .087 ... 2.4
float hBin(float x) { return log(1 + x * .18 / .04) / .1655; }
uint pack3(vec3 c) { float m = max(max(c.r, c.g), max(c.b, 1e-6)); float e = ceil(log2(m)); return uint(clamp(e + 64., 0., 127.)) << 24 | packUnorm4x8(vec4(c / exp2(e), 0)) & 0xffffffu; }
vec3 unpack3(uint u) { return unpackUnorm4x8(u).rgb * exp2(float(u >> 24) - 64.); }
#ifdef MEDUSA
// what trace() of shade.glsl calls when a ray meets her; the triangle stays in globals for stone()
const int HEAD = 4;
uvec3 headI; vec3 headW; float headBend;       // headBend: curvature of the surface in 1/m
void headHit(inout Hit h, uint tri, vec3 w, vec3 tv[3]) {
  headI = HD.i.t[tri]; headW = w; vec3 a = unpackN(HD.v.v[headI.x].n), b = unpackN(HD.v.v[headI.y].n), c = unpackN(HD.v.v[headI.z].n); h.kind = HEAD; h.n = turn(normalize(a * w.x + b * w.y + c * w.z)); h.ng = turn(normalize(cross(tv[1] - tv[0], tv[2] - tv[0]))); if (dot(h.ng, h.n) < 0) h.ng = h.n;
  headBend = max(length(a - b) / max(length(tv[1] - tv[0]), 5e-4), length(a - c) / max(length(tv[2] - tv[0]), 5e-4)); h.mat = 0u; h.seed = 0u;
}
#endif
