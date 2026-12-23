// One ray into the dark room
#include "city/room_look.glsl"
layout(push_constant, scalar) uniform PC { RoomBuf b; int hdr, depth, id; PU list; } pc;
#define AA_FRAME R.frame
#define AA_W R.w
#define AA_H R.h
#define AA_HDR pc.hdr
#define AA_DEPTH pc.depth
#define AA_ID pc.id
#define AA_LIST pc.list
#define AA_EXPOSURE R.exposure
void aaSetup() { R = pc.b.p; }
// The pixel's further rays also take their light through other points of the opening, a quarter turn from where in the pixel they are, so that neither pattern shows in a shadow's edge
vec3 sampleAt(vec2 px, float rnd, out float depth, out uint id) {
  pinhole = (fract(px) - .5) * (3.2 * R.radius); vec2 q = px / vec2(R.w, R.h) * 2 - 1; vec3 d = R.fwd + R.right * q.x * R.tx - R.up * q.y * R.ty, c; float l = length(d), pa = 2 * R.ty / R.h; d /= l; Hit h = trace(R.pos, d, R.pos.x < .008 && d.x > 0 ? (.008 - R.pos.x) / d.x : .001, 30., 3u);      // on its way through the hole the camera is still in the plank
  if (R.pos.x < .009 && d.x < 0) h.glow = trace(R.pos + d * (.01 / d.x), d, 0, 30., 3u).glow;      // so near to the plank, or in it, the ray has left its face behind: the light on it, though, is the same
  float t = h.t, in_ = h.t; bool open; float cut = hole(R.pos, d, pa, h.glow, in_, c, open); if (cut < 1) c = mix(h.type == GLASS || h.type == THIN ? through(h, R.pos, d, pa) : look(h, R.pos + d * t, d, t, pa), c, cut); if (cut > .5) t = in_;
  id = cut > .5 ? aaId(200u, vec3(1, 0, 0)) : aaId(1u + (h.num & 63u) + (inShadow ? 64u : 0u), h.n); depth = open && R.pos.x < .4 ? 1e5 : t / l;      // a shadow's edge counts like that of a thing
  return c + beam(R.pos, d, t, pa);
}
#include "aa.glsl"
