// The hall for sound, shared by paths.comp and grains.comp. Surfaces are smooth and mirror or scatter; the bricks' relief is part of the
// scattering. The water is a perfect mirror. Paths run backwards, from the listener.
#include "bindless.glsl"

struct V { vec3 p, n; uint mat; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer VBuf { V v[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer IBuf { uvec3 t[]; };
struct Mod { VBuf v; IBuf i; };
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer ModBuf { Mod m[]; };
struct Src { vec3 p; float near; vec3 n; uint group; };              // near > 0: sits in a surface with normal n, whose own reflection doesn't count
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer SrcBuf { Src s[]; };
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer Setup {      // struct Setup in acoustics.cpp
  ModBuf mods; SrcBuf src; vec3 C, axis[2], off[2]; int tlas; uint nSrc;                  // listener: centre, where the two microphones look, where they sit
  float k, air, perM, maxLen, disc;                  // wavenumber; air absorption (energy, 1/m); samples per metre; path length; radius of the disc that catches mirror paths
  float alpha[4], sigma[4], s0[4];                   // brick, wall brick, stone, water: absorption, rms relief in m, scattering without relief
  float specLen, detMax; uint specN;                 // mirror paths up to this length, spreading and number of bounces come from paths.comp
  uint samples, bins; float binPerM;                 // length of a channel in samples, of the energy curves in bins
};
const float EPS = 2e-4;

struct Hit { float t; vec3 n, ng; uint mat; vec3 e1, e2, d1, d2; float nl; };             // e, d: two edges of the triangle, change of the normal along them
vec3 turn(vec3 v, uint k) { return k == 0u ? v : k == 1u ? vec3(-v.z, v.y, v.x) : k == 2u ? vec3(-v.x, v.y, -v.z) : vec3(v.z, v.y, -v.x); }
bool closest(Setup S, vec3 o, float t0, vec3 d, float t1, out Hit h) {
  rayQueryEXT q; rayQueryInitializeEXT(q, AS[S.tlas], gl_RayFlagsOpaqueEXT, 1, o, t0, d, t1); rayQueryProceedEXT(q);
  if (rayQueryGetIntersectionTypeEXT(q, true) == gl_RayQueryCommittedIntersectionNoneEXT) return false;
  uint c = rayQueryGetIntersectionInstanceCustomIndexEXT(q, true), yaw = c >> 8; Mod m = S.mods.m[c & 255u]; uvec3 id = m.i.t[rayQueryGetIntersectionPrimitiveIndexEXT(q, true)]; vec2 b = rayQueryGetIntersectionBarycentricsEXT(q, true);
  V a = m.v.v[id.x], e = m.v.v[id.y], f = m.v.v[id.z]; h.t = rayQueryGetIntersectionTEXT(q, true); h.mat = a.mat;
  h.e1 = turn(e.p - a.p, yaw); h.e2 = turn(f.p - a.p, yaw); h.d1 = turn(e.n - a.n, yaw); h.d2 = turn(f.n - a.n, yaw);
  h.n = turn(a.n, yaw) + h.d1 * b.x + h.d2 * b.y; h.nl = length(h.n); h.n /= h.nl; h.ng = normalize(cross(h.e1, h.e2)); if (dot(h.ng, d) > 0) h.ng = -h.ng;
  if (dot(h.n, h.ng) < 0) { h.n = -h.n; h.d1 = -h.d1; h.d2 = -h.d2; } return true;
}
bool blocked(Setup S, vec3 o, vec3 d, float t) { rayQueryEXT q; rayQueryInitializeEXT(q, AS[S.tlas], gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsOpaqueEXT, 1, o, 0, d, t); rayQueryProceedEXT(q); return rayQueryGetIntersectionTypeEXT(q, true) != gl_RayQueryCommittedIntersectionNoneEXT; }
// To the next solid surface. If the ray meets the water first, o and d turn into its mirror image, so that t keeps counting from the start.
bool flight(Setup S, inout vec3 o, inout vec3 d, out Hit h, out bool wet) {
  float tw = d.y < 0 ? max(-o.y / d.y, 0.) : 1e3; wet = false; if (closest(S, o, 0, d, tw, h)) return true; if (d.y >= 0) return false;
  wet = true; o.y = -o.y; d.y = -d.y; return closest(S, o, tw, d, 1e3, h);
}

// A thin tube of rays around the path: a, b is how position (A) and direction (B) change with the two launch angles. Its cross-section per
// solid angle at distance t is |det|: the sound pressure goes with 1 / sqrt(|det|), for flat mirrors that is 1 / length.
struct Tube { vec3 A1, A2, B1, B2; };
Tube tube(vec3 d) { mat3 m = basis(d); return Tube(vec3(0), vec3(0), m[0], m[1]); }
float detAt(Tube u, vec3 d, float t) { return dot(cross(u.A1 + u.B1 * t, u.A2 + u.B2 * t), d); }
vec3 dNormal(Hit h, vec3 x) {
  float a = dot(h.e1, h.e1), b = dot(h.e1, h.e2), c = dot(h.e2, h.e2), p = dot(x, h.e1), q = dot(x, h.e2), D = a * c - b * b; vec3 n = h.d1 * ((c * p - b * q) / D) + h.d2 * ((a * q - b * p) / D); return (n - h.n * dot(h.n, n)) / h.nl;
}
void mirror(Hit h, vec3 d, inout vec3 A, inout vec3 B) { A += B * h.t; A -= d * (dot(A, h.n) / dot(d, h.n)); vec3 dn = dNormal(h, A); B -= 2 * ((dot(B, h.n) + dot(d, dn)) * h.n + dot(d, h.n) * dn); }
void bounce(Hit h, vec3 d, bool wet, inout Tube u) {                 // d: direction of arrival, after the water if wet
  if (wet) { u.A1.y = -u.A1.y; u.A2.y = -u.A2.y; u.B1.y = -u.B1.y; u.B2.y = -u.B2.y; } mirror(h, d, u.A1, u.B1); mirror(h, d, u.A2, u.B2);
}
