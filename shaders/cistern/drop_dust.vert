#version 460
// Dust in the water: every grain is lit by the light field at its place and seen through the drop's surface, sharp or as a disc.
#define NO_MAIN
#include "drop_in.glsl"
struct Spot { vec2 c; float r, rim; vec3 col; float edge; };                  // as in drop_spot.*
layout(location = 0) out vec2 q; layout(location = 1) flat out Spot spot; layout(location = 6) flat out vec2 cat;
void main() {
  aaSetup(); gl_Position = vec4(2, 2, 2, 1); q = cat = vec2(0); spot = Spot(vec2(0), 0, 0, vec3(0), 0);
  vec3 h = hash3(ivec3(gl_InstanceIndex, 5, 1)), k = hash3(ivec3(gl_InstanceIndex, 9, 2)); float c = h.x * 2 - 1, s = sqrt(1 - c * c); vec3 m = vec3(c, s * cos(TAU * h.y), s * sin(TAU * h.y)) * (shapeR(c) * .985 * pow(h.z, 1. / 3)), t = m, d, e, S, n, miss; float a, b, l;
  vec3 L = tex2l(P.field, CLAMP, vec2(m.x - P.x0, length(m.yz)) * vec2(.5, 1) / P.r1, 2).rgb * (.02 + pow(k.x, 6.)); if (max(L.r, max(L.g, L.b)) < 1e-4) return;
  for (int i = 0; i < 7; i++) { d = normalize(t - P.pos); if (!crossDrop(P.pos, d, a, b)) { t *= .93; continue; } S = P.pos + d * a; n = normalize(shapeG(S)); e = refract(d, n, 1 / P.n); l = dot(m - S, e); miss = m - S - e * l; t += miss; }      // the ray that goes through the grain after the bend
  if (dot(miss, miss) > 1e-4 || l < 0) return; float far = a + l / P.n, z = dot(d, P.fwd), r = max(1.1 * UNIT, .5 * blur(far) / (far * pxAngle)); vec2 res = vec2(P.w, P.h);
  vec3 col = shoulder(L * (P.dust * sq(UNIT) * (1 - fresnel(max(-dot(d, n), 1e-3), P.n)) / (PI * r * r))); spot = Spot((vec2(dot(d, P.right) / P.tx, -dot(d, P.up) / P.ty) / z * .5 + .5) * res, r, 1.2, col, max(1., r * .06));
  r = r < 4 ? r * 4 + 2 : r * 1.02 + spot.edge + 1.5; q = (vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1) * 2 - 1) * r; cat = (spot.c * 2 - res) / res.y * .34 * spot.r; gl_Position = vec4((spot.c + q) / res * 2 - 1, 0, 1);
}
