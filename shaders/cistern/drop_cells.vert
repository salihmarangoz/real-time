#version 460
// The light inside and around the drop at one moment. A strip of cells between two neighbouring rays of the fan, drawn into the half plane
// (x along the light, distance from the axis). The strips add up, so folds and caustics come out by themselves. Only the part of the strip
// that light has reached is drawn.
// Across, every strip is a box as wide as the rays are apart, blurred by a box of the width soft: neighbours add up to an even light
// whatever their widths, and nothing is lost where rays cross.
#include "bindless.glsl"
struct Seg { vec2 p, d; float s, len, n, w; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Segs { Seg v[]; };
layout(push_constant, scalar) uniform PC { Segs seg; PF b; PV4 col; int waveTex; float waveInv; float x0, r1, texel, s0, soft, lo, hi; int nb, ns, pieces, stepL; float gain[10]; } pc;     // lo, hi: optical lengths between which there is light
layout(location = 0) out vec2 q; layout(location = 1) out float s; layout(location = 2) out float width; layout(location = 3) flat out vec3 color; layout(location = 4) out float across; layout(location = 5) out float spread;
// a ray at the optical length sv; one that has not begun or already ended waits at its end
vec2 at(Seg a, float sv, out float sr) { float l = a.n * a.len, u = sat((sv - a.s) / l); sr = a.s + l * u; return a.p + a.d * (a.len * u); }
void main() {
  int id = gl_InstanceIndex, i = id % pc.nb, g = id / pc.nb, mirror = g & 1, k = (g >> 1) % pc.ns, j = (g >> 1) / pc.ns * pc.stepL, first = (j * pc.ns + k) * (pc.nb + 1) + i;
  Seg a = pc.seg.v[first], b = pc.seg.v[first + 1]; vec2 d = normalize(a.d + b.d), e = vec2(-d.y, d.x); float sA, sB, w = .5 * (a.w + b.w);
  // both rays at the same optical length, so the strip's rungs are pieces of the wavefront
  float b0 = min(a.s, b.s), b1 = max(a.s + a.n * a.len, b.s + b.n * b.len), sm = clamp(.5 * (pc.lo + pc.hi), b0, b1), more = .5 * a.n * abs(dot(at(b, sm, sB) - at(a, sm, sA), d)), s0 = max(pc.lo - more, b0), s1 = min(pc.hi + more, b1);
  if (s1 <= s0 || w <= 0 || pc.gain[k] <= 0) { gl_Position = vec4(2, 2, 2, 1); q = vec2(0); s = 0; width = 1; color = vec3(0); across = spread = 0; return; }
  // evenly spaced rungs, but one lies where the rays cross
  float h0 = dot(at(b, s0, sB) - at(a, s0, sA), e), h1 = dot(at(b, s1, sB) - at(a, s1, sA), e), sv, v = float(gl_VertexIndex >> 1) / float(pc.pieces); if (h0 * h1 < 0) { float m = mix(s0, s1, h0 / (h0 - h1)); sv = v < .5 ? mix(s0, m, v * 2) : mix(m, s1, v * 2 - 1); } else sv = mix(s0, s1, v);
  vec2 A = at(a, sv, sA), B = at(b, sv, sB); float h = dot(B - A, e); bool side = (gl_VertexIndex & 1) == 1, useB = side == (h > 0); float o = side ? .5 : -.5;                   // side 0 lies towards -e
  width = max(abs(h), 1e-3 * pc.soft); across = o * (width + pc.soft); q = (useB ? B : A) + e * (o * pc.soft); s = useB ? sB : sA;
  // Pulses travel with the group index but bend with the other one, so a front is not square to its rays, near a caustic by far not. Where the
  // blur is wider than the strip, the piece of front between the two rays lies along the strip: spread is its length
  spread = a.n * abs(dot(B - A, d)) * pc.soft / (width + pc.soft); if (mirror == 1) q.y = -q.y;
  color = vec3(0); for (int l = 0; l < pc.stepL; l++) color += pc.col.v[j + l].rgb; color *= (w * pc.gain[k] * .5 * abs(sq(pc.b.v[i + 1]) - sq(pc.b.v[i]))); gl_Position = vec4((q.x - pc.x0) / pc.r1 - 1, q.y / pc.r1 * 2 - 1, 0, 1);
}
