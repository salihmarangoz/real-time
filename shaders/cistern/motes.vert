#version 460
#include "motes.glsl"
layout(location = 0) out vec2 q; layout(location = 1) flat out vec3 col; layout(location = 2) flat out vec4 spot; layout(location = 3) flat out vec4 way; layout(location = 4) flat out vec2 cat; layout(location = 5) flat out uint number;      // spot: radius, share of the lens, depth, who asks for the depth; way: direction and length of the streak; cat: where the lens barrel, seen from there, stands off its axis
// One triangle for each, all in one draw. It just holds the disc, or a streak of any length
void main() {
  const uint id = gl_VertexIndex / 3, k = gl_VertexIndex % 3; gl_Position = vec4(2, 2, 2, 1); q = cat = vec2(0); col = vec3(0); spot = way = vec4(0); number = 0u; if (id >= A.cap) return;
  Mote m = A.motes.m[id]; number = m.seed; vec2 s = unpackHalf2x16(m.size), b = unpackHalf2x16(m.bs), g = unpackHalf2x16(m.move), size = vec2(A.b.p.w, A.b.p.h); float l = length(g); vec2 d = l > .01 ? g / l : vec2(1, 0), n = vec2(-d.y, d.x);
  float R = mix(s.x * 1.733, s.x * 1.12 + 1.5, s.y), h = R + .5 * l, t = .5 * l / h; q = (k == 2 ? vec2(0, 2 + t) : vec2((float(k) * 2 - 1) * mix(sqrt(3.), 2., t), -1)) * vec2(h, R); col = vec3(unpackHalf2x16(m.rg), b.x); spot = vec4(s, m.z, b.y); way = vec4(d, l, 0); cat = (m.c * 2 - size) / size.y * .30 * s.x; cat = vec2(dot(cat, d), dot(cat, n));
  gl_Position = vec4((m.c - .5 * g + d * q.x + n * q.y) / size * 2 - 1, 0, 1);
}
