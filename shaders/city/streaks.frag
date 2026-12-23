#version 460
// One point of light in rough water, on the waves that main.comp found in this pixel
#include "scene.glsl"
#include "lamps.glsl"
#include "sea.glsl"
layout(push_constant, scalar) uniform PC { ParamBuf b; Streaks streaks; int wave; } pc;
layout(location = 0) flat in uint k; layout(location = 0) out vec4 o;
void main() {
  P = pc.b.p; uvec4 g = texelFetch(T2U[pc.wave], ivec2(gl_FragCoord.xy), 0); if (g.w == 0u) discard; Streak s = pc.streaks.s[k]; vec2 q = gl_FragCoord.xy / vec2(P.w, P.h) * 2 - 1; vec3 d = P.fwd + P.right * q.x * P.tx - P.up * q.y * P.ty; float a = length(d), t = P.pos.y / max(-d.y / a, 1e-5); d /= a;
  vec3 X = P.pos + d * t, l = s.p - X, v = -d; float r = length(l); l /= r; vec2 m = unpackHalf2x16(g.x); vec3 S = vec3(unpackHalf2x16(g.y), uintBitsToFloat(g.z)), h = normalize(v + l); float vh = length(v.xz), hy2 = h.y * h.y, G = 1 / (1 + smithL(v.y, vh, slopeVar(S, v.xz / max(vh, 1e-4))) + smithL(max(l.y, 1e-3), 1, slopeVar(S, l.xz)));
  vec3 L = root(S); vec2 z = white(slopeFor(v, l) - m, L); o = vec4(s.c * (fresnel(dot(v, h), IOR) * G * lineMean(z, z, 1 / (L.x * L.z)) / (4 * hy2 * hy2 * max(v.y, 1e-3) * r * r) * smoothstep(s.near * .6, s.near, length(l.xz) * r) * exp(-(.75 * .1 + .35 * .22) * 1e-3 * (t + r))), 0);
}
