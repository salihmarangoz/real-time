// The sky around a witness, for pictures made once at the start: the Earth with its cities, the ring of twilight, stars' clouds, the Moon.
// Lengths in km, Earth-fixed frame, as in scene.glsl.
#include "scene.glsl"
#include "glow.glsl"
#include "earth.glsl"
#include "milky.glsl"
const float RMOON = 1737.4, RINGH = 96;                // the ring's table reaches this high (km)
struct SkyPC {
  ParamBuf b; vec3 pos; mat3 axes; float tx, ty; int w, h, mode, dst, ring, spp; vec3 ringGain; float lights, moonGain, turn; int depth;      // axes: columns right, up, forward (perspective) or x, y, z of the cube
};
layout(push_constant, scalar) uniform PC { SkyPC pc; };

// Twilight seen from outside, as a table: angle around the Earth's disc (0: where the Sun is nearest), height of the line of sight over the limb.
// See witness_ring.comp
struct Limb { vec3 c, e1, e2; float dist; };           // direction to the Earth's centre, axes across, distance
Limb limb(vec3 pos) { Limb q; q.dist = length(pos); q.c = -pos / q.dist; q.e1 = normalize(P.sun - q.c * dot(P.sun, q.c)); q.e2 = cross(q.c, q.e1); return q; }
vec3 twilight(Limb q, vec3 d, float h) { if (h < 0 || h > RINGH) return vec3(0); float a = atan(dot(d, q.e2), dot(d, q.e1)); return tex2l(pc.ring, EQUIRECT, vec2(a / TAU, (h / RINGH * float(textureSize(T2[pc.ring], 0).y - 1) + .5) / float(textureSize(T2[pc.ring], 0).y)), 0).rgb; }

vec3 moonDisc(vec3 d, float px) {                      // in the Earth's shadow, lit by all sunsets of the world
  float mb = dot(P.moon, d), mh = length(cross(P.moon, d)); if (mb <= 0 || mh >= RMOON) return vec3(-1); float t = mb - sqrt((RMOON - mh) * (RMOON + mh)); vec3 n = normalize(d * t - P.moon), q = n * P.moonM, x = P.pos + P.moon + n * RMOON;
  vec2 uv = vec2(atan(q.y, q.x) / TAU + .5, acos(clamp(q.z, -1., 1.)) / PI); float alb = 2 * lum(tex2l(P.tMoon, EQUIRECT, uv, max(0., log2(t * px / RMOON * 2048 / TAU))).rgb), nl = max(dot(n, -normalize(x)), 0.), nv = max(-dot(n, d), 1e-3), off = length(cross(x, P.sun)) / 4600;
  return alb * nl / (nl + nv) * 2 * mix(vec3(.62, .135, .035), vec3(1.25, .52, .22), smoothstep(0., 1., off * off)) * (.55 + .9 * off * off) * pc.moonGain;
}
// everything but the stroke and the stars. flash: only what the stroke lights
vec3 skyAt(vec3 d, float px, Limb q, bool flash) {
  Ray r = ray(P.pos, d); float t = hitGlobe(r, RE), tAir = t; vec3 L = vec3(0), T, an = vec3(0), af = vec3(0);
  if (t < 1e29) L = globe(r, t, px, tAir);
  else if (!flash) { vec3 m = moonDisc(d, px); if (m.r >= 0) L = m; else if (P.tMilky >= 0) { L = milkyWay(P.tMilky, d * P.icrs, px); L = mix(vec3(lum(L)), L, .55) * P.milky; } }
  airLight(r, t, T); if (!flash) { airglow(r, t, an, af); if (t < 1e29) an *= .45; } L = (L + af) * T + an; if (flash) L += airFlash(r, tAir); else if (t > 1e29 && r.b < 0) L += twilight(q, d, r.h - RE) * pc.ringGain; return L;
}
// how many samples a pixel needs: many at the Earth's edge, where all sunsets of the world can be thinner than a pixel
int samplesAt(vec3 d, float px, int base) { Ray r = ray(P.pos, d); float w = -r.b * px; return r.b < 0 && r.h > RE - 1.5 * w - 4 && r.h < RE + RINGH * .8 + 1.5 * w && w > .6 ? 48 : base; }
