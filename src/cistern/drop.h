// Bars 18-22, 80 000 000 000 times slowed: light needs a bar to cross a drop of water of 4.7 mm.
#pragma once
#include "hall.h"

// SLOW MOTION on the way from the drop to the waves: a step on every sixteenth from 21.5 to 22.0
inline double slower(double b) { static const double v[8] = {2e11, 1e12, 5e12, 1e13, 3e13, 5e13, 1e14, 1.5e14}; return v[std::min(std::max(int((b - 21.5) * 16), 0), 7)]; }

struct Drop {
  void load(const Hall&);                             // the stone behind the drop is the hall's
  void inside(Frame&);
  static Cam eye(double bar);                         // its camera, in millimetres from the drop's middle, light goes along x. The flight to Medusa's eye ends in it (Medusa::atTear), so the drop stands on the same place in both pictures
  static float dusk(double bar);                      // where the light ends that came with us over Medusa's face: millimetres along its way, from the drop's middle. Her stone knows it (medusa.glsl) and the stone behind the drop (drop_in.glsl), so that dark comes over both as one edge
  void meet(Frame&, const Frame& own, const Frame& flight, float k);      // 18.0: the flight's picture, which is in hdr, goes over into the drop's own; k: how far, 0 to 1
private:
  // A fan of rays through the drop, per wavelength. The drop is a body of revolution about the direction of the light (x), so
  // everything happens in one half plane (x, distance from the axis). Millimetres.
  struct Seg { f2 p, d; float s, len, n, w; };        // start, direction, optical length up to the start (group index), length, group index, share of the light
  struct Glint { f3 p, c; float s; };                 // where a piece of the surface shows the light source itself, colour and strength, optical length
  struct Spot { f2 c; float r, rim; f3 col; float edge; };                             // a disc of light on the picture, in pixels; r: radius, rim: brighter towards its edge
  static const int NL = 24, NB = 512, CHORDS = 5, EXITS = 4, NS = 1 + CHORDS + EXITS;   // segments of a ray: reflected outside, chords after 0..4 reflections, exits after 0..3
  static const int FW = 2560, FH = 1280;              // the light field, a texture of the half plane
  Aa aa; std::vector<Seg> seg; std::vector<float> b; std::vector<f4> col;
  gpu::Buf segB, bB, colB, par, spots; gpu::Img field, back, dye, away; int skin = 0, relief = 0; gpu::Pipe *cells = nullptr, *spot = nullptr, *grains = nullptr;
  Groove flash, glow, direct; Wave waveFlash, waveGlow;  // the hard front of every note, what follows it, and how long a glint of the source itself stays
  std::vector<f4> dust;                                  // grains in the air: place and size
  std::vector<double> notes; float flashLen = 0;         // when the fronts reach the drop, and how long a flash lasts (seconds)
  void trace();
  void glints(f3 eye, int stepL, int stepB, std::vector<Glint>&) const;                 // eye: from the drop's centre
};
