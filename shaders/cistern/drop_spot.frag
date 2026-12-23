#version 460
#include "bindless.glsl"
struct Spot { vec2 c; float r, rim; vec3 col; float edge; };
layout(location = 0) in vec2 q; layout(location = 1) flat in Spot spot; layout(location = 6) flat in vec2 cat; layout(location = 0) out vec4 o;
void main() {
  float l = length(q); vec3 v; if (spot.r < 4) { float a = l / max(spot.r, .3); v = vec3(exp(-a * a)); }                          // in focus: a small round dot
  else {                                                                                                                       // an old macro lens: nine rounded blades, a thin bright rim with a little colour, and towards the corners the barrel cuts in
    float an = atan(q.y, q.x) + .21 + 10 * PI, k = cos(PI / 9) / cos(mod(an, TAU / 9) - PI / 9), e = spot.edge / spot.r; vec3 u = l / (spot.r * mix(1, k, .4) * vec3(1.012, 1, .99)), u4 = u * u * u * u;
    v = smoothstep(1 + e, 1 - e, u) * (.72 + spot.rim * u4 * u4 * u4) * smoothstep(1.12 + e * 2, 1.12 - e * 2, length(q + cat) / spot.r); }
  if (max(v.r, max(v.g, v.b)) < 1e-4) discard; o = vec4(spot.col * v, 0);
}
