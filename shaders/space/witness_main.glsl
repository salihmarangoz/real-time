// The picture of the craft alone, as light and coverage, for the lens pass (witness_lens.comp), which sets it before the sky.
#include "witness.glsl"
#include "witness_shade.glsl"
layout(push_constant, scalar) uniform PC { WitnessBuf b; int dst, depth, id; PU list; } pc;
#ifdef EDGE
layout(local_size_x = 64) in;
#else
layout(local_size_x = 8, local_size_y = 8) in;
layout(set = 0, binding = 2, r32ui) uniform uimage2D I2U[];
#endif

// one ray: light, and how much of the sky behind is hidden
vec4 look(vec2 px, out float z, out uint id) {
  vec2 s = px / vec2(W.w, W.h) * 2 - 1; vec3 d = W.fwd + W.right * s.x * W.tx - W.up * s.y * W.ty; float l = length(d); d /= l; z = 1e30; id = 0u; vec3 sum = vec3(0), T = vec3(1); float a = 0, seen = 1; Hit h;
  for (int i = 0; i < 6; i++) {
    if (!trace(W.pos, d, a, 1e4, h)) break; Mat m = W.mat.m[h.mat]; if (z > 1e29) { z = h.t / l; id = aaId(1u + uint(h.mat), h.n); } vec3 c = shade(h, d, W.px / l); if (any(isnan(c)) || any(isinf(c))) c = vec3(0);
    if (m.kind == GLASS && !W.eye) { vec3 k = (1 - fresnel(vec3(.04), dot(h.n, -d))) * mix(vec3(1), m.color, .5); sum += T * c; T *= k; a = h.t + 2e-5; continue; }      // both faces of a pane; what lies behind is looked at in full
    float k = m.kind == MESH ? clamp(2 * m.wire / max(abs(dot(h.n, d)), .08), 0., 1.) : 1.; sum += T * c * k; T *= 1 - k; seen *= 1 - k; if (k > .99) break; a = h.t + 1e-4; }
  return vec4(sum, 1 - seen);
}
const vec2 ROOK[4] = vec2[4](vec2(.125, .375), vec2(-.375, .125), vec2(.375, -.125), vec2(-.125, -.375));
#ifdef EDGE
void main() {
  WB = pc.b; W = WB.w; uint k = gl_GlobalInvocationID.x; if (k >= pc.list.v[3]) return; uint q = pc.list.v[4 + k]; ivec2 px = ivec2(q & 32767u, q >> 16); vec4 c = imageLoad(I2[pc.dst], px); float z, z0 = imageLoad(I2[pc.depth], px).r, w = W.spp / (1 + lum(c.rgb) * W.exposure), ws = w, al = c.a * W.spp; vec3 sum = c.rgb * w; uint id; int n = clamp(int(.2 * W.more * W.w * W.h / float(pc.list.v[3])), 3, W.more); if ((q & 32768u) != 0u) n *= 2; vec2 turn = vec2(hash1(q), hash1(q ^ 0x5bd1e995u));      // other places in every pixel, or a line of light finer than a pixel becomes a row of dots
  for (int i = 0; i < n; i++) { c = look(vec2(px) + fract(turn + float(i) * vec2(.7548777, .5698403)), z, id); w = 1 / (1 + lum(c.rgb) * W.exposure); sum += c.rgb * w; ws += w; al += c.a; z0 = min(z0, z); }
  imageStore(I2[pc.dst], px, vec4(sum / ws, al / (n + W.spp))); imageStore(I2[pc.depth], px, vec4(z0));
}
#else
void main() {
  WB = pc.b; W = WB.w; ivec2 px = ivec2(gl_GlobalInvocationID.xy); if (px.x >= W.w || px.y >= W.h) return; float z, z1, ws = 0, al = 0; uint id, i1; vec3 sum = vec3(0);
  for (int i = 0; i < W.spp; i++) { vec4 c = look(vec2(px) + (W.spp == 2 ? vec2(.25 + .5 * i) : .5 + ROOK[i & 3]), z1, i1); if (i == 0) { z = z1; id = i1; } else z = min(z, z1); if (c.a == 0 && i == 0) { imageStore(I2[pc.dst], px, vec4(0)); imageStore(I2[pc.depth], px, vec4(1e30)); imageStore(I2U[pc.id], px, uvec4(0)); return; } float w = 1 / (1 + lum(c.rgb) * W.exposure); sum += c.rgb * w; ws += w; al += c.a; }
  imageStore(I2[pc.dst], px, vec4(sum / ws, al / W.spp)); imageStore(I2[pc.depth], px, vec4(z)); imageStore(I2U[pc.id], px, uvec4(id));
}
#endif
