// The music as data: tempo, events, curves. And light as data: what a source emitted (Groove) and how that looks at a
// distance in one frame (Wave).
#pragma once
#include "gpu.h"
#include "math.h"
#include <map>
#include <string>
#include <vector>

namespace mus {
const int SR = 48000, SPB = 20516;                                  // sample rate, samples per beat
inline double beat(double b) { return b * SPB / SR; }               // beats -> seconds
inline double bar(double b) { return beat(b * 4); }                 // bars -> seconds (bar(32.25) is bar 32, beat 1)
inline double bars(double t) { return t / bar(1); }
const double END = 120 * 4.0 * SPB / SR;
const double WARNING = 3;                                           // seconds of black before the film, with a word about its flashing light: there t runs from -WARNING to 0

struct Event { double t; float vel, pitch, dur; };
bool load(const std::string& path);                                 // music/out/events.txt; without it a stand-in pattern is made
const std::vector<Event>& events(const std::string& track);
float curve(const std::string& name, double t, float missing = 0);
float pulse(const std::string& track, double t, float decay);       // sum of vel * exp(-(t - t_event) / decay)
double since(const std::string& track, double t, int* index = nullptr, Event* e = nullptr);   // time since the last event, 1e9 if none
double needle(double t);                                            // where the tape is (seconds of the piece) at demo time t: t itself, except during the tape gestures of the music
}  // namespace mus

const double C0 = 299792458.;                                       // m/s
inline double lightRate(double scale) { return C0 / scale; }        // metres light moves per second of demo time at time scale 1 : scale

// The emission of a source over light time x, in seconds of demo time, RGB: the groove of a record. Normally the needle is
// at x = t. When the light is scratched, the needle moves differently; the groove stays.
struct Groove {
  double x0 = 0, dx = .0005; std::vector<f3> e; std::vector<double> S;    // S: running integral, 3 per sample
  void init(double a, double b, double step = .0005) { x0 = a; dx = step; e.assign(size_t((b - a) / step) + 2, f3()); }
  // one flash that starts at x: rises over rise seconds, holds, then falls off with the time constant tail
  void flash(double x, f3 c, double rise, double hold, double tail);
  template <class F> void add(double a, double b, F f) {            // f(x) -> f3, added between a and b
    for (long i = std::max(0l, long((a - x0) / dx)); i < long(e.size()) && x0 + i * dx < b; i++) { f3 v = f(x0 + (i + .5) * dx); if (std::isfinite(v.x + v.y + v.z)) e[i] += v; else bad(x0 + i * dx); } }
  static void bad(double x);                                        // one NaN would black out everything after it: such a sample is left out and reported
  void done();                                                      // call after the last flash or add
  void integral(double x, double out[3]) const;                     // of the emission from x0 to x
  f3 mean(double a, double b) const;                                // average emission between a and b, for exposure
};

// What a source looks like in one frame, as a function of distance: F(f) = integral over 0..f of the emission seen at
// optical distance f, averaged over the shutter. Shaders read it with waveMean() in shaders/common/light.glsl.
struct Wave {
  static const int N = 16384; gpu::Img img; gpu::Buf up; float range = 0;
  void init();
  // needle x (seconds), its movement while the shutter is open (seconds), metres of light travel per second, farthest distance needed
  void update(VkCommandBuffer, int slot, const Groove&, double x, double motion, double rate, float range);
};
struct WaveRef { int tex; float inv; };                             // matches struct Wave in light.glsl
inline WaveRef ref(const Wave& w) { return {w.img.s, float(Wave::N - 1) / w.range}; }
