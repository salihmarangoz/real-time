#version 460
#include "streamer.glsl"
layout(location = 0) out vec4 q; layout(location = 1) out vec2 a; layout(location = 2) flat out float zz;       // q: distance across in radii, how long ago the front passed (km), brightness, blue
vec3 place(vec3 p) { return normalize(pc.C + pc.E * p.x + pc.N * p.y) * (RE + p.z); }
void main() {
  Params P = pc.b.p; int i = gl_InstanceIndex, e = gl_VertexIndex >> 1; gl_Position = vec4(2, 2, 2, 1); q = vec4(0); a = vec2(0); zz = 0; Node A = pc.n.v[i], B = pc.n.v[i + 1]; if (A.line != B.line || pc.run < A.s - 4) return;
  Node M = e == 0 ? A : B; vec3 p0 = i > 0 && pc.n.v[max(i - 1, 0)].line == A.line ? pc.n.v[i - 1].p : A.p, p3 = i + 2 < pc.last && pc.n.v[i + 2].line == B.line ? pc.n.v[i + 2].p : B.p;
  vec3 wa = place(A.p) - P.pos, wb = place(B.p) - P.pos, wm = e == 0 ? wa : wb, wn = (e == 0 ? place(p0) : place(p3)) - P.pos; vec2 R = vec2(P.w, P.h) * .5; vec3 ka = project(P, wa), kb = project(P, wb), kn = project(P, wn); if (ka.z <= 0 || kb.z <= 0 || kn.z <= 0) return;
  vec2 sa = ka.xy * R, sb = kb.xy * R, sn = kn.xy * R, t = sb - sa, tn = e == 0 ? sa - sn : sn - sb; float l = length(t); t = l > 1e-4 ? t / l : vec2(0, 1); float ln = length(tn); float dist = length(wm), px = M.w / (dist * P.px), w = max(px, .72 * UNIT); vec2 m = normalize(t + (ln > 1e-3 ? tn / ln : t) * smoothstep(.2, 1., min(l, ln) / w)), nrm = vec2(-m.y, m.x);     // mitred, so pieces meet without overlap
  vec3 ax = normalize(wb - wa); float slant = length(cross(ax, wm / dist)); vec2 k = e == 0 ? ka.xy : kb.xy; float side = ((gl_VertexIndex & 1) == 0 ? -1. : 1.) * (3 + 4 * smoothstep(.3, .12, M.w));
  q = vec4(side, pc.run - M.s, M.I * px / w * M.w / .1 / max(slant, .25) * smoothstep(.04, .35, slant), M.hue); a = vec2(M.p.z, M.w); zz = project(P, wm).z; gl_Position = vec4(k + nrm * side * w / R, 0, 1);
}
