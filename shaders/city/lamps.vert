#version 460
#include "bindless.glsl"
#include "lamps.glsl"
layout(push_constant, scalar) uniform PC { Dots dots; vec2 res; } pc;
layout(location = 0) out vec2 p; layout(location = 1) flat out vec4 c; layout(location = 2) flat out vec2 w;
void main() { Dot d = pc.dots.d[gl_InstanceIndex]; float R = clamp(d.at.w * 4.6 + 1. + 60. * UNIT * sqrt(UNIT * d.halo * lum(d.c)), 2., 90. * UNIT); p = (vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1) * 2 - 1) * vec2(R, max(R, min(d.at.z * 3.2, 200. * UNIT))); c = vec4(d.c, d.halo); w = d.at.wz; gl_Position = vec4((d.at.xy + p) / pc.res * 2 - 1, .5, 1); }
