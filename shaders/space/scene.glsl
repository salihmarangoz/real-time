// What all space shaders share. Lengths in km. Positions count from the Earth's centre in the Earth-fixed frame of the night
// (x to longitude 0, y to 90 E, z north).
#include "bindless.glsl"
#include "light.glsl"

const float RE = 6371., RT = 6471.;                    // the ground, the top of the air
struct Stroke { vec3 p; float R, amp; };               // a stroke whose radio pulse lights the ionosphere: place, how far its front has come, strength
struct Params {
  vec3 pos, fwd, right, up; float tx, ty; int proj;    // camera; proj 1: stereographic, where every ball stays a disc
  int w, h, frame; float exposure, px;                 // px: angle of a pixel in the middle
  vec3 sun; float sunE; vec3 moon; float moonE;        // direction to the Sun and its light; the Moon's centre from the camera
  mat3 icrs, moonM;                                    // columns: Earth-fixed axes of the star catalogue and of the Moon's globe
  vec3 S; float flash, falloff; Wave wave;             // the stroke that lights the ground: place, strength, how light thins out
  Stroke el[4]; float elves, airglow, lights, ambient, haze, stars, milky;
  int tDay, tNight, tCloud, tHeight, tNoise, tTrans, tMulti, tMilky, tMoon;     // the globe: colour by day and share of water, city lights (1: 655 nW/cm2/sr), clouds, heights
  int tDayR, tNightR, tHeightR, tInner, tStorm, tStormD, tHorizon; vec4 region, inner;      // the same around Turkey, the lights around Istanbul once more, the storm: height, depth, slope towards the stroke; borders: lon0, lat0, lon1, lat1 in radians
  vec3 stormC, stormE, stormN;                         // middle of the storm's map, its east and north
  float moonFlash, spot, shell, shellMove, shellGain;             // the storm seen from so far that it is a point: its light in one pixel; crossing.glsl: how far that light has come, and how far it goes while the shutter is open, km
  int nFar, tTops, nPuff;                              // tTops: the cloud below us (tops_view.comp), its light and what it lets through
  float rate;                                          // km that light moves per second of demo time
  vec4 far[24];                                        // lightning elsewhere: direction from the Earth's centre, strength
  vec4 puff[24]; float puffK[24];                      // light wandering inside the clouds: place, strength, 1 / (4 D t)
};
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer ParamBuf { Params p; };

// ---- camera
vec3 camDir(Params P, vec2 px) {
  vec2 q = (px / vec2(P.w, P.h) * 2 - 1) * vec2(P.tx, -P.ty); if (P.proj == 0) return normalize(P.fwd + P.right * q.x + P.up * q.y);
  float r = dot(q, q); return (P.fwd * (1 - r) + (P.right * q.x + P.up * q.y) * 2) / (1 + r);
}
vec3 project(Params P, vec3 v) {                       // to clip x, y (y down) and the distance along the axis; behind the camera: z < 0
  float z = dot(v, P.fwd); vec2 q = vec2(dot(v, P.right), dot(v, P.up)); if (P.proj == 0) return vec3(q / (max(z, 1e-9) * vec2(P.tx, -P.ty)), z);
  float l = length(v); return vec3(q / ((l + z) * vec2(P.tx, -P.ty)), l + z > .02 * l ? l : -1.);
}

// ---- the air: Rayleigh, haze, ozone (Hillaire 2020), per km
const vec3 RAY = vec3(5.802, 13.558, 33.1) * 1e-3, OZO = vec3(.650, 1.881, .085) * 1e-3; const float MIE = 3.996e-3, MIEX = 4.44e-3;
vec3 airAt(float h) { return vec3(exp(-h / 8), exp(-h / 1.2), max(0., 1 - abs(h - 25) / 15)); }
vec3 airExt(vec3 a) { return RAY * a.x + MIEX * a.y + OZO * a.z; }
const float HT = sqrt(RT * RT - RE * RE);
vec2 transUv(float r, float mu) { float rho = sqrt(max(0., r * r - RE * RE)), d = max(0., -r * mu + sqrt(max(0., r * r * (mu * mu - 1) + RT * RT))), a = RT - r, b = rho + HT; return vec2((d - a) / (b - a), rho / HT); }
vec3 sunThrough(Params P, float r, float mu) {         // what the air and the globe leave of sunlight at radius r, mu: cosine of the Sun's zenith distance
  float mh = -sqrt(max(0., 1 - sq(RE / r))), see = smoothstep(-.0047, .0047, mu - mh); if (see <= 0) return vec3(0); vec2 uv = transUv(r, max(mu, mh + 1e-4)); return see * tex2l(P.tTrans, CLAMP, (uv * vec2(255, 63) + .5) / vec2(256, 64), 0).rgb;
}
vec3 multi(Params P, float r, float mu) { return tex2l(P.tMulti, CLAMP, (vec2(mu * .5 + .5, sat((r - RE) / (RT - RE))) * 31 + .5) / 32, 0).rgb; }

// ---- a ray and spheres around the centre: closest approach h, and s = distance along the ray from there
struct Ray { vec3 o, d; float b, h; };
Ray ray(vec3 o, vec3 d) { return Ray(o, d, dot(o, d), length(cross(o, d))); }
float halfChord(Ray r, float R) { return R > r.h ? sqrt((R - r.h) * (R + r.h)) : 0.; }        // exact near the limb
float hitGlobe(Ray r, float R) { if (r.h >= R || r.b > 0) return 1e30; float t = -r.b - halfChord(r, R); return t > 0 ? t : 1e30; }

// Five Gauss nodes integrate a polynomial of degree nine exactly. The layers below have the profile (1 - x^2)^2 with x linear in r^2,
// so along a ray they are polynomials of degree eight: nothing is stepped, and a layer seen edge-on can't flicker.
const float GX[5] = float[5](-.9061798459, -.5384693101, 0., .5384693101, .9061798459), GW[5] = float[5](.2369268851, .4786286705, .5688888889, .4786286705, .2369268851);
