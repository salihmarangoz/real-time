#version 460
#include "bindless.glsl"
#include "light.glsl"
layout(push_constant, scalar) uniform PC { uvec2 seg, b, col; Wave wave; float x0, r1, texel, s0, soft, lo, hi; int nb, ns, pieces, stepL; float gain[10]; } pc;
layout(location = 0) in vec2 q; layout(location = 1) in float s; layout(location = 2) in float width; layout(location = 3) flat in vec3 color; layout(location = 4) in float across; layout(location = 5) in float spread; layout(location = 0) out vec4 o;
void main() {
  float x = abs(across), box = (min(x + .5 * pc.soft, .5 * width) - max(x - .5 * pc.soft, -.5 * width)) / (width * pc.soft); vec3 e = waveAt(pc.wave, s + pc.s0, max(pc.texel * 1.4, spread)); if (box <= 0 || max(e.r, max(e.g, e.b)) < 1e-7) discard;
  o = vec4(color * e * (box / max(q.y, .5 * pc.texel)), 0);
}
