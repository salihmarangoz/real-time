// The 64 cells of a block, each where its motes have drifted to: seen, not hidden by the hall, lit and not in the shadow of a column? Then as many of its motes as can be seen go on the list.
#define AIR
#include "motes.glsl"
layout(local_size_x = 64) in;
void main() {
  P = A.b.p; uint entry = gl_WorkGroupID.y * ROW + gl_WorkGroupID.x; if (entry >= min(A.blocks.count, A.capList)) return; uvec4 it = A.blocks.i[entry]; uint id = it.x & 0x7fffffffu, way = it.x >> 31, k = gl_LocalInvocationID.x; vec3 q = cornerOf(id) + cellOf(k) + .5 * CELL, c = drift(q).xyz; float R = 0, crowd = tex3l(A.crowd, REPEAT, TURN * q / (TILE * A.web), 0).x; if (crowd < .01) return;
  for (int i = 0; i < 8; i++) { vec3 o = vec3(i & 1, i >> 1 & 1, i >> 2) * 2 - 1, d = drift(q + o * (.5 * CELL)).xyz - c; corners[i] = d; R = max(R, dot(d, d)); } R = sqrt(R) * 1.12 + .01; nCorners = 8; if ((c.y < -R && P.pos.y > .01) || (P.open != 0 && c.y - R > CUT)) return;
  vec3 v = (way == 1 ? vec3(c.x, -c.y, c.z) : c) - P.pos; float l = length(v); if (!inView(v, R + (way == 1 ? .1 : 0.)) || hidden(v, R, way == 1)) return;
  float e = mostLight(c, R, way == 1 ? later(c.y, R, l) : vec2(0), v, l, it.zw) * (way == 1 ? mirror(c.y, R, l) : 1.);
  float near = max(l - R, .25), most = shareAt(near, way == 1); if (e <= 0 || most <= FEW) return; put(k | id << 7 | way << 31, shareIn(most, oneOf(e * crowd, near, circle(near, way == 1)), way == 1), it.zw);
}
