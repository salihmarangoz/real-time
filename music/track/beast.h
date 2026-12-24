// What bars 24-48 are made of besides the kit: the beast with rougher cords, the floor written apart from it, the gate, chains, steps, and the fall that never arrives.
// A voice that sings is friendly. Here it groans.
#pragma once
#include "kit.h"
#pragma GCC diagnostic ignored "-Wunused-function"                    // sec_24.cpp and sec_32.cpp each use a part of it. After a change here touch both: the Makefile does not know this file
namespace {
constexpr double S = double(S16) / SR;                                // a sixteenth in seconds

// ================================================================ the beast
struct Cords : Throat { double tone = .15, fifth = .95; Cords() { late = .16; det = 40; uni = .85; fold = .8; size = .18; wind = .05; teeth = .1; flat = .3; } };   // every second pulse late: the voice breaks into its own lower octave. tone: how much of the plain note lies under it; fifth: how much of the false fifth is taken out
Cords steady() { Cords c; c.late = .04; c.alt = .92; c.det = 9; c.uni = .5; c.fold = .5; c.chest = .5; c.wind = .02; c.teeth = .05; c.flutter = 0; c.chaos = .001; return c; }   // for what has to be followed by ear
Vowel bite(char c, Vowel v, double z) { auto set = [&](double a, double b, double d) { v.f[0] *= a; v.f[1] = b * z; v.f[2] = d * z; }; if (c == 'b') set(.5, 560, 2200); if (c == 'd') set(.45, 1750, 2700); if (c == 'g') set(.5, 2050, 2250); return v; }   // where the mouth comes from
double punch(double t) { return 1 + 1.3 * std::exp(-t / .009); }

void clearFifth(St& x, const Fn& f, double depth) {                    // the third partial of an F is a C, and a throat likes it better than the note itself. Two narrow gaps follow the voice, at 3 and, because every second pulse comes late, at 1.5 times the note
  for (int c = 0; c < 2; c++) { Svf a, b; for (int i = 0; i < x.n(); i++) { if (i % 16 == 0) { const double q = f(double(i) / SR); a.set(3 * q, 5); b.set(1.5 * q, 5); } a(x[c][i]); double v = x[c][i] - depth * a.bp * a.k; b(float(v)); x[c][i] = float(v - depth * b.bp * b.k); } } }
void chestTone(St& x, const Fn& f, const Fn& env, double level) {      // the plain note an octave up, 175 Hz: what a phone can play of it
  double ph = 0; V y(x.n()); for (int i = 0; i < x.n(); i++) { const double t = double(i) / SR; ph += TAU * 2 * f(t) / SR; y[i] = float(std::tanh(1.8 * (std::sin(ph) + .30 * std::sin(2 * ph + .4))) * env(t)); }
  const double g = level * std::sqrt(rms(x.l) * rms(x.r)) / std::max(1e-6, rms(y)); for (int i = 0; i < x.n(); i++) { x.l[i] += float(g * y[i]); x.r[i] += float(g * y[i]); } }

St roar(const Syl& y, uint64_t seed, const Cords& c, double talk = .7, double sink = .28) {   // one syllable. sink: how far it falls towards its end
  const long n = std::lround(y.len * S16); const double T = double(n) / SR; Cords o = c; o.shade = std::max(o.shade, y.shade); o.in = y.in; o.on = y.c; if (y.rise) o.wind *= 3;
  const Vowel a = vowel(y.v0, o.size), b = vowel(y.v1, o.size), k = bite(y.c, a, o.size), mid = vowel('O', o.size); auto fall = [=](double t) { const double u = t / T; return y.rise ? .80 + .20 * smooth(0, .7, u) : 1 - sink * smooth(.45, 1.05, u); };
  auto note = [=](double t) { return y.f * fall(t); }; auto env = [=](double t) { return y.vel * y.env(t); };
  St x = throat(n, [=](double t) { return note(t) * punch(t) * (y.rate1 ? glide(y.rate, y.rate1, std::pow(t / T, 1.3)) : y.rate); }, [=](double t) { return y.f * punch(t); }, env, [=](double t) { const Vowel v = blend(mid, blend(a, b, smooth(0, .85, t / T)), talk); return y.c == '-' ? v : blend(v, k, .43 * std::exp(-t / .018)); }, o, seed);
  clearFifth(x, note, c.fifth); chestTone(x, note, env, c.tone); fadeEnd(x, 2.5); return x; }
St walled(const St& x, char room, double f, uint64_t seed) {           // the walls around one syllable, cut with it, as Part::say builds them
  St w = wet(x, walls(room, f, seed), 260); const double g = (room == 'h' ? .62 : .48) * std::sqrt(rms(x.l) * rms(x.r)) / std::max(1e-6, rms(w.l)); width(w, [](int) { return .9; }); for (int i = 0; i < w.n(); i++) { const float k = float(g * (1 - smooth(w.n() - 150, w.n() - 4, i))); w.l[i] *= k; w.r[i] *= k; } return w; }

// X: three beats of one breath. It begins as a note, the mouth opens and shuts once, the cords slow down until one hears every pulse, and it sinks from G flat into F, the next downbeat
struct Groan { double s = 4, len = 12; const char *from = "Gb2", *to = "F2"; double slow = .2, when = .3, wide = .55, swell = .55, stop = .35; std::string mouth = "uOaOu"; Cords c; Groan() { c.tone = .4; } };   // slow: pulses at the end against the start, from `when` on; wide: how far the mouth opens; swell: how strong it begins; stop: sixteenths of nothing before the next beat
St groan(const Groan& g, uint64_t seed) {
  const long n = std::lround(g.len * S16); const double T = double(n) / SR, end = 1 - g.stop / g.len; Cords o = g.c; o.on = 'g'; std::vector<Vowel> m; for (char c : g.mouth) m.push_back(blend(vowel('O', o.size), vowel(c, o.size), g.wide));
  auto f = [=](double t) { return glide(hz(g.from), hz(g.to), smooth(.5, end, t / T)); }; auto env = [=](double t) { const double u = t / T; return u >= end || t < 0 ? 0. : (1 - std::exp(-t / .0004)) * mix(g.swell, 1, smooth(0, .34, u)) * (1 - smooth(end - .03, end, u)); };
  St x = throat(n, [=](double t) { return f(t) * punch(t) * glide(1, g.slow, std::pow(clamp((t / T - g.when) / (end - g.when), 0, 1), 1.4)); }, [=](double t) { return f(t) * punch(t); }, env, [=](double t) { const double q = clamp(t / T, 0, .9999) * (m.size() - 1); const int k = int(q); return blend(m[k], m[k + 1], smooth(0, 1, q - k)); }, o, seed);
  clearFifth(x, f, g.c.fifth); chestTone(x, f, env, g.c.tone); fadeEnd(x, 2.5); return x; }

// The fall that never arrives: throats an octave apart sink together, one octave in `period` sixteenths. The lowest fades away under us while another comes in above, so the ground goes on sinking and is always where it was
double bell(double x) { return smooth(-1, 0, x) * (1 - smooth(1, 2, x)); }   // x: octaves above F1
St endless(double len, double period, const Fn& env, const Mouth& mouth, const Cords& c, uint64_t seed) {
  const long n = std::lround(len * S16); const double P = period * S, F1 = hz("F1"), T = len * S; std::vector<St> v(size_t(std::ceil(len / period)) + 2); par(int(v.size()), [&](int j) {
    const double a = std::max(0., (j - 2) * P), b = std::min(T, (j + 1) * P); if (b - a < .02) return; auto X = [=](double t) { return j - (t + a) / P; }; auto f = [=](double t) { return F1 * std::pow(2., X(t)); };
    v[j] = St(n); add(v[j], throat(long((b - a) * SR), f, f, [=](double t) { return env(t + a) * std::pow(bell(X(t)), .7); }, [=](double t) { return mouth(t + a); }, c, seed + j), long(a * SR)); });
  St y(n); for (auto& q : v) if (q.n()) add(y, q, 0); return y; }
St endlessFloor(double len, double period) {                           // the same as a sine, kept between 28 and 80 Hz
  const long n = std::lround(len * S16); const double P = period * S, F1 = hz("F1"); V y(n); for (int j = 0; j < int(std::ceil(len / period)) + 2; j++) { double ph = 0; for (long i = 0; i < n; i++) { const double x = j - double(i) / SR / P, w = smooth(-.75, -.1, x) * (1 - smooth(.35, .95, x)); y[i] += float(w * std::tanh(1.5 * std::sin(ph))); ph += TAU * F1 * std::pow(2., clamp(x, -1.5, 2)) / SR; } } return St(y); }

// Something passes at 11 m/s. It holds one note; that it is G flat while it comes and F once it goes is only its speed (a semitone of 16/15 is 1/31 of the speed of sound there and back)
St passing(const St& src, double t0, double nearest, double side) {    // src: at rest; nearest (m) at second t0; side -1: from the left to the right
  const double beta = 1 / 31., v = beta * 343; const int n = src.n(); std::vector<double> D(n + 1); double x = 0; for (int i = 0; i <= n; i++) { const double d = v * (double(i) / SR - t0), R = std::sqrt(d * d + nearest * nearest); D[i] = x; x += 1. / SR / (1 + beta * d / R); }
  St y = warp(src, [&](double t) { return D[std::min(n, int(t * SR))]; }); Svf lp[2]; for (int i = 0; i < n; i++) { const double d = v * (double(i) / SR - t0), R = std::sqrt(d * d + nearest * nearest), g = std::pow(nearest / R, .8), pan = side * d / R; if (i % 32 == 0) for (auto& q : lp) q.set(700 + 9000 * g * g, .6); lp[0](y.l[i]); lp[1](y.r[i]); y.l[i] = float(lp[0].lp * g * std::cos((.8 * pan + 1) * PI / 4) * 1.414); y.r[i] = float(lp[1].lp * g * std::sin((.8 * pan + 1) * PI / 4) * 1.414); }
  return y; }

// ================================================================ on the score: every word brings its light into the picture (event `wob`, curve `growl`)
void light(Part& p, int bar, double s, double len, const Fn& e) { const long a = p.at(bar, s); for (long i = 0; i < std::lround(len * S16) && a + i < p.n(); i++) if (a + i >= 0) p.light[a + i] = std::max(p.light[a + i], float(e(double(i) / SR))); }
void speak(Part& p, int bar, const Syl& y, const Cords& c, double talk = .7, double sink = .28) {
  const uint64_t id = uint64_t(bar * 100 + y.s * 4); p.event("wob", bar, y.s, y.vel, y.f, y.len); light(p, bar, y.s, y.len, [=](double t) { return y.vel * y.env(t); });
  p.put("growl", bar, y.s, -1, [=] { return roar(y, id, c, talk, sink); }); if (y.room) p.put("rooms", bar, y.s, 5, [=] { return walled(roar(y, id, c, talk, sink), y.room, y.f, id); }); }
void groan(Part& p, int bar, const Groan& g) {
  const uint64_t id = uint64_t(bar * 100 + 50); const double T = g.len * S, end = 1 - g.stop / g.len; light(p, bar, g.s, g.len, [=](double t) { const double u = t / T; return u >= end ? 0. : mix(g.swell, 1, smooth(0, .34, u)); });
  static const int at[] = {4, 6, 9, 11, 13, 16}; for (int k = 0; k < 5; k++) if (at[k] >= g.s && at[k] < g.s + g.len) p.event("wob", bar, at[k], .6 + .1 * k, hz(g.from), at[k + 1] - at[k]);
  p.put("growl", bar, g.s, -1, [=] { return groan(g, id); }); p.put("rooms", bar, g.s, 5, [=] { St w = walled(groan(g, id), 'h', hz(g.from), id); for (int i = 0; i < w.n(); i++) { const float k = float(mix(.25, 1.25, smooth(0, .9, double(i) / w.n()))); w.l[i] *= k; w.r[i] *= k; } return w; }); }   // the hall comes in with it
// The floor is written apart from the beast, because it stays when the beast is silent. "0+6F1 6+10Gb1>F1:.8": position + length, note, > the note it sinks to in its last 40 %, : strength
void ground(Part& p, int bar, const std::string& line) {
  std::istringstream in(line); std::string w; while (in >> w) {
    double v = 1; if (size_t k = w.find(':'); k != std::string::npos) { v = std::stod(w.substr(k + 1)); w = w.substr(0, k); } size_t n; const double s = std::stod(w, &n); w = w.substr(n + 1); const double len = std::stod(w, &n); w = w.substr(n); std::string to; if (size_t k = w.find('>'); k != std::string::npos) { to = w.substr(k + 1); w = w.substr(0, k); }
    p.sub(bar, s, len, hz(w), v); if (to.empty()) continue;
    const double N = std::ceil(.4 * len / .125); for (int k = 1; k <= N; k++) { const double u = k / N; p.sub(bar, s + .6 * len + .4 * len * u - .125, k == N ? .125 : 64, glide(hz(w), hz(to), smooth(0, 1, u)), v * .7); } } }
// A bus of its own instead of the kit's `growl`, `rooms`, `iron`: another equaliser and width, but the kit's bow before the hits. chest: a kick takes what lies below 260 Hz a little longer
void treat(Part& p, const char* from, const char* to, std::vector<Bq> eq, double wide, bool chest, const V& g, const V& low) {
  St x = p.bus(from); scale(p.bus(from), 0); for (auto& q : eq) run(x, q); if (wide) { Bq a = Bq::bell(900, .6, wide); for (int i = 0; i < x.n(); i++) { const float m = (x.l[i] + x.r[i]) / 2, d = float(a((x.l[i] - x.r[i]) / 2)); x.l[i] = m + d; x.r[i] = m - d; } }
  if (chest) for (int c = 0; c < 2; c++) { Lr4 lo(260, false), hi(260, true); for (int i = 0; i < x.n(); i++) x[c][i] = float(lo(x[c][i]) * low[i] + hi(x[c][i])); } mul(x, g); add(p.bus(to), x, 0); }

// ================================================================ iron and stone
St press(St x, double drive) { for (int c = 0; c < 2; c++) at8(x[c], [=](double v) { return std::tanh(drive * v); }); return x; }
St stone(double size, double hard, uint64_t seed, double f0 = 1200, double f1 = 5200, double sand = .02) { auto m = slab(); for (auto& k : m) { k.f /= size; k.tau *= size; } St y = strike(m, .3 * size, seed, hard), d = grit(.14, sand, seed + 1, f0, f1); d.l.resize(y.n()); d.r.resize(y.n()); add(y, d, 0, .5); fadeEnd(y, 5); return norm(y); }
St slam(double seconds, uint64_t seed, double hard = .5) {             // the iron door of the hall falls shut, on F: a low plate, the frame, the latch
  auto G = gate(); for (int i : {1, 3, 4, 6, 7, 8}) G[i].a *= .2; St a = strike(G, seconds, seed, hard), o(a.n()); add(o, norm(a), 0, .7); auto m = slab(); for (auto& k : m) { k.f *= .55; k.tau *= 2.2; } add(o, norm(strike(m, std::min(seconds, .5), seed + 1, .7)), 0, .8);
  St l = strike(gate(), .12, seed + 2, 1); fadeEnd(l, 60); add(o, norm(l), long(.021 * SR), .25); o = press(o, 1.8); fadeEnd(o, 30); return norm(o); }
St creak(double seconds, const Fn& rate, const Fn& env, uint64_t seed) {   // the gate turns on its hinges: the beast's pulses on iron instead of a throat
  const int n = int(seconds * SR); St y(n); Rng r(seed); const auto& G = gate(); std::vector<Mode> m; for (size_t i = 0; i < G.size(); i += i < 10 ? 1 : 3) { Mode q = G[i]; q.tau = std::min(q.tau * .35, .16); if (i < 3) q.a *= .2; m.push_back(q); } double t = 0; for (int k = 0; t < seconds; k++) {
    const double e = env(t); if (e > .001) for (auto& q : m) { const double a = e * q.a * r.in(.35, 1) * (k & 1 ? .6 : 1) / std::sqrt(1 + std::pow(q.f / (700 + 5000 * e), 2)); Ring g{q.f * (1 + .012 * (e - .5)), q.tau, a, r.u() * 6.28, 2e-4}; ring(y.l.data(), n, t * SR, g, 1 - .6 * q.pan); g.ph += q.pan; ring(y.r.data(), n, t * SR, g, 1 + .6 * q.pan); }
    t += 1 / std::max(3., rate(t)) * r.in(.8, 1.22); }
  y = press(norm(y), 2.6); run(y, Bq::hp(170, .7)); run(y, Bq::lp(7000, .6)); return norm(y); }
St bowed(const std::vector<std::pair<double, double>>& notes, double seconds, const Fn& env, uint64_t seed) {   // iron under a bow (Hz, level): the partials of a free bar out of noise, narrow as a whistle, and the bow shudders
  const int n = int(seconds * SR); St y(n); static const double PA[7][2] = {{1, 1}, {1.0042, .8}, {2.02, .34}, {2.76, .30}, {4.07, .15}, {5.40, .12}, {8.93, .05}};
  for (size_t k = 0; k < notes.size(); k++) for (auto& q : PA) for (int c = 0; c < 2; c++) { Rng z(seed + k * 100 + c * 10 + uint64_t(q[0] * 7)); Svf a; a.set(notes[k].first * q[0], 110 + 50 * q[0]); Svf b = a; for (int i = 0; i < n; i++) { a(z.b()); b(a.bp * a.k); y[c][i] += float(b.bp * b.k * q[1] * notes[k].second * 12); } }
  Rng w(seed + 9); double sh = 0, to = 0; for (int i = 0; i < n; i++) { if (i % 1500 == 0) to = w.in(.35, 1.2); sh += (to - sh) * .002; const float e = float(env(double(i) / SR) * sh); y.l[i] *= e; y.r[i] *= e; } return norm(press(y, 1.4)); }
St chain(double vel, uint64_t seed) {                                  // iron links, dropped: they stand where the hats stood, lower, heavier, never the same
  St y(int(.16 * SR)); Rng r(seed); const auto& G = gate(); const int links = 3 + int(3 * vel + r.u()); double t = 0; for (int k = 0; k < links; k++) { const double z = r.in(2., 3.4), a = std::pow(.72, k) * r.in(.6, 1), pan = r.b() * .6; for (size_t i = 10; i < G.size(); i += 4) { const double f = G[i].f * z * r.in(.99, 1.01); if (f > 9000) break; Ring g{f, r.in(3.5, 8) / f, a * G[i].a, r.u() * 6.28, 4e-5}; ring(y.l.data(), y.n(), t * SR, g, 1 - pan); ring(y.r.data(), y.n(), t * SR, g, 1 + pan); } t += r.in(.006, .022); }
  add(y, grit(.06, .012, seed + 1, 1800, 7000), 0, .25 * peak(y)); y = press(norm(y), 2); run(y, Bq::hp(700, .7)); run(y, Bq::lp(7500, .7)); fadeEnd(y, 5); return norm(y, vel); }
}
