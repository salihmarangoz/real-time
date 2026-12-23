#version 460
// A lamp's road of light on the water: a strip from its foot towards the camera, as wide as the waves throw it.
#include "scene.glsl"
#include "lamps.glsl"
layout(push_constant, scalar) uniform PC { ParamBuf b; Streaks streaks; int wave; } pc;
layout(location = 0) flat out uint k;
void main() {
  P = pc.b.p; k = gl_InstanceIndex; Streak s = pc.streaks.s[k]; int i = gl_VertexIndex >> 1; float r = mix(s.near * .6, s.far, pow(float(i) / 5., 2.)), D = distance(s.p.xz, P.pos.xz), x = max(D - r, 1.); vec2 e = (P.pos.xz - s.p.xz) / D;
  float wide = .5 * (P.pos.y / x + s.p.y / max(r, 1.)) * x * r / D + 1.5 * x * 2 * P.ty / P.h; vec3 v = vec3(s.p.x + e.x * r, 0, s.p.z + e.y * r) + vec3(-e.y, 0, e.x) * wide * ((gl_VertexIndex & 1) == 0 ? 1. : -1.) - P.pos;
  float z = dot(v, P.fwd); gl_Position = vec4(dot(v, P.right) / P.tx, -dot(v, P.up) / P.ty, .5 * z, z);
}
