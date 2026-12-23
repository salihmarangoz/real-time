// What all city shaders share: the frame's parameters, the static geometry, what the roofs hide of a stroke.
#include "bindless.glsl"
#include "light.glsl"
bool blocked(vec3 o, vec3 d, float t);                         // is there something of the city between o and o + d t?
#define SKY_BLOCKED(o, d, t) blocked(o, d, t)
#include "sky/sky.glsl"

struct Tile { PU3 idx; PU nrm; PV2 uv; PU id; };               // per tile of the city (instance custom index); id: building number << 4 | type
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer TileBuf { Tile t[]; };
const uint T_WALL = 0, T_TILE = 1, T_FLAT = 2, T_CLUTTER = 3, T_STONE = 4, T_LEAD = 5, T_METAL = 6, T_GOLD = 7, T_GLASS = 8, T_ASPHALT = 9, T_PAVING = 10, T_GREEN = 11, T_GROUND = 12, T_POND = 13, T_FOLIAGE = 14, T_WOOD = 15;

// The strokes themselves (where, what they emit, the kinks) are the sky's: SKY.s[k]. Here: how far the first light of
// stroke k has come (ct), how fast its current fades upwards (low, metres), and the polar map of the roofs round its foot.
struct Shadow { float ct, low, R; int map[7]; };
struct Params {
  vec3 pos, fwd, right, up; float tx, ty; int w, h, frame, tlas; TileBuf tiles; SkyBuf sky;
  Shadow s[4]; float fall, exposure; int steps;       // fall: how fast light thins out with distance (2: physical)
  int sea[4], sea2[4]; float seaAmp[4]; int noise, ground; float lights, windows; vec3 gridFrom; float gridFront, seaDiffuse, ambient, spray, clear, clearTo, thick, smog; int mirrored; vec4 spark[12];     // lights: brightness of the city's own lights; windows: share of them lit; gridFrom, gridFront: the blackout; smog: the lights in the wet air; mirrored: does the sea mirror the world, too, or the strokes only; spark: points of light, w: strength
};
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer ParamBuf { Params p; };
Params P;
float pxAngle;                                                 // angle of a pixel
uint solid = 1;                                                // which things block: 1: the city, 2: the house of the dark room
bool blocked(vec3 o, vec3 d, float t) { rayQueryEXT q; rayQueryInitializeEXT(q, AS[P.tlas], gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsOpaqueEXT, solid, o, 0, d, t); rayQueryProceedEXT(q); return rayQueryGetIntersectionTypeEXT(q, true) != gl_RayQueryCommittedIntersectionNoneEXT; }
void setup(ParamBuf b) { P = b.p; skySetup(P.sky); pxAngle = 2 * P.ty / P.h; }
// Rain comes in curtains: a shot may ask for clearer air (share clear) up to clearTo metres from its camera and more rain
// behind (thick), so that what stands between is black
float curtain(vec3 X) { return P.clearTo <= 0 ? 1. : mix(P.clear, P.thick, smoothstep(.8, 1.05, distance(X, P.pos) / P.clearTo)); }

// ---- the lights of the city: street lamps baked into a map of the ground (16 x 16 km), lit windows. When the grid fails
// they die outwards from one point as fast as light.
float grid(vec3 X, float late) { return P.gridFront < 0 ? 1. : smoothstep(-8., 8., distance(X, P.gridFrom) - P.gridFront + late); }
vec3 streets(vec3 X, float lod) {                              // light of the lamps on the ground
  vec2 u = X.xz / 16000. + .5; if (P.ground < 0 || any(lessThan(u, vec2(0))) || any(greaterThan(u, vec2(1)))) return vec3(1., .52, .17) * (P.ground < 0 ? .25 : .02) * P.lights; return tex2l(P.ground, CLAMP, u, lod).rgb * P.lights; }

const float SEA_L[4] = float[4](640., 97., 14.7, 2.2), SEA_A[4] = float[4](.30, -.42, 1.05, 2.1);      // size and direction of the wave tiles
const float IOR = 1.335;
float fresnel(float c, float n) { float g = sqrt(max(0., n * n - 1 + c * c)), a = (g - c) / (g + c), b = (c * (g + c) - 1) / (c * (g - c) + 1); return .5 * a * a * (1 + b * b); }

// The polar map of a stroke: for a point at azimuth phi, distance r and height y, the lowest height of the channel it sees
// over the roofs. Levels are halved in phi only: a wide step gets the mean over its width.
float hStar(int k, vec2 q, float r, float y, float dphi) {
  float n = float(textureSize(T3[nonuniformEXT(P.s[k].map[0])], 0).x), l = clamp(log2(max(dphi * n / TAU, 1.)), 0., 5.99); int i = int(l);
  float ny = float(textureSize(T3[nonuniformEXT(P.s[k].map[0])], 0).z); vec3 c = vec3(atan(q.y, q.x) / TAU, sqrt(r / P.s[k].R), (sqrt(clamp(y / BASE, 0., 1.)) * (ny - 1) + .5) / ny);
  return mix(tex3l(P.s[k].map[i], EQUIRECT, c, 0).r, tex3l(P.s[k].map[i + 1], EQUIRECT, c, 0).r, l - i);
}
// The tip runs up from the foot at a third of the speed of light, but the lowest FOOT metres light at once (there the two
// leaders met), so that a hard front leaves the ground: the needles of the waves run 3 FOOT ahead. Up to which height is the channel lit, as seen from a point rho
// metres beside it at height y, c metres after the start?
const float FOOT = 80;
bool litTo(int k, float rho, float y, float c, out float hi) {
  float g = SKY.s[k].foot.y, y1 = clamp(y, g, g + FOOT), q0 = c * c - rho * rho; hi = 0; if (c <= 0 || q0 <= sq(y - y1)) return false; hi = y + sqrt(q0); if (hi < g + FOOT) return true;
  float yy = y - g - FOOT, a = 3 * c - yy; hi = max(g + FOOT, g + FOOT + (a - sqrt(max(a * a - 8 * (q0 - yy * yy), 0.))) / 8); return true;
}
float strokeU(int k, float rho, float y, float h) { return 3 * max(h - SKY.s[k].foot.y, FOOT) + sqrt(rho * rho + (h - y) * (h - y)); }
float strong(int k, float h) { return exp(-max(h - SKY.s[k].foot.y, 0.) / P.s[k].low) * SKY.s[k].gain; }
float farther(float r) { return pow(max(r, 10.) * .001, 2. - P.fall); }           // light thins out more slowly than it would: one exposure holds the near and the far
