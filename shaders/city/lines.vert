#version 460
// Hangers of the suspension bridges: far thinner than a pixel, so each is a quad with its share of the pixels it crosses
#include "scene.glsl"
struct Line { vec3 a, b; float r; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Lines { Line l[]; };
layout(push_constant, scalar) uniform PC { ParamBuf b; Lines lines; int span; float gain; } pc;
layout(location = 0) out vec3 X; layout(location = 1) out float side; layout(location = 2) flat out float r;
void main() {
  P = pc.b.p; Line L = pc.lines.l[gl_InstanceIndex]; X = (gl_VertexIndex & 1) == 0 ? L.a : L.b; vec3 v = X - P.pos, s = normalize(cross(L.b - L.a, v)); float z = max(dot(v, P.fwd), 1.), px = z * 2 * P.ty / P.h; r = L.r;
  side = (gl_VertexIndex & 2) == 0 ? -1. : 1.; side *= L.r + px; v += s * side; z = dot(v, P.fwd); gl_Position = vec4(dot(v, P.right) / P.tx, -dot(v, P.up) / P.ty, .5 * z, z);
}
