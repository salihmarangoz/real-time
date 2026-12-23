// The storm from above, bars 88-93: what its shaders share. Lengths in km on a flat map around the middle of the storm: x east, y north, z altitude.
// Two storeys of anvils, soft discs that stream away with the wind, each as a map of top, thickness, how much veil of ice there is and how much it boils; fibres along
// the wind and billows are cut out of them while a ray is marched.
#include "bindless.glsl"
const float ZTOP = 15.6, ZLOW = 1.6;                   // no cloud above, none below
struct Lit { vec3 lo; int tex; vec3 inv; float pad; };  // the box of light around a flash: least corner, 1 / size
struct Tops {
  vec3 pos, fwd, right, up; float tx, ty, px; int w, h;       // camera: place on the map, axes as east, north, up
  int tHigh, tLow, tFibre, tNoise, tCity; float sizeMap, sizeFibre; vec2 mid; vec4 region;      // mid: longitude, latitude of the middle of the map; region: borders of the map of city lights, lon0, lat0, lon1, lat1
  vec3 sky; float city, smear;                         // light of the night sky; strength of the streets' light from below; km that light runs while the shutter is open
  int nRed; vec4 red[8], redAt[8];                     // red light from above, of a ring or a sprite: over which place, how far it has come (km), strength; its height squared, over how many km it comes up and fades, how fast it falls off to the side
  int nLit; Lit lit[12]; int nFar; vec4 far[4], farAt[4];      // far: a flash whose light runs over the tops: where it comes out of the cloud, how far it has come (km); farAt.x: strength
};
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer TopsBuf { Tops t; };
Tops K;

vec4 storey(int tex, vec2 q, float w) { return tex2l(tex, CLAMP, q / K.sizeMap + .5, max(0., log2(w * 2048 / K.sizeMap))); }
const float VEIL = 1.3;                                // the veil lies in the uppermost kilometre
float cube(float x) { return x * x * x; }
vec2 hair(vec4 f, float u) { float k = smoothstep(.1, .7, u); vec2 h = mix(f.xz, f.yw, k); return vec2(.45 * h.x + .55 * h.y, sqrt(h.x * h.y) * 1.12); }      // fibres in the body of the cloud and, finer, in its veil
// Billows and fibres push the top down here and there, by so many km: deep creases in heads that boil, hair on the calm ice around them. Less where the cloud is thin, or it would end like a cut sheet.
// rough: here strong folds, there a calm sheet, or all would look like one pattern. fold: the same as light sees it, that has wandered through the cloud and knows little of its smallest heads
float carve(vec4 m, vec3 p, float w, float hair, float rough, out float fold) {
  float lod = log2(max(w, .004) * 128), n1 = tex3l(K.tNoise, REPEAT, p / 23., lod - 4.5).r, n2 = tex3l(K.tNoise, REPEAT, p.yzx / 5.7 + .37, lod - 2.5).r, n3 = tex3l(K.tNoise, REPEAT, p.zxy / 1.31 + .71, lod - .4).r;
  float a = mix(.75, 1.6, m.w) * (1 - n1) + rough * (mix(.58, 1.02, m.w) * (1 - n2) + mix(1.2, .35, m.w) * (1 - hair)) - .28 - .42 * rough, b = mix(.24, .38, m.w) * (1 - n3), s = smoothstep(0., 2.2, m.y);
  fold = (a + .55 * b + .07) * s; return (a + b) * s;
}
// density at a depth u below the smooth top, v below the carved one. Towards its edge an anvil thins out into strands, over ten kilometres. The skin is soft over half a kilometre, a boiling head has a closer one
float body(vec4 m, float u, float v, float hair) { float x = m.y * .42 - .45 * (1 - hair); if (v <= 0 || u >= m.y || x <= 0) return 0.; float s = sat(v / mix(.50, .30, m.w)); return s * s * smoothstep(0., .4 * m.y, m.y - u) * cube(min(x, 1.)); }
// a thin sheet of ice around the anvils; over them only its strongest strands are left, or it would lie there like fog
float veil(vec4 m, float u, float hair) { float x = u / VEIL, a = .90 - m.z * (1 - .62 * m.z); return x <= 0 || x >= 1 ? 0. : 1.6 * sq(x * (1 - x)) * smoothstep(a, a + .43, hair); }
// The same without its small parts, for light on its way through the cloud
float bodySmooth(vec4 m, vec3 p) { float u = m.x - p.z; return u <= 0 || u >= m.y ? 0. : body(m, u, u - mix(.75, 1.6, m.w) * (1 - tex3l(K.tNoise, REPEAT, p / 23., 2).r) * smoothstep(0., 2.8, m.y), .5); }
