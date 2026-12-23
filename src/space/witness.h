// The countdown, bars 94-104: one real spacecraft a bar, large before the lens, struck by the light of one lightning.
#pragma once
#include "craft.h"
#include <functional>

struct Witness {
  static const int SHOTS = 11;                         // shot i (1..10) is bar 93 + i; bar 101 has two: it begins with shot 11, the telescope from outside
  static int bar(int i) { return i > 10 ? 8 : i; }     // k: bar 93 + k
  static double from(int i) { return 93 + bar(i) + (i == 8 ? .5 : 0); }
  static double to(int i) { return i == 11 ? 101.5 : 94. + bar(i); }
  static double mid(int i) { return (from(i) + to(i)) / 2; }
  struct D3 { double x, y, z; };                       // km, Earth-fixed
  struct View { D3 pos; f3 at, up; float fov, glow, storm, fall; };       // what the space world needs for the sky behind: where, looking in which direction, vertical angle; strength of the airglow and of the stroke on the clouds, how that thins out
  void load(D3 istanbul, D3 moon, const float* moonFrame, D3 sun);      // meshes; moonFrame: the Moon's axes, by columns; the rest needs the space world's own settings, see prepare()
  View view(int i, double t);                          // the camera; while a shot is being prepared a wider one, in the middle of the bar
  bool wants(int i) const { return ready[i]; }
  void prepare(int i, const std::function<void(Frame&)>& draw);          // draw: Space::render. Makes what stands still in a shot: the sky behind and in the mirrors, the light in the craft
  void render(Frame&, int i, u64 sky, const std::function<void(Frame&)>& stars);         // sky: the space world's parameters for this frame
  static std::vector<double> hits(int k);              // when the light arrives in bar 93 + k, bars
private:
  struct Impl; Impl* p = nullptr; bool ready[SHOTS + 1] = {};
};
