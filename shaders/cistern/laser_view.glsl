// The picture of bars 44-48 (laser.glsl): one ray per pixel, then more at edges.
#include "laser.glsl"
layout(push_constant, scalar) uniform PC { ParamBuf b; BeamsBuf beams; int hdr, depth, id; PU list; } pc;
void aaSetup() { P = pc.b.p; B = pc.beams; pxAngle = 2 * P.ty / P.h; }
vec3 sampleAt(vec2 px, float rnd, out float z, out uint id) {
  vec2 q = px / vec2(P.w, P.h) * 2 - 1; vec3 dir = P.fwd + P.right * q.x * P.tx - P.up * q.y * P.ty; float l = length(dir); dir /= l; vec3 o = P.pos; const bool wet = dips(o, dir); vec3 c = look(o, dir, wet, px, rnd, z, id); z /= l; return c;
}
#define AA_FRAME P.frame
#define AA_SHOW (P.spare != 0)
#define AA_W P.w
#define AA_H P.h
#define AA_HDR pc.hdr
#define AA_DEPTH pc.depth
#define AA_ID pc.id
#define AA_LIST pc.list
#define AA_EXPOSURE P.exposure
#include "aa.glsl"
