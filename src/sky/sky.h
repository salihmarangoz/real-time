// The storm's sky: lightning, what its light does in rain and cloud while it is on its way, the cumulonimbus over Istanbul.
// A module for the city (bars 63-88), not a world of its own.
//
// Place: metres, x east, y up, z south, origin at the cistern. Cloud base at 1281 m, top at about 13 km.
// Time: what the foot of a channel emits is a Groove (sync.h); "needle" says where on it we are. The return stroke climbs at
// c / 3, so a point s metres up the channel (height, not length along the kinks) is seen as the foot was 3 s metres of light
// ago, and a point at distance r from there another r metres later. Everything is a pure function of the needles: tape
// effects, also backwards, cost nothing.
//
//   sky::Sky sky;  int a = sky.add({.x = 120, .z = -40, .seed = 3});  sky.load();        // World::load
//   sky.update(c, slot, now);                 // once per frame, before anything reads the sky: waves, tables, light in the cloud
//   sky.view(c, slot, cam, w, h);             // then once for the camera: clouds at half size, for skyView() and skyMiss()
//   push sky.params(slot) to your shader as a SkyBuf, #include "sky/sky.glsl", call skySetup(buf) first. What it offers is
//   listed at the top of that file: skyMiss (camera ray that hits nothing), skyOver (air before a surface), boltLight and
//   skyLight (irradiance on a surface), skyMirror (sky in water and wet streets), boltSee (the channel along any ray), clouds.
//
// Units of light: a channel emits E (Groove) as intensity per metre, so a point sees E ds / r^2. With E = 1 a facade 1 km away
// gets about 1e-3 and the channel itself would have a radiance of about 1 (Now::channel turns that down).
#pragma once
#include "../core/world.h"
#include <algorithm>
#include <cmath>

namespace sky {
const float BASE = 1281;             // height of the cloud base
const int LIVE = 4;                  // strokes that can be lit in one frame

struct Stroke {                      // a channel: where it stands and what it looks like
  float x = 0, z = 0;                // where it meets the ground
  float ground = 0;                  // height of the ground there
  u32 seed = 1;                      // another seed, another channel
  float leanX = 0, leanZ = 0;        // where it enters the cloud, relative to its foot
  float top = 4600;                  // height where it ends inside the cloud
  float branches = 1;                // 0: none, 1: many
  float from = 0;                    // > 0: no foot, a discharge inside the cloud from this height up to top (sheet lightning); lean then moves its upper end
  float cell = 80;                   // the cloud answers in a box of 96 x 80 x 96 cells round the part inside it; larger ones reach farther and know less
  int in = -1;                       // the box of vapour it stands in (Sky::vapour), for cameras inside the cloud; -1: none
  float finest = 4;                  // its longest straight piece in metres. 2 for a channel seen from 100 m, whose branches get livelier kinks, too
  bool ray = false;                  // not lightning but a straight ray of light, from the ground into the cloud
  bool apart = false;                // its branches keep away from each other, as like charges do: none turns back or closes a loop. For a channel whose twigs can be told apart
  bool operator==(const Stroke&) const = default;
};
struct Vapour {                      // a box of the world in which the cloud is true vapour, for cameras inside it (shaders/sky/vapour.glsl)
  f3 lo; float cell = 12.5f; int n[3] = {512, 384, 384};      // multiples of 8; 2 bytes a cell, and a quarter as much for every stroke in it
  int kind = 0;                      // which shapes: see shape.comp. 1: a piece of the closed base, round which the storm of cloud.glsl goes on
};
const Vapour CAVE{.lo = {-3200, 900, -5900}}, DOOR{.lo = {-2300, 900, -2300}, .n = {384, 160, 384}, .kind = 1};      // where bars 81 to 88 are; the cloud's base over the old town, through which bar 80 climbs into it
struct Flash {                       // a stroke that is lit in this frame
  int stroke = 0;                    // what add() returned
  const Groove* groove = nullptr;    // emission of its foot over light time, seconds of demo time (see returnStroke)
  double x = 0;                      // needle: the light time shown now. Usually t; groove->flash(t0) then starts at t0
  double motion = 0;                 // how far the needle moves while the shutter is open
  float gain = 1;
  float lead = 0;                    // the faint channel, there before the light: its leader has grown down from the cloud, a thousand times slower than the stroke then climbs it. Emission of what the stroke hasn't reached
  float core = .3f;                  // radius of the channel in metres; from near its corona is 15 times as wide. 0: from inside the vapour one sees only its light
};
struct Now {                         // what a frame decides
  double rate = 2997.92458;          // metres light moves per second of demo time: lightRate(scale)
  std::vector<Flash> flash;          // at most LIVE, dead ones left out; the most important first
  f3 glow{1.f, .50f, .17f}; float glowLevel = 0;            // the city's sodium light on the cloud base: colour, and radiance of the base over the old town
  f3 gridFrom; float gridFront = -1; // the failing grid: lamps nearer than gridFront metres to gridFrom are out; the base above follows, late by its own path
  float haze = .10f, rain = .22f;    // light scattered per kilometre by the air below the cloud, and by the rain in its shafts
  float channel = .05f;              // brightness of the channel itself against the light it throws: 1 is physical, and then every twig burns out
  float halo = 0;                    // glow of the air within 12 m of every kink of the channel, which skyAir's table doesn't know. 1 with skyAir; 0 for a world that lights its air by rules of its own
  int vapour = -1;                   // the box of vapour that the camera is in; its strokes must stand in it, too
  float cloudGain = 1;               // brightness of lit cloud against everything else (1: as computed)
  f3 sun{.5f, .5f, .5f}; float sunLight = 0;                // a far light on the clouds: direction towards it, irradiance (daylight, to judge shapes)
  double drift = 0;                  // matter's own clock in seconds, for falling rain (the city in real time); 0 while matter stands still
};
// Adds a physical first return stroke to a groove: soft rise over 3.5 us (a fifth of it at once, so that fronts can be seen),
// peak, then a long glow. x: when it starts at the ground; us: how many seconds of demo time a microsecond is, scale / 1e6
void returnStroke(Groove&, double x, double us, f3 colour = {.80f, .84f, 1.f}, float peak = 1);

inline float climb(double rate, double since) { return float(rate * since / 3); }       // metres the tip has climbed since the stroke began
// Gain for a short, compact flash whose light the eye shall follow from wall to wall: light thins out on its way, this holds it up
// until it has gone reach metres and then lets go. since: seconds since the flash
inline float follow(double rate, double since, float reach = 2600) { double r = rate * std::max(since, 0.); return float((1 + std::min<double>(r, reach) / 300) * std::exp(-std::max(r - reach, 0.) / 700)); }

struct Sky {
  int  add(const Stroke&);                                   // before load(); each one costs about 30 MB of video memory and 0.1 s of loading, an equal one again nothing
  int  vapour(const Vapour&);                                // before load()
  void load();                                               // channels, cloud, light transport: some seconds; nothing of it is kept on disk
  void update(VkCommandBuffer, int slot, const Now&);
  void view(VkCommandBuffer, int slot, const Cam&, int w, int h);
  u64  params(int slot) const;                               // address for shaders: SkyBuf
  f3   at(int stroke, float s, float smooth = 0) const;      // the main channel s metres up from its foot, to ride beside its tip; smooth: average over so many metres up and down, for cameras
  struct Impl; Impl* p = nullptr;
};
}  // namespace sky
