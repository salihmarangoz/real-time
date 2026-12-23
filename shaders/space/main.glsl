// The picture from the edge of the air to the Moon's distance: sky, globe, air, the light made in it. Every term is closed or a fixed quadrature: no noise, no history.
#include "scene.glsl"
#include "milky.glsl"
#include "glow.glsl"
#include "ring.glsl"
#include "earth.glsl"
layout(push_constant, scalar) uniform PC { ParamBuf b; int hdr, depth, id; PU list; } pc;
const float RMOON = 1737.4;

vec3 lunar(vec3 d, float t) {                          // the Moon in the Earth's shadow, lit by all sunsets of the world, and by whatever arrives from the Earth
  vec3 n = normalize(d * t - P.moon), c = P.pos + P.moon, x = c + n * RMOON, l = -normalize(x); vec3 q = n * P.moonM; vec2 uv = vec2(atan(q.y, q.x) / TAU + .5, acos(clamp(q.z, -1., 1.)) / PI); float nl = max(dot(n, l), 0.), nv = max(-dot(n, d), 1e-3);
  float alb = P.tMoon >= 0 ? 2 * lum(tex2l(P.tMoon, EQUIRECT, uv, max(0., log2(t * P.px / RMOON * 2048 / TAU))).rgb) : .11 + .05 * tex3l(P.tNoise, REPEAT, q * .9, 0).x; float off = length(cross(x, P.sun)) / 4600;
  vec3 copper = mix(vec3(.62, .135, .035), vec3(1.25, .52, .22), smoothstep(0., 1., off * off)) * (.55 + .9 * off * off); return alb * nl / (nl + nv) * 2 * (copper * P.moonE + vec3(.80, .90, 1.) * P.moonFlash);
}
#include "crossing.glsl"
vec3 sampleAt(vec2 px, float jit, out float z, out uint id) {
  vec3 d = camDir(P, px); Ray r = ray(P.pos, d); float t = hitGlobe(r, RE); vec3 L = vec3(0), T, an, af, en, ef; z = 1e30; id = 0u;
  float Td = 1; vec3 front = vec3(0); bool top = P.tTops >= 0; if (top) { vec4 c = tex2l(P.tTops, CLAMP, px / vec2(P.w, P.h), 0); front = c.rgb; Td = c.a; if (Td < .003) { z = 1e4; id = 255u << 24; return front; } }
  float tAir = t; if (t < 1e29) { L = top ? streets(r, t, P.px, Td) : globe(r, t, P.px, tAir); z = t * dot(d, P.fwd); id = aaId(1u, normalize(r.o + d * t)); }
  else {
    float mb = dot(P.moon, d), mh = length(cross(P.moon, d)); if (mb > 0 && mh < RMOON) { float tm = mb - sqrt((RMOON - mh) * (RMOON + mh)); L = lunar(d, tm); z = tm * dot(d, P.fwd); id = aaId(2u, normalize(d * tm - P.moon)); }
    else if (P.tMilky >= 0 && P.milky > 0) { L = milkyWay(P.tMilky, d * P.icrs, P.px); L = mix(vec3(lum(L)), L, .55) * P.milky; }
  }
  vec3 air = airLight(r, t, T); an = af = vec3(0); if (!top) airglow(r, t, an, af); if (t < 1e29) an *= .45;      // over the globe the eye takes it for a dirty veil
  if (top) { float a = length(r.o), x = r.b / a + sqrt(2 * (a - RE - 12.6) / RE); an += P.airglow * 11 * mix(vec3(1., .60, .20), vec3(.50, 1., .40), smoothstep(.004, .016, x)) * exp(-sq((x - .013) / (x < .013 ? .006 : .010))) * smoothstep(.0, .006, x); }      // from above the storm it is a thin line on the horizon
  ef = ringLine(r, t, false); en = top ? vec3(0) : ringLine(r, t, true); L = (L + af + ef) * T + air + an + en + airFlash(r, tAir);
  if (P.shell > 0 && z > 1e29) L += P.shellGain * crossing(d);
  if (P.spot > 0) { vec3 v = project(P, P.S - P.pos); vec2 q = (v.xy * .5 + .5) * vec2(P.w, P.h) - px; L += P.spot * vec3(.72, .82, 1.) * exp(-dot(q, q) / (2 * sq(.7 * P.h / 720.))); }
  return L * Td + front;
}
void aaSetup() { P = pc.b.p; }
#define AA_FRAME P.frame
#define AA_W P.w
#define AA_H P.h
#define AA_HDR pc.hdr
#define AA_DEPTH pc.depth
#define AA_ID pc.id
#define AA_LIST pc.list
#define AA_EXPOSURE P.exposure
#include "aa.glsl"
