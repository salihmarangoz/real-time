// The hall's answer to one flash: for every cell of air around it the light that comes from the stones, after up to three of them, sorted by how much longer its way was than the straight one (Laser::echoes).
// Four numbers each: the mean over all directions, and that times the direction, so that every surface knows from where. A minus before the first: the cell lies inside the stone, its light is that of its neighbours.
const int ECHO = 8; const float LATER[ECHO] = float[8](0., .9, 2.2, 4.2, 7.2, 11.5, 18., 28.);          // metres
const float CELL = 4.92832 / 4; const ivec3 CELLS = ivec3(116, 9, 52), NEAR = ivec3(40, 9, 40);          // cells in the hall, and around one flash
const vec3 CORNER = vec3(-58 * CELL, -3.6, -26 * CELL);
layout(buffer_reference, scalar, buffer_reference_align = 8) buffer EchoBuf { uvec2 v[]; };             // four half floats
vec4 echoOf(uvec2 q) { return vec4(unpackHalf2x16(q.x), unpackHalf2x16(q.y)); }
uvec2 packed(vec4 v) { return uvec2(packHalf2x16(v.xy), packHalf2x16(v.zw)); }
