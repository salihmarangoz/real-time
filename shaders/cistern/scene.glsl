// What all cistern shaders share: the frame's parameters and access to the hall's geometry.
#include "bindless.glsl"
#include "light.glsl"

struct Vtx { vec3 p; uint n, t; vec2 uv, lm; uint mat; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer VtxBuf { Vtx v[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer IdxBuf { uvec3 t[]; };
struct Rec { VtxBuf v; IdxBuf i; ivec2 lm; uint seed; uint yaw; };                       // per instance (custom index)
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer RecBuf { Rec r[]; };

// The impulse response of a surface point is a sum of 48 tents over path length (beyond the direct light's), four to a texel
const int BINS = 48, IRL = 12;
const float BIN0 = .25, BING = .076;                   // first spacing in metres, growth; the last tent peaks at 99 m
const float ECHO_MAX = 180.; const int ECHO_ROWS = 3600;                                 // the table of echo.comp: ages 0..180 m in 5 cm steps
float binEdge(float k) { return BIN0 * (exp(k * log(1 + BING)) - 1) / BING; }
float binOf(float x) { return log(1 + x * BING / BIN0) / log(1 + BING); }

struct Params {
  vec3 pos, fwd, right, up; float tx, ty;              // camera
  vec3 L; float dark;                                  // the source; dark: 1 when it emits nothing in this picture, saves its fog and echo
  Wave wave;
  RecBuf rec;
  int tlas, w, h, spare, frame;
  ivec4 texA, texB; vec4 tile;
  int shadow, shadowM, ir, irDist, irDir, echo, noise, gobo;             // shadowM: shadows of the light that comes by way of the water
  int goboDelay, open; float motion;                   // open: the camera looks in from above, through the vaults (light doesn't)
  float fog, falloff, srcGain, srcRadius, matter, giGain, rainGain, waterMeshR, exposure;           // srcGain: how bright the source itself is drawn; waterMeshR: half the side of the square around the source where a mesh is the water, not the plane
  PV4 drips; int nDrips; float dripTail, dripLong, dropR; vec3 dripA, dripB; vec3 dropP; Wave well; PU tiles; float lensR, lensF; vec4 glint; int mistTex; vec4 splash; float waves;              // drips.glsl: positions, and how far their light has come (metres; negative: not yet lit)
  vec3 storm;                                          // clouds in the well's mouth; xy: where the lightning is behind them (tangents from the zenith), z: how bright, 0 for a plain sky
  vec3 echoTint; float dusk;                           // colour of the bounced light. dusk > 0: the lamp has gone out, and the dark has come so many metres. Bounced light dies with its front; what the eye still makes out behind it is a faint blue memory of the lit hall
  float dripLast; vec3 dripStar;                       // how far the long tail of a lamp's light reaches, metres; how bright the lamp itself is when it goes on, how bright it stays, its radius in pixels at least
  float dripRow;                                       // lamps that go on one after another down the hall: light's speed over theirs (0: they don't)
  vec4 lens;                                           // how gobo() reads the splash's maps: contrast, gain, chroma, shade straight up
  int bare; float bed;                                 // a plan: the water mirrors nothing, or it would show the vaults that are cut away; how much of the floor one sees through it
  float night;                                         // how much one makes out of the hall where no light has come yet
  vec3 lid; vec2 lidAge;                               // a lid over the lamp that opens in three steps: sines of how high its light goes (0: no lid); light older than lidAge.x metres left under the first, older than lidAge.y under the second
};
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer ParamBuf { Params p; };

const float IOR = 1.333;
const vec3 ALBEDO[4] = vec3[4](vec3(1.75, 1.72, 1.68), vec3(1.75, 1.7, 1.62), vec3(1.9, 1.95, 2.05), vec3(1));     // on top of the scans
const float RHO[4] = float[4](.42, .33, .46, .18);      // mean albedo, for the bounces

float fresnel(float c, float n) {                      // unpolarised, c = cos of the angle in the thinner medium, n > 1
  float g = sqrt(max(0., n * n - 1 + c * c)), a = (g - c) / (g + c), b = (c * (g + c) - 1) / (c * (g - c) + 1); return .5 * a * a * (1 + b * b);
}
vec3 rotY(vec3 v, uint yaw) { return yaw == 0u ? v : yaw == 1u ? vec3(-v.z, v.y, v.x) : yaw == 2u ? vec3(-v.x, v.y, -v.z) : vec3(v.z, v.y, -v.x); }
