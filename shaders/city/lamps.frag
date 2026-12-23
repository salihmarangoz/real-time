#version 460
#include "bindless.glsl"
layout(location = 0) in vec2 p; layout(location = 1) flat in vec4 c; layout(location = 2) flat in vec2 w; layout(location = 0) out vec4 o;
void main() { float r2 = dot(p, p), R = 90. * UNIT; vec2 e = p / w; o = vec4(c.rgb * (exp(-.5 * dot(e, e)) + c.a * w.x * w.x / (w.x + sqrt(r2)) * sq(max(0., 1 - r2 / (R * R)))), 0); }
