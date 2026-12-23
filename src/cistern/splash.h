// The drop (bars 32-40): the splash as a lens. One picture shows cause and effect: a crown of water four centimetres high, a lamp under it, and behind it the hall over which its light runs. On every snare the water jumps to its
// next shape, and the new net of light spreads inside the old one at the speed of light.
#pragma once
#include "crown.h"

struct Splash {
  void load(Hall&, Crown&);
  void render(Frame&);
private:
  static const int MIPS = 6, ENV = 768, FINE = 5;       // FINE: so many shapes are seen beside their light and have finer maps; ENV: size of the map of the hall around the splash
  struct State { WaterMesh m; gpu::Tlas ts; f3 lamp, lo{1e9f}, hi{-1e9f}; float box = 0; };          // lo, hi: the crown and its drops
  struct Water { u64 v, i; f3 lamp; float box; f3 lo, hi; int tlas, env; float srcR, srcGain, milk, gloss, rim, hit; f4 rip; };          // matches Water in splash.glsl
  struct Close { float lamp = 1, milk = 1, gloss = 1, rim = 1, hit = 0, radius = .0012f; bool on = true; f4 lens{2.3f, 1, 1.15f, 0}; };          // how the splash itself looks in a shot; on: it is in the picture at all
  struct Shot { double b0, b1; std::function<void(float, double, View&, Close&)> f; };          // (u in 0..1, seconds, out)
  struct Jump { double t; int state; };
  Hall* hall = nullptr; Crown* crown = nullptr; std::vector<State> states; std::vector<Shot> shots; gpu::Img fine, gobo, env, when; gpu::Buf par, whenUp; std::vector<Jump> jumps, lastJumps; Groove light, last;          // jumps: when the water jumps to which shape, in light time; light: what the lamp plays; last, lastJumps: both for bar 39, where the light is scratched; fine, gobo: what each shape throws, a map of the upper hemisphere each (gobo() in shade.glsl): up to 36, and from the shape of then on
  void script(); void emission(); Groove star(double bar) const; void project(Frame&, const View&, const std::vector<Jump>&, Params&); static std::string cache(int res, int n, const std::string& id); void maps(gpu::Img&, int res, int n, int first, const std::string& file); void bake(const std::string& cache, int res, int n);
};
