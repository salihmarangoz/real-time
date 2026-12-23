#version 460
#include "scene.glsl"
#include "light.inc.glsl"
layout(push_constant, scalar) uniform PC { ParamBuf b; uvec2 lines; int span; float gain; } pc;
layout(location = 0) in vec3 X; layout(location = 1) in float side; layout(location = 2) flat in float r; layout(location = 0) out vec4 o;
void main() {
  setup(pc.b); vec3 v = P.pos - X; float t = length(v), px = t * pxAngle, w = .6 * px, a = clamp((r + w - abs(side)) / (2 * min(r, w)), 0., 1.) * min(1., r / w); if (a <= .002 || texelFetch(T2[pc.span], ivec2(gl_FragCoord.xy), 0).x < t - 2) discard; v /= t; vec3 c = vec3(0);
  for (int k = 0; k < SKY.live; k++) { if (SKY.s[k].air == 0) continue; vec2 q = X.xz - SKY.s[k].foot.xz; float rho = length(q); Seg s[NSEG]; int n = segments(k, X, 0, hStar(k, q, rho, X.y, .004), s);
    for (int i = 0; i < n; i++) { float cp = dot(normalize(v.xz), normalize(s[i].l.xz)), ph = acos(clamp(cp, -1., 1.)); c += s[i].e * length(s[i].l.xz) * ((sin(ph) + (PI - ph) * cp) * .5 * .35 / PI + .10 / max(.15, sin(ph * .5))); } }      // dull zinc under a film of water
  o = vec4((c * pc.gain + streets(X, 3.) * .02) * exp(-airMean() * t) * a, a);
}
