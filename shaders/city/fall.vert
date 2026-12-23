#version 460
// Rain at natural speed: every drop near the lens is a streak as long as it falls while the shutter is open
#include "scene.glsl"
#include "light.inc.glsl"
layout(push_constant, scalar) uniform PC { ParamBuf b; float time, shutter, gain, lens, near, far; } pc;
layout(location = 0) out vec2 p; layout(location = 1) flat out vec3 c; layout(location = 2) flat out vec2 size;
void main() {
  setup(pc.b); uint i = gl_InstanceIndex * 5u; float z = pc.near * pow(pc.far / pc.near, sqrt(hash1(i))), r = mix(.0004, .0014, sq(hash1(i + 1u))), v = 9.65 - 10.3 * exp(-1200 * r), k = .5 * P.h / P.ty, len = v * pc.shutter;      // speed: Atlas 1973
  vec3 T = normalize(vec3(1.3, -v, -.8)), X; float H = 2.6 * P.ty * z + len + .2, s = mod(hash1(i + 2u) * H + v * pc.time, H) - .5 * H; X = P.pos + P.fwd * z + P.right * ((hash1(i + 3u) * 2 - 1) * 1.25 * P.tx * z) + T * s; vec3 a = X - P.pos, b = a - T * len;
  vec2 A = vec2(dot(a, P.right), -dot(a, P.up)) / dot(a, P.fwd) * k, B = vec2(dot(b, P.right), -dot(b, P.up)) / dot(b, P.fwd) * k, e = B - A; float L = max(length(e), 1e-3); e /= L; float w = r / z * k + .5 * pc.lens / z * k, W = max(w, .7 * UNIT);
  size = vec2(W, L); p = vec2(((gl_VertexIndex & 1) * 2 - 1) * (W + UNIT), (gl_VertexIndex >> 1) == 0 ? -W - UNIT : L + W + UNIT); vec2 q = .5 * vec2(P.w, P.h) + A + e * p.y + vec2(-e.y, e.x) * p.x; gl_Position = vec4(q / vec2(P.w, P.h) * 2 - 1, .5, 1);
  vec3 E = skyLight(P.pos, vec3(0, 1, 0), 0) * .5; for (int n = 0; n < SKY.live; n++) { if (SKY.s[n].air == 0) continue; Seg g[NSEG]; int m = segments(n, P.pos, 0, SKY.s[n].foot.y, g); for (int j = 0; j < m; j++) E += g[j].e * (.35 + 3 * pow(sat(dot(g[j].l, normalize(a))), 6.)); }      // a drop throws most of its light onwards
  c = E / PI * (pc.gain * min(1., 2 * r / len) * (r / z * k) / W);
}
