#version 460
// What is thinner than a pixel: aerials, cables, railings (src/city/things.cpp). Each is a quad, a pixel larger all round, that knows its share
// of every pixel. Light is found at its corners, with a few rays: the map of the roofs doesn't know that a balcony hangs behind its own house
#include "scene.glsl"
#include "light.inc.glsl"
struct Wire { vec3 a, b, up; float r; uint kind; };            // kind 0, 1: a wire, zinc or black; from 2 on a railing that stands on a - b, as high as up: bars of black iron, of white iron, wrought
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Wires { Wire w[]; };
layout(push_constant, scalar) uniform PC { ParamBuf b; Wires wires; int span; } pc;
layout(location = 0) out vec3 at; layout(location = 1) out vec3 c; layout(location = 2) flat out vec4 size; layout(location = 3) flat out uint kind;      // at: along, across, distance; size: length, height, a pixel's width along both
bool hides(int k, vec3 o, float y) { vec2 q = boltAxis(k, y); vec3 e = vec3(q.x, y, q.y) - o; float l = length(e); return blocked(o, e / l, l); }
void main() {
  setup(pc.b); Wire L = pc.wires.w[gl_InstanceIndex]; kind = L.kind; bool fence = kind > 1u; vec3 d = L.b - L.a, m = .5 * (L.a + L.b) + (fence ? .5 * L.up : vec3(0)), v = m - P.pos; float len = max(length(d), 1e-3), t = length(v), px = t * pxAngle; d /= len; v /= t; vec3 u = fence ? normalize(L.up) : normalize(cross(d, v));
  size = vec4(len, fence ? length(L.up) : 2 * L.r, px / max(length(cross(d, v)), .05), px / max(length(cross(u, v)), .05)); at.xy = vec2((gl_VertexIndex & 1) == 0 ? -1 : 1, (gl_VertexIndex & 2) == 0 ? -1 : 1) * (.5 * size.xy + size.zw); vec3 X = m + d * at.x + u * at.y, e = -v, bar = fence ? u : d; at.z = distance(X, P.pos);
  e = normalize(e - bar * dot(e, bar) + 1e-5); float dull = kind == 0u ? .12 : kind == 3u ? .30 : .04; c = vec3(0);
  for (int k = 0; k < SKY.live; k++) { if (SKY.s[k].air == 0) continue; vec2 q = X.xz - SKY.s[k].foot.xz; float rho = max(length(q), 2.), low = SKY.s[k].foot.y, up = BASE; if (P.s[k].ct < rho || hides(k, X, up * .8)) continue; if (!hides(k, X, low + 20)) up = low; else for (int i = 0; i < 4; i++) { float y = mix(low, up, .4); if (hides(k, X, y)) low = y; else up = y; } Seg s[NSEG]; int n = segments(k, X, 0, up, s);
    for (int i = 0; i < n; i++) { float a = dot(s[i].l, bar), y = sqrt(max(1 - a * a, 1e-4)), cp = clamp(dot(e, s[i].l) / y, -1., 1.), ph = acos(cp); c += s[i].e * y * ((sin(ph) + (PI - ph) * cp) * .5 * dull / PI + .035 / max(.2, sin(ph * .5)) * exp(-sq(a - dot(v, bar)) * 6)); } }      // a round bar, wet: dull, and the mirror image of the channel on it
  c = (c + streets(X, 3.) * grid(X, 0) * .03 * dull) * exp(-airMean() * t); vec3 w = X - P.pos; float z = max(dot(w, P.fwd), .1); gl_Position = vec4(dot(w, P.right) / P.tx, -dot(w, P.up) / P.ty, .5 * z, z);
}
