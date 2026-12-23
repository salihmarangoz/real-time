// The mist in front of the first surface, in half size: colour and the distance it reaches. main.glsl puts it back with
// weights by distance, so columns keep their edges. Saves the marching for every extra ray of the antialiasing.
#include "scene.glsl"
#include "shade.glsl"
layout(local_size_x = 8, local_size_y = 8) in;
layout(push_constant, scalar) uniform PC { ParamBuf b; int dst; } pc;
void main() {
  P = pc.b.p; pxAngle = 2 * P.ty / P.h; ivec2 p = ivec2(gl_GlobalInvocationID.xy); vec2 q = (vec2(p) * 2 + 1) / vec2(P.w, P.h) * 2 - 1; vec3 d = normalize(P.fwd + P.right * q.x * P.tx - P.up * q.y * P.ty); float jit = fract((float((p.x & 1) * 2 ^ (p.y & 1) * 3) + .5) * .25 + float(P.frame & 255) * .618034);      // four offsets in a 2 x 2 pattern: mistAt() averages them exactly
  vec3 o = P.pos; spBase = enter(o, d); spU = P.right * (2 * pxAngle); spV = P.up * (2 * pxAngle); Hit h = trace(o, d, .002, 250., 3u); imageStore(I2[pc.dst], p, solid(h, d) ? vec4(0) : vec4(mist(o, d, h.t, jit), h.t));
}
