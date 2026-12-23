// Bars 52-56: three lasers, red, green and blue, in one drop of water. Each short pulse runs from wall to wall and draws a star; on 55.0 all three
// meet in one point, and the light is white. 30 000 000 000 times slowed.
#pragma once
#include "crown.h"

struct Trio {
  static const int NBEAD = 8;
  void load();
  // The drop is the one that hangs over the splash (Crown::ball). With this the picture has the splash's hall behind it, and the splash's camera gets its way up to the drop, 51.3-52
  void hang(Crown&, const Groove& hallGroove);
  void render(Frame&);
  static constexpr double UP = 51.18, OVER = 51.84;          // the camera leaves the rim; from here on this picture lies over the splash's own and takes its place by 51.94
private:
  // One straight piece of a laser's way, in millimetres: the bundle of rays round its middle line, as a Gaussian whose two widths change along the way
  struct Beam { f3 p; float s; f3 d; float len; f3 e; float n; f3 t; int hue; f3 wt, ws; };          // start, optical length up to there, direction, length; colour times strength, index, direction across the beam in its plane, which laser; variance across it (in its plane, and square to that) at the way l: x + y l + z l^2
  struct Thread { f3 p; float s; f3 d; float w; };   // one of the TH fine rays that make up a beam: where it crosses the plane at the beam's start, its optical length there, its share of the light
  struct Seg { f2 p, d; float s, len, n, w; };       // the white ball: a fan of rays in a half plane, as in drop.h
  struct Key { double b; float az, el, roll, dist, fov, x, y, lens, expo; };                           // camera: seen from the drop, its distance, the drop's place on the picture (-1..1)
  struct Lamps { f4 at[3]; float size; };            // the three laser lamps behind the drop: where, how bright; how large the lens draws them (radians)
  static const int TH = 24, NL = 3, NB = 1024, CHORDS = 4, EXITS = 4, NS = CHORDS + EXITS, FW = 2560, FH = 1280, GRAINS = 12000;
  std::vector<Beam> in, out; std::vector<Thread> thIn, thOut; std::vector<Seg> seg; std::vector<float> b; std::vector<f4> col;
  Aa aa; gpu::Buf beamB, threadB, segB, bB, colB, par; gpu::Img field, dye, below; gpu::Pipe *cells = nullptr, *grains = nullptr; Groove pulse, flash; Wave wPulse, wFlash;
  f4 bead[NBEAD]; float late[NBEAD];
  Crown* crown = nullptr; const Groove* hallGroove = nullptr; f3 ball, ax[3]; float unit = 1; f3 from[3], way[3];          // the splash's world: metres, the drop's middle, the axes of this scene in it, metres per millimetre; where each laser goes into the drop, and in which direction
  void trace(); void fan(); void spray(); static Cam view(double bar, Key&, float aspect); Cam camera(double t, Key&, float aspect);
  f3 out3(f3 d) const { return ax[0] * d.x + ax[1] * d.y + ax[2] * d.z; } f3 in3(f3 d) const { return {dot(ax[0], d), dot(ax[1], d), dot(ax[2], d)}; }          // a direction of this scene in the splash's world, and back
  Lamps lamps(double t, const Cam&); static float hall(double bar); void lead(double t, Crown::MacroView&);
};
