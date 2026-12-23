#version 460
#include "bindless.glsl"
layout(location = 0) in vec2 p; layout(location = 1) flat in vec3 c; layout(location = 2) flat in vec2 size; layout(location = 0) out vec4 o;
void main() { float W = size.x + .7 * UNIT, x = max(0., 1 - p.x * p.x / (W * W)), y = min(p.y, size.y - p.y); o = vec4(c * (1.6 * x * x * smoothstep(-W, W, y)), 0); }
