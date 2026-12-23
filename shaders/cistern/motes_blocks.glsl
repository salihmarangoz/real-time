// Which blocks of air the camera sees, straight or in the water, while light passes them. Far ones go on the list as they are, near ones are looked at cell by cell.
#define AIR
#include "motes.glsl"
layout(local_size_x = 64) in;
void main() {
  uint id = gl_GlobalInvocationID.x; if (id >= uint(BLOCKS.x * BLOCKS.y * BLOCKS.z)) return; P = A.b.p; vec3 c = cornerOf(id) + .5 * BLOCK; const float R = BLOCK * .866 + .55 * A.web; if (P.open != 0 && c.y - R > CUT) return;
  for (uint way = 0; way < 2; way++) {
    if (way == 1 && (P.pos.y > 9. || P.pos.y < .01)) break; vec3 v = (way == 1 ? vec3(c.x, -c.y, c.z) : c) - P.pos; float l = length(v); if (!inView(v, R) || hidden(v, R, way == 1)) continue;
    uvec2 drips = uvec2(~0u); if (P.nDrips < 64) drips = uvec2(P.nDrips < 32 ? (1u << P.nDrips) - 1u : ~0u, P.nDrips < 33 ? 0u : (1u << (P.nDrips - 32)) - 1u); uvec2 all = drips;
    float e = mostLight(c, R, way == 1 ? later(c.y, R, l) : vec2(0), v, l, drips) * (way == 1 ? mirror(c.y, R, l) : 1.), near = max(l - R, .25); if (e <= 0) continue;
    float most = shareAt(near, way == 1), share = shareIn(most, oneOf(e, near, way == 1 ? WET : A.lens * focal() / near), way == 1); rest = min(rest, 8.);
    if (shareAt(l + R, way == 1) < 1.7 * FEW) put(64u | id << 7 | way << 31, share / FEW, drips);
    if (most > FEW) { uint at = atomicAdd(A.blocks.count, 1u); if (at < A.capList) { A.blocks.i[at] = uvec4(id | way << 31, 0, all); atomicMax(A.blocks.y, at / ROW + 1u); } }
  }
}
