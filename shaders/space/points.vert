#version 460
// Stars: spots as wide as the lens's blur, so their light is exact and nothing flickers when they move.
#include "scene.glsl"
layout(push_constant, scalar) uniform PC { ParamBuf b; PF data; int depth; float size; } pc;
layout(location = 0) out vec2 q; layout(location = 1) flat out vec3 col;
vec3 kelvin(float T) { float t = T / 100; vec3 c = T <= 6600 ? vec3(1, .39 * log(t) - .632, T <= 1900 ? 0 : .543 * log(t - 10) - 1.196) : vec3(1.293 * pow(t - 60, -.1332), 1.130 * pow(t - 60, -.0755), 1); return pow(clamp(c, 0., 1.), vec3(2.2)); }
void main() {
  Params P = pc.b.p; int i = gl_InstanceIndex * 5; vec2 c = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1) * 2 - 1; vec3 a = vec3(pc.data.v[i], pc.data.v[i + 1], pc.data.v[i + 2]), v; float s = pc.size * UNIT, F; gl_Position = vec4(2, 2, 2, 1); col = vec3(0); q = c;
  v = a; F = exp2(-1.3287712 * pc.data.v[i + 3]) * P.stars; col = kelvin(pc.data.v[i + 4]); col = mix(vec3(lum(col)), col, 1.25) / lum(col);
  float r = length(P.pos), mu = dot(P.pos, v) / r, h = r * sqrt(1 - mu * mu); if (r < RT) { col *= tex2l(P.tTrans, CLAMP, transUv(r, mu), 0).rgb; } else if (mu < 0 && h < RT) { if (h < RE) return; vec3 k = tex2l(P.tTrans, CLAMP, transUv(h, 0), 0).rgb; col *= k * k; }
  vec3 k = project(P, v); if (k.z <= 0) return; vec2 at = (k.xy * .5 + .5) * vec2(P.w, P.h) * 1080 / P.h;
  if (P.proj == 1 && at.x > 58 && at.x < 466 && at.y > 936 && at.y < 1022) return;      // the wide view: none among the letters at the bottom left, where one made a semicolon of the comma
  F /= TAU * s * s * P.px * P.px; float m = max(col.r, max(col.g, col.b)) * F * P.exposure; if (m < 2e-4) return;
  col *= F; float R = s * min(sqrt(2 * log(max(m / 2e-4, 1.01))), 5.); q = c * R / s; gl_Position = vec4(k.xy + c * R * 2 / vec2(P.w, P.h), 0, 1);
}
