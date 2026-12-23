#version 460
#include "bindless.glsl"
layout(push_constant, scalar) uniform PC { uvec2 g; vec2 res; int atlas; float edge; int shade; } pc;
layout(location = 0) in vec2 uv; layout(location = 1) flat in vec4 color; layout(location = 0) out vec4 o;
// Strokes thinner than a pixel: 4 x 4 samples of the distance give their true coverage. The picture is display-referred, where half
// covered would look a fifth as bright: the exponent mends a part of that
void main() {
  vec2 gx = dFdx(uv), gy = dFdy(uv); float w = max(fwidth(tex2l(pc.atlas, CLAMP, uv, 0).r) * .2, 1e-3), a = 0;
  for (int i = 0; i < 16; i++) { float d = tex2l(pc.atlas, CLAMP, uv + gx * ((i & 3) - 1.5) * .25 + gy * ((i >> 2) - 1.5) * .25, 0).r; a += smoothstep(pc.edge - w, pc.edge + w, d) / 16; }
  if (pc.shade == 1) { float s = clamp(tex2l(pc.atlas, CLAMP, uv, 0).r / pc.edge, 0., 1.); o = vec4(0, 0, 0, s * s * .72 * color.a); return; }      // a soft dark edge, seen only on bright ground
  a = pow(a, .75) * color.a; o = vec4(color.rgb * a, a);
}
