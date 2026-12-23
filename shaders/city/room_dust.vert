#version 460
// Dust in the beam. Every mote hangs still in the air, in the cone of light from the hole, and shines when light passes it. One
// quad each: the disc that the lens makes of a point, drawn out by the camera's way while the shutter opened and closed
#include "city/room.glsl"
layout(push_constant, scalar) uniform PC { RoomBuf b; vec3 pos0, fwd0, right0, up0; int depth; float lens, focus, gain; } pc;
layout(location = 0) out vec2 at; layout(location = 1) out flat vec3 col; layout(location = 2) out flat vec2 shape;      // pixels from the middle; shape: half the streak's length, radius
vec3 screen(vec3 X, vec3 o, vec3 f, vec3 r, vec3 u) { vec3 v = X - o; float z = dot(v, f); return vec3((vec2(dot(v, r) / R.tx, -dot(v, u) / R.ty) / z * .5 + .5) * vec2(R.w, R.h), z); }
void main() {
  R = pc.b.p; uint i = uint(gl_InstanceIndex) * 4u; gl_Position = vec4(2, 2, 2, 1); at = shape = vec2(0); col = vec3(0); vec2 u = vec2(hash1(i), hash1(i + 1u)); float r = .12 + 5.2 * pow(hash1(i + 2u), .62);      // not quite even in space: more where one looks
  vec3 c = normalize(R.wf + R.wr * (u.x * 2 - 1) * R.wtx - R.wu * (u.y * 2 - 1) * R.wty), X = R.hole - c * r; if (r > tex2l(R.veil, CLAMP, u, 0).b - .01) return;
  vec3 a = screen(X, R.pos, R.fwd, R.right, R.up), p = screen(X, pc.pos0, pc.fwd0, pc.right0, pc.up0); if (a.z < .06 || p.z < .06 || any(greaterThan(abs(a.xy / vec2(R.w, R.h) - .5), vec2(.55))) || texelFetch(T2[pc.depth], ivec2(clamp(a.xy, vec2(0), vec2(R.w, R.h) - 1)), 0).r < a.z) return;
  vec3 d = normalize(X - R.pos), e = city(c, .0012, false) * (R.gain * abs(c.x) / (r * r)) * dustPhase(dot(d, -c)) * exp(2.4 * (hash1(i + 3u) - .7) * 1.6); float px = R.h * .5 / R.ty, z = a.z, blur = abs(.5 * pc.lens * (z - pc.focus) / (z * pc.focus)) * px, rad = sqrt(sq(.72 * UNIT) + blur * blur); vec2 s = (a.xy - p.xy) * .5; float len = length(s);
  len = max(len, .8 * UNIT); col = e * pc.gain * sq(UNIT) * smoothstep(.25, 1.3, z) / (z * z * PI * rad * rad); if (lum(col) * R.exposure * min(1, rad / len) < 4e-4) { col = vec3(0); return; }
  vec2 k = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1) * 2 - 1, l = len > .01 ? s / length(s) : vec2(1, 0), m = (a.xy + p.xy) * .5; at = k * (vec2(len, 0) + rad * 1.5 + UNIT); shape = vec2(len, rad); vec2 o = m + l * at.x + vec2(-l.y, l.x) * at.y; gl_Position = vec4(o / vec2(R.w, R.h) * 2 - 1, .5, 1);
}
