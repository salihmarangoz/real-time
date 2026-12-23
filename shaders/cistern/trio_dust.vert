#version 460
// Dust in the water and in the air round it: a grain flashes as a pulse passes it, and shows its colour, or the mixture of two. Its place on the picture is found through the bent surface.
#define TRIO_DUST
#include "trio.glsl"
struct Spot { vec2 c; float r, rim; vec3 col; float edge; };                  // as in drop_spot.*
layout(location = 0) out vec2 q; layout(location = 1) flat out Spot spot; layout(location = 6) flat out vec2 cat;
vec3 lit(vec3 m, int i0, int i1) {                       // the pulses' light at a point
  vec3 L = vec3(0); for (int i = i0; i < i1; i++) { Beam b = Q.beams.v[Q.list.v[i]]; vec3 w = m - b.p; float l = dot(w, b.d); if (l < 0 || l > b.len) continue; float x = dot(w, b.t), y = dot(w, cross(b.d, b.t)), vt = b.wt.x + l * (b.wt.y + l * b.wt.z) + .0001, vs = b.ws.x + l * (b.ws.y + l * b.ws.z) + .0001, e = x * x / vt + y * y / vs, r2 = x * x + y * y;
    if (r2 < .25) L += b.e * ((exp(-.5 * e) / (TAU * sqrt(vt * vs)) + .10 / (r2 + .01)) * shone(b.hue, b.s + b.n * l - .03 + r2 * 1.6, b.s + b.n * l + .03 + r2 * 1.6)); } return L; }          // in the beam, and in the light around it
void main() {
  aaSetup(); gl_Position = vec4(2, 2, 2, 1); q = cat = vec2(0); spot = Spot(vec2(0), 0, 0, vec3(0), 0); vec3 h = hash3(ivec3(gl_InstanceIndex, 5, 1)), k = hash3(ivec3(gl_InstanceIndex, 9, 2)); bool wet = gl_InstanceIndex % 3 != 0; float c = h.x * 2 - 1, s = sqrt(1 - c * c), rr = wet ? .985 * pow(h.z, 1. / 3) : pow(mix(1.03, 27., h.z), 1. / 3);
  vec3 m = vec3(c, s * cos(TAU * h.y), s * sin(TAU * h.y)) * (Q.R * rr), L = wet ? lit(m, 0, Q.nIn) : lit(m, Q.nIn, Q.nIn + Q.nOut); if (Q.white > 0) { vec2 u = vec2(m.x - P.x0, length(m.yz)); if (u.x > 0 && u.x < 2 * P.r1 && u.y < P.r1) L += tex2l(P.field, CLAMP, u * vec2(.5, 1) / P.r1, 4).rgb * .14; } L *= .02 + pow(k.x, 6.); if (max(L.r, max(L.g, L.b)) < 1e-4) return;
  vec3 d = normalize(m - P.pos); float far = length(m - P.pos), T = 1, a, b;
  if (wet) { vec3 t = m, e, S, n, miss; float l; for (int i = 0; i < 7; i++) { d = normalize(t - P.pos); if (!crossDrop(P.pos, d, a, b)) { t *= .93; continue; } S = P.pos + d * a; n = normalize(S); e = refract(d, n, 1 / P.n); l = dot(m - S, e); miss = m - S - e * l; t += miss; } if (dot(miss, miss) > 1e-4 || l < 0) return; far = a + l / P.n; T = 1 - fresnel(max(-dot(d, n), 1e-3), P.n); }
  else if (crossDrop(P.pos, d, a, b) && a < far) return;                       // behind the drop: left out
  d = normalize(toWorld(d)); float z = dot(d, P.fwd), r = max(1.1 * UNIT, .5 * blur(far) / (far * pxAngle)); if (z <= .05) return; vec2 res = vec2(P.w, P.h);
  vec3 col = shoulder(L * (P.dust * sq(UNIT) * T / (PI * r * r))); spot = Spot((vec2(dot(d, P.right) / P.tx, -dot(d, P.up) / P.ty) / z * .5 + .5) * res, r, 1.2, col, max(1., r * .06));
  r = r < 4 ? r * 4 + 2 : r * 1.02 + spot.edge + 1.5; q = (vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1) * 2 - 1) * r; cat = (spot.c * 2 - res) / res.y * .34 * spot.r; gl_Position = vec4((spot.c + q) / res * 2 - 1, 0, 1);
}
