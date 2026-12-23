#version 460
#include "bindless.glsl"
// A grain's picture: sharp a small dome, 1 - (d / a)^2, out of focus a disc, a little brighter at its rim; both drawn out exactly along its way
layout(location = 0) in vec2 at; layout(location = 1) flat in vec3 col; layout(location = 2) flat in vec2 spotWay; layout(location = 0) out vec4 pic;
void main() {
  float R = spotWay.x, m = spotWay.y, soft = smoothstep(1.6, 2.6, R), v = 0; if (m < .3) m = 0;
  if (soft < 1) { float a2 = 3 * R * R, k = 1 - at.y * at.y / a2; if (k > 0) { float h = sqrt(k * a2), x0 = max(at.x - .5 * m, -h), x1 = min(at.x + .5 * m, h); v += (1 - soft) * .6667 * (m == 0 ? max(k - at.x * at.x / a2, 0.) : x1 > x0 ? (k * (x1 - x0) - (x1 * x1 * x1 - x0 * x0 * x0) / (3 * a2)) / m : 0.); } }
  if (soft > 0) { float l = length(at) / R, h = sqrt(max(sq(R + .5) - at.y * at.y, 0.)); v += soft * (m < 1 ? (.8 + .6 * sq(l * l)) * smoothstep(1 + 1 / R, 1 - 1 / R, l) : max(min(at.x + h, .5 * m) - max(at.x - h, -.5 * m), 0.) / m); }
  pic = vec4(col * v, 0);
}
