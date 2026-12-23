#version 460
// Discs of light: glints of the light source on drops, sharp or far out of focus.
#include "bindless.glsl"
struct Spot { vec2 c; float r, rim; vec3 col; float edge; };                  // pixels of a 1920 wide picture; edge: softness of the border in pixels
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Spots { Spot s[]; };
layout(push_constant, scalar) uniform PC { Spots s; vec2 res; } pc;
layout(location = 0) out vec2 q; layout(location = 1) flat out Spot spot; layout(location = 6) flat out vec2 cat;      // cat: where the lens barrel, seen from there, stands off its axis
void main() {
  spot = pc.s.s[gl_InstanceIndex]; float r = spot.r < 4 ? spot.r * 4 + 2 : spot.r * 1.02 + spot.edge + 1.5; q = (vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1) * 2 - 1) * r; cat = (spot.c * 2 - pc.res) / pc.res.y * .34 * spot.r;
  gl_Position = vec4((spot.c + q) / pc.res * 2 - 1, 0, 1);
}
