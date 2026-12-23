// The hall itself: geometry, materials, the echo of light, shadows, and the standard picture. The parts of the world
// (cistern.cpp and its modules) decide per frame what the source does and where the camera is.
#pragma once
#include "../core/aa.h"
#include "../core/world.h"
#include "geometry.h"

// matches Params in shaders/cistern/scene.glsl (scalar layout)
struct Params {
  f3 pos, fwd, right, up; float tx, ty; f3 L; float dark; WaveRef wave; u64 rec; int tlas, w, h, spare, frame; int texA[4], texB[4]; float tile[4];
  int shadow, shadowM, ir, irDist, irDir, echo, noise, gobo, goboDelay, open; float motion; float fog, falloff, srcGain, srcRadius, matter, giGain, rainGain, waterMeshR, exposure;
  u64 drips; int nDrips; float dripTail, dripLong, dropR; f3 dripA, dripB; f3 dropP; WaveRef well; u64 tiles; float lensR, lensF; f4 glint; int mistTex; f4 splash; float waves;      // dropP: where the drop of radius dropR is; well, tiles: rain.glsl; lensR: radius of the aperture, lensF: focus; glint: position and strength of the one point that glints on every call
  f3 storm;                                       // clouds in the well's mouth (scene.glsl)
  f3 echoTint; float dusk, dripLast; f3 dripStar; float dripRow; f4 lens; int bare; float bed, night; f3 lid; f2 lidAge;      // as in scene.glsl
};
struct Dust {                                     // light made of points (motes.h). gain: how much more of the light they throw than the fog's share, 0: none; many: motes per cubic metre; lens: aperture in metres, focus: where it is sharp; tail: how far the light has gone on when a mote is dark again, metres; only light that is new makes them shine; see: what is fainter on the picture is left out
  float gain = 0, many = 3000, lens = .02f, focus = 1e4f, tail = 1.2f, see = .003f, grain = .4f, most = 70, blaze = .5f, near = .3f, rich = 2, web = 1;      // grain: how many points at most to a pixel per metre of depth: far away only the bright ones count; most: largest disc in pixels; blaze: 0 all motes are equal, 1 a few are forty times as bright; near: nearer ones than this fade away; rich: bright points lose their colour, so they wear that of the light to this power (an ember is red enough); web: how big its threads are
};
struct View {                                     // what a shot decides
  Cam cam, cam0;                                  // cam0: when the shutter opened
  double scale = 13e6;                            // how many times slowed; light moves C0 / scale metres per second of demo time
  double shown = 0;                               // the TIME on the screen, where the needle runs with it (24-31): then scale stays, the needle counts seconds at 1 : 13 000 000
  double needle = 0, needle0 = 0;                 // position in the groove (seconds of light time) now and when the shutter opened; normally the demo time
  float srcY = 1.6f;                              // height of the source over the water; above .5 the echo baked for 1.6 m is used, below the one for .035 m
  float exposure = 1, fog = .010f, falloff = 1.05f, echo = 6, matter = 0, srcRadius = .012f, srcGain = 1, dropR = 0, rainGain = 0, waves = 1;      // falloff: light falls with r^-falloff instead of r^-2, which keeps far and near on film; echo: gain of the bounced light; matter: time of the ripples; dropR: radius of the water drop drawn around the source, 0 none; rainGain: extra light on drops seen from the side
  f4 glint{0, 0, 0, 0}; f3 storm{0, 0, 0};        // glint: position, strength; storm: clouds in the well's mouth (scene.glsl)
  f4 splash{0, 0, 0, 0};                          // one drop that fell: x, z, seconds since then, strength (0 none)
  float dusk = 0;                                 // > 0: the lamp has gone out, and the dark has come so many metres (scene.glsl)
  float range = 260;                              // how far the light tables reach, in metres; a slow light needs a short, fine one
  f3 star{20, 1, 1.3f};                           // lamps that go on in a row: how bright each is then, how bright it stays, its radius in pixels at least
  f2 pulse{1.1f, .12f};                           // their light: metres until it has sunk, and what stays after that
  float detail = 1;                               // a long lens needs the fine meshes farther away: distances count this much
  f3 echoTint{.60f, .86f, 1.22f};                 // colour of the bounced light
  bool open = false, bare = false;                // the camera sees through the vaults; bare: and the water mirrors nothing, or it would show them
  float bed = 1;                                  // how much of the cistern's floor one sees through the water
  float night = 0;                                // how much one makes out of the hall where no light has come yet
  f3 lid{0, 0, 0}; f2 lidAge{0, 0};               // a lid over the lamp that opens in three steps: sines of how high its light goes (0: no lid); light older than lidAge.x metres left under the first, older than lidAge.y under the second
  Dust dust;
  Look look;
};
struct Hall {
  cis::Scene sc; Aa aa; gpu::Img mist; gpu::Img texA[3], texB[3], noise, shadow, shadowM, echo, ir[2], irDist[2], irDir[2]; gpu::Tlas tl, tlFar; Wave wave; gpu::Buf recs, params, counter;
  std::vector<gpu::Accel> bl[3]; std::vector<gpu::Buf> keep; std::vector<std::pair<int, int>> lmAt; int lmH = 0; float shadowY = -1;
  static const int LMW = 2048, BINS = 48, IRL = BINS / 4, ROWS = 3600;         // as in scene.glsl
  void load(); void textures();
  // everything that must happen before a picture of the hall: light tables, shadows, acceleration structure (plus extra instances). Fills p;
  // change it if needed and hand it over with put(), which returns the address a shader takes as ParamBuf.
  void prepare(Frame&, const View&, const Groove&, Params& p, const std::vector<gpu::Inst>& extra = {});
  u64 put(Frame&, const Params& p);
  void draw(Frame&, u64 params, float exposure, const char* variant = "main");             // the standard picture with antialiasing: cistern/<variant>.comp and <variant>_edge.comp
  std::vector<gpu::Inst> instances(f3 eye, bool far, float detail = 1);
private:
  void geometry(); void lights();
};
