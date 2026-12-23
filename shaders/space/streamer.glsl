// A sprite's streamers: every piece is a tube of glowing gas with a round soft profile. Its light along a ray has a closed form, a
// tube thinner than a pixel is drawn one pixel wide and fainter by the same factor: no aliasing, no flicker.
#include "scene.glsl"
struct Node { vec3 p; float w, I, s, hue; uint line; };      // see src/space/sprites.h
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Nodes { Node v[]; };
layout(push_constant, scalar) uniform PC { ParamBuf b; Nodes n; vec3 E, N, U, C; float run, age, gain; int depth, last; } pc;       // E, N, U, C: the sprite's place; run: km the discharge has come; age: seconds since it began
