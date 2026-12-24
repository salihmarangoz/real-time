// Bars 88-104: the edge of space and the countdown. One lightning, and what its light meets on the way to the Moon.
// 88.0 the storm is cut off; it goes on under the ice, dull. 88.3, 90.0, 92.0 the red ring opens overhead: a chord without attack, and one step higher each time
// 91-92 sprites: torn air, far away | 93.0 the stroke | 94-102 every bar is dark until its light arrives, then one body rings: a sheet, a box in foil, a hollow ball, a ball of brass, a bell, twelve wires, a net, four rings, glass. Every body is cast to the chord
// The ground gives way on every X (beat 1 of odd bars), falls by a third, and lands with the light. On 103.1 it gives way once more; it never lands
#include "kit.h"

namespace {
constexpr double S = double(S16) / SR;                                // a sixteenth in seconds; positions are sixteenths since 88.0 where no bar is named
long smp(double s) { return std::lround(s * S16); }
constexpr double pos(int bar, double s = 0) { return (bar - 88) * 16 + s; }
template <class G> void shape(St& x, G g) { for (int i = 0; i < x.n(); i++) { const float k = float(g(double(i) / SR)); x.l[i] *= k; x.r[i] *= k; } }   // g(seconds)
void cut(St& x, long a, int f = 72) { for (long i = std::max(0l, a - f); i < x.n(); i++) { const float g = i < a ? float((a - i) / double(f)) : 0; x.l[i] *= g; x.r[i] *= g; } }

// ================================================================ the light. One flash of eight strokes 53.4 ms apart; TIME halves on every bar and pulls them together: the same law as Witness::hits in src/space/witness.cpp
std::vector<double> arrivals(int bar) { static const double first[11] = {0, 8, 10, 8, 10, 8, 8, 4, 0, 0, 8}; const int k = bar - 93; std::vector<double> v; if (k < 1 || k > 10) return v; for (int j = 0; j < 8; j++) if (const double s = first[k] + j * 1024. / (1 << k); s < 16 - 1e-6) v.push_back(s); return v; }

double light(double s) {                                                // how bright the witness is at sixteenth s, 0 .. 1: a hard flash and a glow, shorter from bar to bar (FAST and SLOW in witness.cpp)
  static const double FAST[11] = {0, .05, .05, .05, .05, .05, .05, .05, .04, .03, .025}, SLOW[11] = {0, .42, .42, .42, .42, .42, .42, .24, .15, .10, .07}; const int b = 88 + int(s / 16); if (b < 94 || b > 103) return 0; double e = 0;
  for (double h : arrivals(b)) if (const double x = (s - pos(b, h)) * S; x >= 0) e = std::max(e, (1.4 * std::exp(-x / (.4 * FAST[b - 93])) + .6 * std::exp(-x / FAST[b - 93]) + .4 * std::exp(-x / SLOW[b - 93])) / 2.4); return e; }

// ================================================================ bodies. A body is its modes; no body is perfectly round, so every mode is a pair a little apart: one leans to the left, one to the right. It is struck in the middle and then opens
struct M { double f, t, a, rise = 0; };                                // Hz, seconds to -60 dB, level, seconds until it has woken up
St struck(const std::vector<M>& m, double sec, uint64_t seed, double corner, double split, double open = .35, double bend = 0, double settle = .04) {   // corner: Hz, how hard the blow is; split: distance of the pair
  const int n = int(sec * SR), J = 12; std::vector<St> part(J);
  par(J, [&](int j) { St& y = part[j] = St(n); for (size_t i = j; i < m.size(); i += J) { const M& q = m[i]; if (q.f > 18000) continue; Rng r(seed * 1009 + i); const double soft = 1 / (1 + std::pow(q.f / corner, 2)), d = split * r.in(.4, 1.6); const bool side = r.u() < .5;
    for (int k = 0; k < 2; k++) { const Ring g{q.f * (1 + (k ? d : -d)), q.t / 6.91 * r.in(.8, 1.1), q.a * soft * (k ? r.in(.5, 1) : 1), r.in(-.3, .3), std::max(2e-5 + .06 / corner, q.rise), bend, settle}; const bool left = (k == 0) == side; ring(y.l.data(), n, 0, g, left ? 1 : open); ring(y.r.data(), n, 0, g, left ? open : 1); } } });
  St y(n); for (auto& q : part) add(y, q, 0); lowMono(y, 140); return y; }
St pressed(St y, double drive) { y = norm(y); for (int c = 0; c < 2; c++) at8(y[c], [=](double v) { return std::tanh(drive * v); }); return norm(y); }
St dense(St y, double k, double ms = 70) {                               // what follows the blow comes up by the k-th part of what it is below it. One slow gain for everything, so a chord stays a chord (a tanh would grind it)
  y = norm(y); Env e(.4, ms); const int n = y.n(), A = 48; V g(n + A); for (int i = 0; i < n; i++) g[i] = float(std::pow(std::max(e(std::max(std::abs(y.l[i]), std::abs(y.r[i]))), .02), -k)); for (int i = 0; i < n; i++) { const float q = std::min(g[i], g[std::min(n - 1, i + A)]); y.l[i] *= q; y.r[i] *= q; } return norm(y); }
St flash(St y, double keep, double fast = .05) { shape(y, [=](double t) { return keep + (1 - keep) * std::exp(-t / fast); }); return norm(y); }       // a hard flash, then the glow
using Tuned = std::vector<std::pair<const char*, double>>;
void cast(std::vector<M>& m, const Tuned& notes, double t60, double fall, double gain = 1) { for (auto [q, a] : notes) m.push_back({hz(q), t60 * std::pow(100 / hz(q), fall), a * gain}); }   // the modes a founder has brought to the chord

// The stroke itself, very close: a channel is crooked, each piece of it explodes on its own and arrives at its own moment, one N-wave each
St crack(double sec, int pieces, double spread, double w0, double w1, uint64_t seed) {
  const long N = long(sec * SR) * OS; V x[2] = {V(N), V(N)}; Rng r(seed);
  for (int i = 0; i < pieces; i++) { const double u = r.u(), t = i ? spread * std::pow(u, 2.2) : 0, w = w0 * std::pow(w1 / w0, r.u()) * (1 + 2 * u), a = (i ? r.in(.25, 1) * std::exp(-2.2 * u) : 1.4) * (r.u() < .5 ? -1 : 1), pn = .8 * r.b() * std::min(1., t / .004); const long i0 = long(t * SR8), L = long(w * SR8), e = std::max(4l, L / 14);
    for (long k = 0; k < L && i0 + k < N; k++) { const double q = double(k) / L, v = a * (1 - 2 * q) * std::min({1., double(k) / e, double(L - k) / e}); x[0][i0 + k] += float(v * (1 - pn)); x[1][i0 + k] += float(v * (1 + pn)); } }
  St y; for (int c = 0; c < 2; c++) { for (auto& v : x[c]) v = std::tanh(.8f * v); y[c] = down8(x[c]); } run(y, Bq::hp(180, .7)); return norm(y); }
// it is always the same stroke, but time comes back: eight times slower in 94, a little faster on every cut, and as it really is in 103
St stroke(int bar) { const double slow = std::pow(2., (103 - std::max(94, bar)) / 3.); St x = crack(.05, 40, .012, .0002, .0012, 93); x.l.resize(size_t(.05 * SR * slow) + 64); x.r.resize(x.l.size()); St y = warp(x, [=](double t) { return t / slow; }); fadeEnd(y, 4); return norm(y); }
// noise that lives only as long as something shakes: wires, crystals, air
St hiss(double sec, double lo, double hi, double rise, double fast, double slow, double rest, uint64_t seed) {
  St y(int(sec * SR)); for (int c = 0; c < 2; c++) { Rng q(seed * 7 + c); for (int i = 0; i < y.n(); i++) { const double t = double(i) / SR; y[c][i] = float(q.b() * (std::exp(-t / fast) + rest * std::exp(-t / slow)) * (1 - std::exp(-t / rise))); } run(y[c], Bq::hp(lo, .7)); run(y[c], Bq::hp(lo, .6)); run(y[c], Bq::lp(hi, .7)); } return norm(y); }

// 94: a sheet of metal as large as a room. A few low modes sing, a thousand others wake up one after the other, the high ones last: it flashes late. And it sways
St panel(double sec) {
  std::vector<M> m; cast(m, {{"Gb1", .5}, {"Db2", .6}, {"Gb2", 1}, {"Db3", .8}, {"Gb3", .5}, {"Bb3", .4}, {"Db4", .8}, {"Gb4", .3}, {"Db5", .25}}, 4, .25);
  Rng r(94); for (int i = 0; i < 2200; i++) { const double f = 300 + 15500 * std::pow(r.u(), 1.45); m.push_back({f, 3.2 * std::pow(500 / f, .30), .095 * r.in(.2, 1) * std::pow(f / 800, -.22), .0008 * std::pow(f / 300, 1.45)}); }
  St y = struck(m, sec + .02, 94, 9000, .002, .3, .035, .05); y = warp(y, [](double t) { return t + .00050 * std::sin(TAU * 4.7 * t) * smooth(0, .15, t); }); shape(y, [](double t) { return 1 + .22 * std::sin(TAU * 4.7 * t + 1) * smooth(.05, .3, t); }); y.l.resize(size_t(sec * SR)); y.r.resize(size_t(sec * SR)); return pressed(dense(y, .3), 1.2); }

// the golden skin of a satellite: it buckles in a thousand places and goes on crackling while it settles
St foil(double sec, double dens, uint64_t seed) {
  const int n = int(sec * SR); St y(n); Rng r(seed); double t = 0;
  while (true) { t += -std::log(1 - r.u()) / (dens * (std::exp(-t / .05) + .15 * std::exp(-t / .22) + .008)); if (t >= sec) break; const double big = std::pow(r.u(), 5), p = .9 * r.b(); const int c = 1 + int(9 * big);
    for (int k = 0; k < c; k++) { const double f = 1500 * std::pow(6.5, r.u()), at = (t + .004 * k * r.u()) * SR; const Ring g{f, (.6 + 2.2 * r.u() * r.u()) / f, (.12 + big) * (k ? .6 : 1), r.u() * TAU, 2e-5}; ring(y.l.data(), n, at, g, 1 - p); ring(y.r.data(), n, at, g, 1 + p); } }
  return norm(y); }

// 95: a house of cells and foil: dull and hollow. Whatever is loose in it knocks once in every swing of its lowest mode, until the swing is too small
St box(double sec) {
  std::vector<M> m; cast(m, {{"Eb2", .9}, {"Bb2", .5}, {"Eb3", 1}, {"Bb3", .7}, {"Eb4", 1}, {"Gb4", .5}, {"Bb4", .4}, {"Eb5", .4}, {"Db5", .2}}, .7, .3);
  Rng r(95); for (int i = 0; i < 160; i++) { const double f = 190 * std::pow(26., (i + r.u()) / 160); m.push_back({f, .26 * std::pow(300 / f, .35), .26 * r.in(.2, 1) * std::pow(f / 300, -.25)}); }
  St y = pressed(dense(struck(m, sec, 95, 3500, .004), .3), 1.3), z(y.n()); for (int k = 0; k < 40; k++) { const double t = (k + .3) / hz("Eb2"), e = std::exp(-t / .17) - .09; if (e < 0) break; for (int j = 0; j < 7; j++) { const double f = 700 * std::pow(8., r.u()), p = .8 * r.b(), at = (t + .0022 * r.u() * r.u()) * SR; const Ring g{f, r.in(1.5, 5) / f, e * r.in(.2, 1), r.u() * TAU, 3e-5}; ring(z.l.data(), z.n(), at, g, 1 - p); ring(z.r.data(), z.n(), at, g, 1 + p); } }
  add(y, norm(z), 0, .6); add(y, foil(sec, 3600, 95), 0, .5); return pressed(y, 1.2); }

// 96: a hollow ball the size of a hand. A thin shell has a dozen modes within less than an octave: no note, a cluster. Six rods stand out of it and tremble. (Ratios: a spherical membrane with some stiffness, Poisson .33)
St ball(double sec) {
  static const double L[] = {1, 1.191, 1.272, 1.320, 1.361, 1.405, 1.458, 1.525, 1.610, 1.713, 1.838, 1.985, 2.368, 2.9, 3.98, 5.299, 6.69, 8.108, 9.538, 10.975, 12.4, 13.9}, ROD[] = {1, 6.267, 17.548, 34.386, 56.843, 84.914};
  std::vector<M> m; Rng r(96); for (int i = 0; i < 22; i++) for (int k = 0; k < 3; k++) for (int o = 0; o < 2; o++) m.push_back({hz("Gb3") * (1 + o) * L[i] * (1 + .007 * k * r.b()), (o ? 2 : 3.4) / (1 + .04 * i), (o ? .35 : 1) * (i ? .55 : 1) * r.in(.5, 1) * std::pow(1 + i, -.1)});
  for (int k = 0; k < 6; k++) for (int j = 1; j < 6; j++) m.push_back({hz("Eb2") / 6.267 * ROD[j] * (1 + .02 * r.b()), .55 / j, .22 / j});
  St y = struck(m, sec, 96, 9000, .0018, .3); St in = y; shape(in, [](double t) { return std::exp(-t / .12); }); St sky = room(in, [](double) { return .05; }, 1.4, [](double) { return 9000.; }, 96); add(y, norm(sky), 0, .35 * peak(y)); return pressed(dense(y, .3), 1.2); }

// 97: four hundred kilos of brass, a solid ball. Its two lowest modes stand 1.06 apart: 16/15, the shadow that every note of this piece has. (Ratios: the elastic sphere, Poisson .35.) It was made to send light back to where it came from: its ring turns round and runs back into the blow
St brass(double sec, double back) {
  static const double R[] = {1, 1.0667, 1.4222, 1.545, 1.582, 2.031, 2.037, 2.055, 2.315, 2.451, 2.505, 2.699, 2.853, 2.857, 2.914, 2.960, 3.255, 3.340, 3.376, 3.406, 3.465, 3.553};
  std::vector<M> m; Rng r(97); for (auto [f0, a, t] : std::vector<std::tuple<double, double, double>>{{hz("A1"), 1.4, 3}, {hz("A2"), 1, 4}, {hz("A3"), .8, 3.4}}) for (int i = 0; i < 22; i++) m.push_back({f0 * R[i], t / (1 + .08 * i), a * (i == 1 ? 1.2 : i == 0 ? .9 : .55 * r.in(.5, 1)) * std::pow(R[i], f0 < 60 ? -1.2 : -.2)});
  for (int i = 0; i < 320; i++) { const double q = 1.6 * std::pow(20., std::pow(r.u(), .6)); m.push_back({hz("A4") * q, 2 / (1 + q / 10), .10 * r.in(.2, 1)}); }
  St y = pressed(dense(struck(m, sec, 97, 9000, .0008, .3), .25), 1.3); const long a = long(back * SR), n = y.n(); if (a < n) { St z = y; for (long i = a; i < n; i++) { const double x = double(i - a) / (n - a); const long j = n - 1 - i; const float w = float(smooth(0, .35, x)); y.l[i] = z.l[i] * (1 - w) + w * z.r[j]; y.r[i] = z.r[i] * (1 - w) + w * z.l[j]; } } return norm(y); }

// 98: the first bell of the piece is the bell of a rocket engine, and we hang inside it. Hum, prime, tierce, quint, nominal as in every church bell, but cast to C, E flat and G flat
St bell(double sec) {
  std::vector<M> m; for (auto [n, a, t] : std::vector<std::tuple<const char*, double, double>>{{"C1", .5, 9}, {"C2", 1, 14}, {"C3", .9, 10}, {"Eb3", 1, 9}, {"Gb3", .7, 6}, {"C4", 1, 6}, {"Eb4", .4, 4}, {"Gb4", .6, 4.5}, {"C5", .5, 3.6}, {"Gb5", .35, 2.8}}) m.push_back({hz(n), t, a});
  Rng r(98); double q = 6.9; for (int i = 0; i < 26; i++) { for (int k = 0; k < 2; k++) m.push_back({hz("C3") * q * (1 + .012 * r.b()), 2.4 / (1 + .14 * i), .55 * std::pow(.94, i) * r.in(.5, 1)}); q += 1.35 + .05 * i; }      // the rim: from the seventh partial on they stand almost evenly
  St y = struck(m, sec, 98, 8000, .0026, .2), c = crack(.03, 14, .004, .0003, .0012, 98); add(y, c, 0, .5 * peak(y)); return pressed(dense(y, .2), 1.2); }

// 99: twelve wires under tension, A C E flat G flat in three octaves, and the light strikes them all, the longest first
St wires(double sec) {
  static const char* const N[12] = {"A1", "C2", "Eb2", "Gb2", "A2", "C3", "Eb3", "Gb3", "A3", "C4", "Eb4", "Gb4"}; St y(int(sec * SR));
  for (int j = 0; j < 12; j++) { const double f0 = hz(N[j]), B = .00016 * std::pow(1.1, j); std::vector<M> m; for (int k = 1; k < 120; k++) { const double f = f0 * k * std::sqrt((1 + B * k * k) / (1 + B)); if (f > 15000) break; m.push_back({f, 7 / (1 + std::pow(f / 900, .9)), std::abs(std::sin(PI * k / 7.4)) * std::pow(k, -.22)}); }
    St w = struck(m, sec, 990 + j, 8000, .0009, .45, .004, .03); add(y, norm(w), long(j * .0125 * SR), std::pow(.97, j), (j % 2 ? 1 : -1) * j * .06); add(y, crack(.012, 6, .001, .0001, .0003, 990 + j), long(j * .0125 * SR), .7, (j % 2 ? 1 : -1) * j * .06); }
  return pressed(dense(y, .3), 1.4); }

// one cable, thick as an arm: what the strokes of 89.1 and 91.1 strike, for the bass
St cable(const char* note, double sec, uint64_t seed) { const double f0 = hz(note); std::vector<M> m; for (int k = 1; k < 90; k++) { const double f = f0 * k * std::sqrt(1 + .00022 * k * k); if (f > 7000) break; m.push_back({f, 9 / (1 + std::pow(f / 420, 1.05)), std::abs(std::sin(PI * k / 9.3)) * std::pow(k, -.3) + (k == 1 ? .8 : 0)}); }
  return pressed(dense(struck(m, sec, seed, 5000, .0008, .5, .006, .03), .35), 1.5); }

// 100: an umbrella of golden mesh, five metres wide, snaps tight: a skin that only holds for a moment, eighteen ribs, and all its wires hiss
St net(double sec, const char* low, const std::vector<const char*>& gold, uint64_t seed) {
  static const double Z[] = {1, 1.593, 2.136, 2.296, 2.653, 2.918, 3.156, 3.501, 3.6, 3.652, 4.06, 4.154, 4.601, 4.832, 5.131, 5.412}; std::vector<M> m; for (int i = 0; i < 16; i++) m.push_back({hz(low) * Z[i], .8 / (1 + .12 * i), std::pow(1 + i, -.3)});
  Rng r(seed); for (auto* q : gold) for (int o = 0; o < 4; o++) for (int k = 0; k < 4; k++) m.push_back({hz(q) * (1 << o) * (1 + .011 * r.b()), .9 - .15 * o, .05 * r.in(.5, 1), .001 + .006 * r.u()}); for (int i = 0; i < 700; i++) { const double f = 1300 * std::pow(9., r.u()); m.push_back({f, .3 + .6 * r.u(), .10 * r.in(.2, 1), .002 + .02 * r.u()}); }
  St y = pressed(dense(struck(m, sec, seed, 9000, .004, .3, .16, .03), .3), 1.3); for (int k = 0; k < 18; k++) add(y, crack(.02, 3, .001, .00012, .0004, seed + k), long((.0002 + .0016 * k * r.in(.8, 1.2)) * SR), .4 * std::pow(.93, k), .8 * std::sin(TAU * k / 18));
  add(y, hiss(sec, 2200, 13000, .0012, .06, .26, .4, seed), 0, .8); return pressed(y, 1.3); }

// 101: four rings of polished metal, one around the other. A free ring has no octaves: its second mode stands 2 sqrt 2 above the first, an octave and a tritone. Every stroke draws one ring more, each larger and lower than the last. (Ratios: n (n^2 - 1) / sqrt(n^2 + 1))
St rings(double sec, int k, uint64_t seed) {
  static const double Z[] = {1, 2.828, 5.423, 8.771, 12.866, 17.709, 23.29}; static const char* const N[4] = {"Gb3", "Eb3", "C3", "A2"}; std::vector<M> m;
  for (int j = 0; j <= k; j++) for (int i = 0; i < 7; i++) for (int q = 0; q < 2; q++) m.push_back({hz(N[j]) * Z[i] * (1 + .006 * q), 3 / (1 + .4 * i), (j == k ? 1. : .35) * (q ? .6 : 1) * std::pow(Z[i], -.45)}); for (double f : {1., 1.5, 2.}) m.push_back({hz(N[k]) / 2 * f, 1.4, .8 / f});
  Rng r(seed); for (int i = 0; i < 420; i++) { const double f = 900 * std::pow(17., r.u()); m.push_back({f, .9 * std::pow(900 / f, .4), .11 * r.in(.2, 1), .0006 * std::pow(f / 900, .8)}); }
  return pressed(dense(struck(m, sec, seed, 8000, .003, .25), .25), 1.3); }

// 102: a lens, a hand thick. Every eighth it is struck, always on the same low note, and every time more of it flies away
St glass(double sec, double hard, uint64_t seed) {
  const int n = int(sec * SR); static const double Z[] = {1, 1.593, 2.136, 2.296, 2.653, 2.918, 3.501, 4.154, 4.832, 5.412, 6.63, 8.1}; std::vector<M> m; for (int i = 0; i < 12; i++) for (double f0 : {hz("F2"), hz("Gb3")}) m.push_back({f0 * Z[i], (f0 < 100 ? .5 : .3) / (1 + .12 * i), (f0 < 100 ? 1 : .5) * std::pow(1 + i, -.4)});
  St y = pressed(dense(struck(m, sec, seed, 9000, .004, .3, .1, .02), .25), 1.3), z(n); Rng r(seed); const int c = int(150 + 900 * hard);
  for (int i = 0; i < c; i++) { const double u = r.u(), t = .0008 - (.018 + .05 * hard) * std::log(1 - .98 * u), f = 1500 * std::pow(6., r.u()), p = clamp(.9 * r.b(), -1, 1), a = std::pow(r.u(), 3) * std::exp(-t / (.05 + .10 * hard)); const Ring g{f, (1 + 5 * r.u() * r.u()) / f, a, r.u() * TAU, 2e-5}; ring(z.l.data(), n, t * SR, g, 1 - p); ring(z.r.data(), n, t * SR, g, 1 + p); }
  add(y, norm(z), 0, .45 + .4 * hard); add(y, crack(.03, 50, .007, .00005, .0004, seed), 0, .5 + .3 * hard); return pressed(y, 1.2); }

St bands(const St& x, double lo, double mid, double hi) {               // three bands (split at 320 and 1700 Hz) brought to these levels, dB
  St y(x.n()); const double want[3] = {lo, mid, hi}; for (int b = 0; b < 3; b++) { St q = x; for (int c = 0; c < 2; c++) { if (b) run(q[c], Lr4(b == 1 ? 320 : 1700, true)); if (b < 2) run(q[c], Lr4(b ? 1700 : 320, false)); } add(y, q, 0, db(want[b]) / std::max(1e-9, std::hypot(rms(q.l), rms(q.r)))); } return norm(y); }
// The light wakes them. As long as the blow is fresh the voice of the beast comes out of the body itself: its pulses go through what was just struck as if that were its mouth. So every witness roars, and each in its own voice
St roar(const char* note, const char* sung, double len, const char* mouth, double talk, St body, double keep, double dry, uint64_t seed) {   // sung: the note of the line; the body is made to answer to it
  Syl s; s.len = len; s.f = hz(note); s.vel = 1; s.c = '-'; s.v0 = mouth[0]; s.v1 = mouth[1]; s.talk = talk; s.p = .16; const St g = growl(s, seed); shape(body, [=](double t) { return std::exp(-t / keep) * (1 - std::exp(-t / .0004)); });
  for (int c = 0; c < 2; c++) { double z = 0; for (auto& v : body[c]) { const double d = v - .97 * z; z = v; v = float(.35 * v + d); } }     // the body lifts its low modes far above the others; as a mouth it should have all of them
  body = norm(body); for (int c = 0; c < 2; c++) for (int o = 1; o < 3; o++) ring(body[c].data(), body.n(), 0, {hz(sung) * o, .045, .55 / o}); St y = bands(convolve(g, body, g.n()), 0, -3, -9), d = bands(g, 0, -4, -11); scale(y, 1 - dry); add(y, d, 0, dry); y = pressed(dense(y, .25, 40), 1); shape(y, [=](double t) { return (1 - .8 * std::exp(-t / .022)) * (1 - smooth(len * S - .004, len * S, t)); }); width(y, [](int i) { return .95 * smooth(-.01, .13, double(i) / SR); }); return norm(y); }

// a stroke on dry ground: stone, dust, and the stroke itself. Nothing in it rings
St blow(double v, uint64_t seed) {
  St y(int(.24 * SR)); add(y, norm(strike(slab(), .24, seed, .5 + .4 * v)), 0, 1); add(y, norm(St(knock(v, seed))), 0, .8); add(y, norm(St(snare(v, seed))), 0, .45); add(y, crack(.05, 60, .012, .0002, .0014, seed), 0, .45); return pressed(y, 1.4); }

// ================================================================ sky and ground
struct P { double f, a; };                                              // a partial of the sky
std::vector<P> chord(const std::vector<const char*>& pitch, double low, double high, double centre, double wide) {   // the notes in every octave between low and high under one bell-shaped curve that never moves: the chord climbs and stays
  std::vector<P> v; for (auto* q : pitch) for (int o = 0; o < 9; o++) { const double f = hz(std::string(q) + char('0' + o)); if (f >= low && f <= high) v.push_back({f, std::exp(-.5 * std::pow(std::log2(f / centre) / wide, 2))}); } return v; }
// the chord as light in the sky: every partial is six lines a few cents apart. The ring runs from the zenith (F1, in the middle) to the horizon (high, at the sides) by the law of the picture, r = sqrt((ct)^2 - h^2); open: seconds until it is there
St sky(const std::vector<P>& v, double sec, double open, double rise, double t60, uint64_t seed, double cents = 7) {
  const int n = int(sec * SR); std::vector<St> part(v.size()); par(int(v.size()), [&](int i) { St& y = part[i] = St(n); Rng r(seed * 811 + i); const double x = clamp(std::log2(v[i].f / 43) / 5.5, 0, 1), on = open * (1 / std::cos(.7365 * x) - 1) / .351, tau = t60 / 6.91 * std::pow(200 / std::max(200., v[i].f), .5);
    for (int k = 0; k < 6; k++) { const double d = cents * (k - 2.5) / 2.5 * r.in(.7, 1.3) * std::min(1., v[i].f / 150), pn = (k & 1 ? 1 : -1) * std::min(1., 1.3 * x); const Ring g{v[i].f * std::pow(2., d / 1200), tau, v[i].a / 2.4, r.u() * TAU, rise * (.6 + x)}; ring(y.l.data(), n, on * SR, g, std::sqrt(1 - pn)); ring(y.r.data(), n, on * SR, g, std::sqrt(1 + pn)); } });
  St y(n); for (auto& q : part) add(y, q, 0); lowMono(y, 120); return y; }

// 88.3: the red ring. No blow and no edge, it is just suddenly there and everywhere: the chord as narrow bands of noise, every band beginning when the ring gets to its place; one deep tone under it, in the middle, where the ring has left a hole
St ringOfFire(const std::vector<const char*>& notes, double sec, uint64_t seed) {
  const std::vector<P> v = chord(notes, 60, 3600, 190, 1.6); auto on = [](double f) { return 4 * S * (1 / std::cos(.7365 * clamp(std::log2(f / 43) / 5.9, 0, 1)) - 1) / .351; };
  St y = norm(cloud(sec, [&](double f, double t) { double m = 0; for (auto& q : v) { const double c = 1200 * std::log2(f / q.f) / (9 + 14 * smooth(300, 2500, f)); if (std::abs(c) < 4) m += q.a * std::exp(-.5 * c * c) / std::sqrt(q.f); } const double x = t - on(f); return m == 0 || x < 0 ? 0 : m * (1 - std::exp(-x / .05)) * std::exp(-x / (.9 * std::pow(150 / std::max(f, 150.), .5))); }, seed, 8192, 110)); width(y, [](int i) { return .85 * (.12 + .88 * smooth(0, 4 * S, double(i) / SR)); });
  for (int c = 0; c < 2; c++) { double ph = 0; for (int i = 0; i < y.n(); i++) { const double t = double(i) / SR; ph += TAU * hz("F1") * (1 + .10 * std::exp(-t / .15)) / SR; y[c][i] += float(.62 * std::tanh(1.6 * std::sin(ph)) * (1 - std::exp(-t / .07)) * std::exp(-t / .9)); } }
  return pressed(y, 1.7); }
// frost: every stroke under the ice lights a million needles of it, from its own side
St frost(double sec, uint64_t seed) { St y = hiss(sec, 4200, 9000, .06, .14, .5, .25, seed); for (int c = 0; c < 2; c++) { Rng r(seed + c); double lump = 1; for (int i = 0; i < y.n(); i++) { if (i % 160 == 0) lump = std::pow(r.u(), 2.5) * 2.2; y[c][i] *= float(lump); } } fadeEnd(y, 100); return norm(y); }
St under(double a, uint64_t seed) {                                      // the storm goes on below: a blow, heard through kilometres of ice
  St y(int(1.6 * SR)); Rng r(seed); for (int c = 0; c < 2; c++) { double z = 0; for (int i = 0; i < y.n(); i++) { const double t = double(i) / SR; z += .02 * (r.b() - z); y[c][i] = float(z * std::exp(-t / .22) * (1 - std::exp(-t / .012))); } run(y[c], Lr4(300, false)); } y = norm(y);
  St b(norm(lows(y.n(), {{0, .4 + .3 * a, hz("F1")}}, [](double) { return hz("F1"); }, [](double) { return 0.; }).kick)); for (int c = 0; c < 2; c++) run(b[c], Lr4(240, false)); add(y, b, 0, 1.3); fadeEnd(y, 200); return norm(y); }

// 91: a sprite. Sixty kilometres of thin air tear: the seam runs, catches, runs on, and its threads let go one after the other
St sprite(double size, uint64_t seed) {
  const int n = int(.6 * SR); St y(n); Rng r(seed); double t = 0, catch_ = 1; const double T = .16 + .08 * size;
  while (t < T + .22) { const double u = t / T, rate = u < 1 ? 1500 * (1.25 - .75 * u) : 260 * std::exp(-(t - T) / .08); t += (.35 + 1.3 * r.u()) / rate; if (r.u() < .06) catch_ = r.in(.15, 1.4); const double f = 520 * std::pow(9., std::pow(r.u(), 1.3)), pn = clamp(.6 * r.b(), -1, 1), g = catch_ * r.in(.3, 1) * (u < 1 ? .6 + .6 * u : .7);
    for (int k = 0; k < 2; k++) { const Ring o{f * (k ? 2.3 : 1), (k ? .8 : 1.6) / f, g * (k ? .6 : 1), r.u() * TAU, 3e-5}; ring(y.l.data(), n, t * SR, o, 1 - pn); ring(y.r.data(), n, t * SR, o, 1 + pn); } }
  return pressed(y, 3); }

// The pull. The beast once more, so far down that one could count its cords. It doesn't speak, it hauls, hand over hand: in quarters, eighths, sixteenths, 32nds, as time comes back; and when the ground gives way its note sinks by the law of falling, s = t^2
Throat rough() { Throat o; o.late = .16; o.det = 40; o.uni = .85; o.fold = .8; o.wind = .08; o.teeth = .1; o.flat = .3; return o; }      // the cords of bars 24-48 (beast.h)
St haul(double len, double f0, double f1, double vel, double up, const Vowel& v0, const Vowel& v1, double wide, double s0, double every, uint64_t seed) {   // s0: where on the grid; every: sixteenths from one heave to the next
  const double T = len * S; Throat o = rough(); o.hp = 55; o.low = .3; Fn rate = [=](double t) { const double u = clamp(t / T, 0, 1); return f0 * std::pow(f1 / f0, u * u); };
  St y = throat(smp(len), rate, rate, [=](double t) { const double u = clamp(t / T, 0, 1); const double s = s0 + t / S, x = s / every - std::floor(s / every), deep = s0 < pos(98) ? .65 : .85; return vel * std::pow(u, up) * (1 - deep + deep * std::pow(clamp(x, 0, 1), 1.2) * (1 - smooth(.94, 1, x))) * (1 - smooth(T - .003, T, t)); }, [=](double t) { return blend(v0, v1, std::pow(clamp(t / T, 0, 1), 1.4)); }, o, seed); y = bands(y, 0, -5, -12); width(y, [=](int i) { return wide * std::pow(clamp(double(i) / SR / T, 0, 1), 1.5); }); return y; }
// 103.2: the ground gives way for the last time, and there is none under it. Whatever has a pitch falls, by the law of falling, while the strokes stay on the grid; it is falling fastest when it is cut off
constexpr double FALL = 1.4150;                                         // octaves, F2 down to C1
St falling(const St& x, double sec, double oct) {                       // x: a chord that stands. How far it has been read after t seconds: the integral of 2^(-oct u^2)
  const int n = int(sec * SR); std::vector<double> at(n + 1); for (int i = 0; i < n; i++) at[i + 1] = at[i] + std::pow(2., -oct * std::pow(double(i) / n, 2)) / SR; return warp(x, [=](double t) { const double q = clamp(t * SR, 0, n - 1e-6); const size_t i = size_t(q); return mix(at[i], at[i + 1], q - i); }); }

// ================================================================ singers. A long note of a real throat is never still: its pitch wanders, its vowel moves, its breath is heard
struct Line { double t, len; const char* note; double vel; };          // sixteenths since 88.0
St singer(const std::vector<Line>& l, double from, double sec, double cents, double size, const Fn& life, char v0, char v1, uint64_t seed) {   // life(sixteenth) 0 .. 1: how awake he is; at 0 his voice stands still like everything else in slow time
  const int n = int(sec * SR); St y(n); V x(n), br(n); Rng r(seed), w(seed + 1); double wob[64]; for (auto& q : wob) q = w.b(); const double ph = r.u() * TAU, vf = r.in(4.8, 5.7); double vib = ph; auto slow = [&](double t) { const int j = int(t); return mix(wob[j % 64], wob[(j + 1) % 64], smooth(0, 1, t - j)); };
  double t = 0, f = hz(l[0].note), e = 0; long k = 0; while (t < sec) {
    const double s = from + t / S; size_t j = 0; while (j + 1 < l.size() && s >= l[j + 1].t) j++; const Line& q = l[j]; const double a = (s - q.t) * S, left = (q.t + q.len - s) * S, awake = life(s); if (s < q.t - .01 || left < -.4) { t += .005; f = hz(q.note); e = 0; continue; }
    const double want = left > 0 ? q.vel : 0; e += (want - e) * (1 - std::exp(-1 / (f * (left > 0 ? .16 : .06)))); const double goal = hz(q.note); f *= std::pow(goal / f, 1 - std::exp(-1 / (f * .055))); vib += TAU * vf * std::max(.12, awake) * (1 + .15 * slow(t * 1.1)) / f;
    const double c = cents + 24 * smooth(.2, .9, a) * awake * std::sin(vib) + (6 + 6 * awake) * slow(t * 1.6 + 7), f0 = f * std::pow(2., c / 1200); Vowel v = blend(vowel(v0, size), vowel(v1, size), clamp(e + .15 * slow(t * 2.3), 0, 1)); const double g = e * (1 + .05 * r.g()) * (1 + .07 * awake * std::sin(vib + .8)), at = (t + .0025 / f0 * r.g()) * SR;
    for (int i = 0; i < 5; i++) ring(x.data(), n, at, {v.f[i] * (1 + .004 * r.b()), 1 / (PI * v.b[i] * .8), db(v.a[i] * .8 - 9 * (1 - e) * (i > 0)), 0, i ? 2e-4 : 1e-3}, g); ring(x.data(), n, at, {f0, .012, .30, 0, 1.6e-3}, g);
    for (long i = std::max(0l, long(at)); i < std::min<long>(n, long(at + SR / f0)); i++) br[i] += float(r.b() * .5 * g * (.3 + .7 * std::exp(-(i - at) / (.0015 * SR)))); t += 1 / f0; k++; }
  Svf b1, b2; b1.set(1100 * size, 2); b2.set(2700 * size, 2); for (int i = 0; i < n; i++) { b1(br[i]); b2(br[i]); x[i] += float(.5 * b1.bp + .45 * b2.bp); } run(x, Bq::hp(80, .7)); return St(x); }

// the widest chord, sung with everything they have, and the beast under it
St theLast(double sec) {
  struct Man { const char* n; double pan, size; }; std::vector<Man> m; for (const char* q : {"C3", "F3", "Gb3", "C4", "Gb4"}) for (int k = 0; k < 4; k++) m.push_back({q, -.75 + .5 * k, hz(q) < 200 ? .84 : 1.}); std::vector<St> part(m.size());
  par(int(m.size()), [&](int i) { Rng r(1030 + i); part[i] = singer({{0, 99, m[i].n, 1}}, 0, sec, r.in(-16, 16), m[i].size * r.in(.95, 1.05), [](double) { return 1.; }, 'O', 'O', 1030 + i); });
  St y(int(sec * SR)); for (size_t i = 0; i < m.size(); i++) add(y, norm(part[i]), 0, .22, clamp(m[i].pan + .1 * (double(i % 5) - 2), -1, 1)); Throat o = rough(); o.hp = 50; o.low = .6; const Vowel v0 = vowel('O', .32), v1 = vowel('A', .36);
  St g = throat(y.n(), [](double) { return hz("F2"); }, [](double) { return hz("F2"); }, [](double) { return 1.; }, [=](double t) { return blend(v0, v1, clamp(t / .5, 0, 1)); }, o, 1030); add(y, norm(g), 0, .9); return norm(y); }

// LAB: every sound alone, LAB88=all or a name: out/s88/one/NAME.wav
bool lab() { const char* w = getenv("LAB88"); if (!w) return false; const std::string want = w; const double H = 8 * S;
  std::vector<std::pair<std::string, std::function<St()>>> v = {{"panel", [=] { return panel(H); }}, {"box", [=] { return box(H); }}, {"ball", [=] { return ball(H); }}, {"brass", [=] { return brass(6 * S, 3 * S); }}, {"bell", [=] { return bell(H); }}, {"wires", [=] { return wires(H); }}, {"cable", [=] { return cable("Db2", 11.5 * S, 20); }}, {"r94", [=] { return roar("Gb2", "Db3", 6, "Oa", .5, panel(.35), .07, .3, 1); }}, {"r95", [=] { return roar("Eb2", "Eb3", 3.4, "uO", .5, box(.35), .05, .3, 2); }}, {"r96", [=] { return roar("Gb2", "Gb3", 5, "ae", .5, ball(.35), .05, .3, 3); }}, {"r97", [=] { return roar("Bb1", "Bb3", 5.7, "Oa", .6, brass(.35, .35), .06, .3, 4); }}, {"r98", [=] { return roar("C2", "C4", 6.6, "oA", .7, bell(.35), .08, .3, 5); }}, {"r99", [=] { return roar("Eb2", "Eb4", 7, "uA", .8, wires(.35), .08, .3, 6); }}, {"r100", [=] { return roar("A1", "A3", 3.2, "aO", .9, net(.35, "A1", {"A3", "Eb4"}, 100), .04, .4, 7); }}, {"r101", [=] { return roar("A1", "A2", 2.7, "OA", .9, rings(.35, 3, 103), .05, .4, 8); }}, {"r102", [=] { return roar("F1", "F3", 1.4, "aA", 1, glass(.35, .8, 107), .03, .5, 9); }}, {"net", [=] { return net(H, "A1", {"A3", "Eb4"}, 100); }}, {"rings", [=] { return rings(4 * S, 3, 101); }}, {"glass", [=] { return glass(4 * S, .8, 102); }}, {"crack", [=] { return crack(.05, 40, .012, .0002, .0012, 93); }}, {"stroke", [=] { return crack(1, 300, .5, .0003, .004, 80); }}, {"s94", [=] { return stroke(94); }}, {"s98", [=] { return stroke(98); }}, {"s103", [=] { return stroke(103); }}, {"ring", [=] { return ringOfFire({"F", "A", "C"}, 20 * S, 12); }}, {"under", [=] { return under(1, 880); }}, {"frost", [=] { return frost(1.8, 870); }}, {"sprite", [=] { return sprite(1, 958); }}, {"halo", [=] { return sky(chord({"Gb", "Bb", "Db"}, 90, 2400, 262, .9), H, .05, .006, 5, 94); }}, {"haul", [=] { return haul(7.3, hz("Gb2"), hz("Gb2"), .7, 1.4, blend(vowel('u'), vowel('O'), .5), blend(vowel('o'), vowel('A'), .5), 1.2, 0, 1, 1); }}, {"sink", [=] { return haul(5.6, hz("Eb2"), hz("C2"), .8, .35, blend(vowel('u'), vowel('O'), .5), blend(vowel('o'), vowel('A'), .5), 1.2, 0, 1, 1); }}, {"blow", [=] { return blow(1, 1037); }}, {"blow2", [=] { return warp(blow(1, 1037), [](double t) { return t * .42; }); }}, {"fall", [=] { return falling(theLast(1.2), 8 * S, FALL); }}};
  par(int(v.size()), [&](int i) { if (want != "all" && ("," + want + ",").find("," + v[i].first + ",") == std::string::npos) return; St x = v[i].second(), y(x.n() + 7200); add(y, x, 2400); save("out/s88/one/" + v[i].first + ".wav", norm(y, .9)); });
  return true; }
}

void sec_88(Part& p) {
  if (lab()) return;
  const int n = p.n();
  p.level(88, 0, 0);

  // ================================================================ 88-94 on top of the storm: everything below, everything above, nothing between
  struct Cell { double s, a, pan; };                                    // the strokes under the ice, as in the picture (cells, src/space/space.cpp)
  for (Cell q : {Cell{0, 1, .1}, {8, .5, .2}, {20, .8, .3}, {24, .7, .4}, {32, .9, -.5}, {40, .7, -.6}, {48, .5, 0}, {56, .8, -.3}, {64, .9, .1}, {68, .8, .4}, {72, .8, -.2}, {76, .7, 0}}) {
    p.put("ice", 88, q.s, -8 + todb(q.a), [=] { return under(q.a, uint64_t(880 + q.s)); }, q.pan * .5); p.put("frost", 88, q.s, -31 + todb(q.a), [=] { return frost(1.8, uint64_t(870 + q.s)); }, q.pan); p.event("strike", 88, q.s, q.a, hz("F1"), 4); }
  p.event("boom", 88, 0, 1, hz("F1"), 12); p.put("boom", 88, 0, -7.5, [] { V x(int(3.4 * SR)); double ph = 0; for (size_t i = 0; i < x.size(); i++) { const double t = double(i) / SR; ph += TAU * (hz("F1") + 20 * std::exp(-t / .07) + 260 * std::exp(-t / .004)) / SR; x[i] = float((std::tanh(1.7 * std::sin(ph) * std::exp(-t / .9)) + .5 * (.8 * std::sin(3 * ph) + .55 * std::sin(4 * ph + 1) + .3 * std::sin(5 * ph + 2)) * std::exp(-t / .45)) * (1 - std::exp(-t / .001))); } St y(x); fadeEnd(y, 400); return y; });
  // what is left of the storm: its last blow, still on its way through a space that has no walls
  p.put("ghost", 88, 0, -13, [] { St x(int(5.2 * SR)); add(x, norm(strike(gate(), .8, 88, 1)), 0, .5); add(x, St(snare(1, 88)), 0, .4); Syl s; s.len = 3; s.f = hz("F2"); s.v0 = 'a'; s.v1 = 'O'; add(x, norm(growl(s, 88)), 0, 1); St y = deepSpace(x, 7); run(y, Bq::hp(230, .7)); run(y, Bq::hp(230, .7)); run(y, Bq::lp(5200, .6)); fadeEnd(y, 900); return norm(y); });
  struct Open { double s; std::vector<const char*> notes; double len; }; for (const Open& o : {Open{12, {"F", "A", "C"}, 20}, {32, {"F", "A", "Db"}, 32}, {64, {"F", "Bb", "Db"}, 16}}) { p.put("ring", 88, o.s, -5, [=] { St y = ringOfFire(o.notes, o.len * S, uint64_t(o.s)); fadeEnd(y, 4); return y; }); p.event("pad", 88, o.s, 1, hz("F2"), o.len); }
  for (auto [s, f, len] : std::vector<std::tuple<double, const char*, double>>{{20, "Db2", 11.5}, {52, "Bb1", 11.5}, {84, "Gb1", 11.5}}) { p.put("cable", 88, s, -6, [=] { St y = cable(f, len * S, uint64_t(s)); fadeEnd(y, 3); return y; }); p.put("light", 88, s, -9, [=] { return stroke(94); }); }
  struct Sprite { double s, size, pan; }; for (Sprite q : {Sprite{48, .8, 0}, {52, .9, .35}, {56, 1.1, .3}, {64, .95, -.5}, {68, 1, .8}, {72, 1.2, -.25}}) { p.put("sprites", 88, q.s, -11 + todb(q.size), [=] { St y = sprite(q.size, uint64_t(910 + q.s)); run(y, Bq::lp(5200, .6)); return y; }, q.pan); p.event("strike", 88, q.s, q.size, hz("F3"), 2); }

  // ================================================================ 93.0 the stroke whose light we follow; the second one opens the ground; the towers of the storm answer
  for (auto [s, g] : std::vector<std::pair<double, double>>{{80, 1}, {84, .8}}) { p.put("stroke", 88, s, -2 + todb(g), [=] { return crack(1, 300, .5, .0003, .004, uint64_t(s)); }); p.event("strike", 88, s, g, hz("F1"), 6); }
  for (Cell q : {Cell{86, .5, .2}, {88, .8, -.7}, {90, .6, .9}, {92, .8, -.6}, {94, .7, -.9}}) { p.put("towers", 88, q.s, -3 + todb(q.a), [=] { St y = norm(strike(slab(), .3, uint64_t(q.s), .5)); St c = crack(.1, 60, .06, .0004, .003, uint64_t(q.s)); add(y, c, 0, .6); return norm(y); }, q.pan); p.event("thud", 88, q.s, q.a, hz("F2"), 2); }

  // ================================================================ 94-103 the witnesses
  auto body = [](int b, int k, double sec) -> St { switch (b) { case 94: return panel(sec); case 95: return box(sec); case 96: return ball(sec); case 97: return brass(sec, 3 * S); case 98: return bell(sec); case 99: return wires(sec); case 100: return net(sec, "A1", {"A3", "Eb4"}, 100 + k); case 101: return rings(sec, k, 101 + k); default: return glass(sec, k / 7., 102 + k); } };
  struct Witness { const char* name; double dB; std::vector<const char*> note, line; double len; const char* mouth; double talk, roar, keep, dry; };   // note: what the beast pulses; line: the note that comes out. Together they climb from Db3 to Gb4, and Gb wants to go to F
  const std::map<int, Witness> W = {{94, {"panel", -2, {"Gb1"}, {"Db3"}, 6, "Oa", .5, -6, .07, .3}}, {95, {"box", -1.5, {"Eb1"}, {"Eb3"}, 3.4, "uO", .5, -6, .05, .3}}, {96, {"ball", -6.5, {"Gb2"}, {"Gb3"}, 5, "ae", .5, -6, .05, .3}}, {97, {"brass", -1.5, {"Bb1"}, {"Bb3"}, 5.7, "Oa", .6, -6, .06, .3}}, {98, {"bell", -2.5, {"C1"}, {"C4"}, 6.6, "oA", .7, -5, .08, .3}}, {99, {"wires", -5, {"Eb1"}, {"Eb4"}, 7, "uA", .8, -5, .08, .3}},
    {100, {"net", -8.5, {"A0", "Eb0"}, {"A3", "Eb4"}, 3.2, "aO", .9, -4, .04, .4}}, {101, {"rings", -9.5, {"Gb1", "Eb1", "C1", "A0"}, {"Gb3", "Eb3", "C3", "A2"}, 2.7, "OA", .9, -2, .05, .4}}, {102, {"glass", -9.5, {"F1"}, {"F3"}, 1.4, "aA", 1, -3, .03, .5}}};
  for (auto& w : W) { const int b = w.first; const Witness q = w.second; const std::vector<double> h = arrivals(b); for (size_t j = 0; j < h.size(); j++) { const double sec = (j + 1 < h.size() ? h[j + 1] - h[j] : 16 - h[j]) * S; const int k = int(j); const char *note = q.note[j % q.note.size()], *line = q.line[j % q.line.size()];
      const double grow = b == 102 ? -2 + 3 * k / 7. : b == 101 ? -1 + 2 * k / 3. : 0;      // the beat gets heavier
      p.put(q.name, b, h[j], q.dB + grow, [=] { return body(b, k, sec); });
      p.put("roar", b, h[j], q.roar + grow, [=] { return roar(note, line, q.len, q.mouth, b == 102 ? .3 + .7 * k / 7 : q.talk, body(b, k, std::min(sec, .35)), q.keep, q.dry, uint64_t(b * 10 + k)); }); p.event("wob", b, h[j], 1, hz(note), q.len);
      p.put("light", b, h[j], b < 100 ? -6 : -8, [=] { return stroke(b); });
      p.event("strike", b, h[j], 1, hz(line), sec / S); } }
  // 103.2 the Moon: eight strokes, dull and dry like everything on it. The witnesses are still with us: one a stroke, and they fall as well
  for (int k = 0; k < 8; k++) { const double v = .45 + .55 * k / 7.; p.put("moon", 103, 8 + k, -10 + 5 * (v - 1) * 2, [=]() -> St { const double sec = S, u = (k + .5) / 8, q = std::pow(2., -FALL * u * u); St y; switch (k) { case 0: y = panel(sec); break; case 1: y = box(sec); break; case 2: y = ball(sec); break; case 3: y = brass(sec, S); break; case 4: y = bell(sec); break; case 5: y = wires(sec); break; case 6: y = rings(sec, 3, 107); break; default: y = glass(sec, 1, 110); } return warp(y, [=](double t) { return t * q; }); });
    p.put("dust", 103, 8 + k, 3 + 9 * (v - 1), [=] { const double u = (k + .5) / 8, q = std::pow(2., -FALL * u * u); St y = warp(blow(v, 1030 + k), [=](double t) { return t * q; }); run(y, Bq::lp(5000, .6)); return y; }); p.put("light", 103, 8 + k, -5 + 5 * k / 7., [=] { return stroke(103); }); p.event("strike", 103, 8 + k, v, hz("F2"), 1); }
  p.put("fall", 103, 8, 5, [] { St y = falling(theLast(1.2), 8 * S, FALL); shape(y, [](double t) { return .35 + .65 * smooth(0, 7.5 * S, t); }); return y; }); p.event("wob", 103, 8, 1, hz("F2"), 8);

  // the chord lights up with every hit, the note of the line above all, and is cut with the picture
  { struct Glow { std::vector<const char*> chord; const char* line; }; static const Glow C[9] = {{{"Gb", "Bb", "Db"}, "Db3"}, {{"Gb", "Bb", "Eb"}, "Eb3"}, {{"Bb", "Eb", "Gb"}, "Gb3"}, {{"Gb", "C", "Eb", "Bb"}, "Bb3"}, {{"Gb", "Eb", "C"}, "C4"}, {{"Gb", "C", "A", "Eb"}, "Eb4"}, {{"A", "C", "Eb"}, "Eb4"}, {{"A", "C", "Eb", "Gb"}, "Eb4"}, {{"C", "Gb", "F"}, "F4"}};
    for (int b = 94; b < 103; b++) { const Glow& g = C[b - 94]; const double s = arrivals(b)[0]; std::vector<P> v = chord(g.chord, 60, 900, 150, .9); for (P& q : v) q.a *= .45; for (int o = 1; o < 5; o *= 2) v.push_back({hz(g.line) * o, 1.5 / std::pow(o, 1.2)}); p.put("halo", b, s, b < 100 ? -14 : -16, [=] { return norm(sky(v, (16 - s) * S, .05, .006, 5, uint64_t(b))); }); p.event("pad", b, s, .7, hz(g.line), 16 - s); } }

  // ================================================================ the ground: kick, sub and the pull on one path. On X it gives way
  struct Pull { double s, len; const char *f0, *f1; double vel, up, open, dB; };       // pulses at f0 .. f1; the sub an octave below while that can be heard
  const std::vector<Pull> G = {{pos(93, 4), 3.8, "Bb2", "Gb2", .5, .3, 0, -8}, {pos(94, .3), 7.7, "Gb2", "Gb2", .55, 1.4, .1, -7}, {pos(95, 4), 6, "Gb2", "Eb2", .65, .4, .2, -6.5}, {pos(96, .3), 3.7, "Eb2", "Eb2", .65, 1.2, .25, -6}, {pos(96, 4), 4, "Eb2", "Eb2", .72, 1.2, .3, -5.5}, {pos(97, 4), 6, "Eb2", "C2", .78, .35, .35, -5},
    {pos(98, .3), 3.7, "C2", "C2", .8, 1, .4, -4.5}, {pos(98, 4), 4, "C2", "C2", .88, 1, .45, -4}, {pos(99, 4), 4, "C2", "A1", .92, .3, .5, -3}, {pos(100, .3), 3.7, "A1", "A1", .95, .8, .55, -3}, {pos(100, 8.3), 3.7, "A1", "A1", 1, .7, .6, -2.5}};
  for (const Pull& q : G) { const Vowel v0 = blend(vowel('u'), vowel('O'), q.open), v1 = blend(vowel('o'), vowel('A'), q.open); p.put("pull", 88, q.s, q.dB, [=] { return haul(q.len, hz(q.f0), hz(q.f1), q.vel, q.up, v0, v1, .5 + 1.5 * q.open, q.s, q.s < pos(95) ? 4 : q.s < pos(96) ? 2 : q.s < pos(100) ? 1 : .5, uint64_t(q.s * 10)); }); p.event("wob", 88, q.s, q.vel, hz(q.f0), q.len); }

  std::vector<Hit> K; auto kick = [&](int bar, double s, double v) { K.push_back({pos(bar, s) * S, v, 0}); p.event("kick", bar, s, v, hz("F1"), 3); };
  kick(89, 4, .8); kick(90, 0, .6); kick(91, 4, .8); kick(92, 0, .7); kick(93, 0, 1); kick(93, 4, .9);
  kick(94, 0, .8); kick(94, 8, .8); kick(95, 4, .85); kick(95, 10, .9); kick(96, 0, .9); kick(96, 8, .9); kick(97, 4, .95); kick(97, 10, 1); kick(98, 0, 1); kick(98, 8, 1); kick(99, 4, 1); kick(99, 8, 1); kick(100, 0, 1); kick(100, 4, .9); kick(100, 8, 1); kick(100, 12, .9); for (int k = 0; k < 4; k++) kick(101, 4 * k, 1); for (int k = 0; k < 8; k++) kick(102, 2 * k, k & 1 ? .55 : .95);
  std::sort(K.begin(), K.end(), [](const Hit& a, const Hit& b) { return a.t < b.t; });
  struct Step { double s; const char *f0, *f1; double len; }; static const Step PATH[] = {{0, "F1", "F1", 1}, {20, "Db2", "Db2", 1}, {52, "Bb1", "Bb1", 1}, {84, "Bb1", "Gb1", 4}, {116, "Gb1", "Eb1", 6}, {148, "Eb2", "C2", 6}, {180, "C2", "A1", 4}, {212, "A1", "F1", 4}, {248, "F2", "C1", 8}};   // the bass moves on X, by thirds
  const Fn note = [&](double t) { const double s = t / S; int i = 0; while (i + 1 < int(std::size(PATH)) && s >= PATH[i + 1].s) i++; const double u = clamp((s - PATH[i].s) / PATH[i].len, 0, 1); return hz(PATH[i].f0) * std::pow(hz(PATH[i].f1) / hz(PATH[i].f0), u * u); };
  const Fn amp = [&](double t) { const double s = t / S; double a = 0; for (auto& g : G) if (s >= g.s && s < g.s + g.len) a = std::max(a, .75 * g.vel * std::pow((s - g.s) / g.len, .6)); for (int b = 94; b < 101; b++) { const double h = pos(b, arrivals(b)[0]); if (s >= h && s < pos(b + 1)) a = std::max(a, .9 * std::exp(-(s - h) / 7) * (1 - smooth(pos(b + 1) - .3, pos(b + 1), s))); } if (s >= pos(101) && s < pos(103)) a = std::max(a, .6 * (.45 + .55 * (s - pos(101)) / 32) * (1 - smooth(pos(103) - .3, pos(103), s))); if (s >= 248 && s < 256) a = 1.1 * (.45 + .55 * smooth(248, 255, s)); return a; };

  // ================================================================ the singers: the only thing that no cut can stop. They come in on 97.1, asleep, and climb with the chord; they wake up as TIME comes down to 1
  { const Fn life = [](double s) { return smooth(150, 230, s); }; const std::vector<std::vector<Line>> V3 = {
      {{pos(97, 4), 60, "Gb3", .5}, {pos(100), 32, "A3", .8}, {pos(102), 16, "Gb3", .9}, {pos(103), 3.7, "Gb3", 1}}, {{pos(97, 4), 12, "Bb3", .5}, {pos(98), 80, "C4", .7}, {pos(103), 3.7, "C4", 1}}, {{pos(97, 4), 76, "Eb4", .5}, {pos(102), 16, "F4", .9}, {pos(103), 3.7, "Gb4", 1}}, {{pos(98), 32, "C3", .6}, {pos(100), 32, "A2", .8}, {pos(102), 16, "F2", 1}, {pos(103), 3.7, "F2", 1}}};
    int id = 0; for (size_t v = 0; v < V3.size(); v++) for (int k = 0; k < 4; k++) { const uint64_t seed = 9700 + id++; const std::vector<Line> l = V3[v]; Rng r(seed); const double cents = r.in(-14, 14), size = v == 3 ? .84 : r.in(.9, 1.06), pan = clamp((k - 1.5) * .55 + .2 * r.b(), -1, 1), late = r.in(0, .3); p.put("singers", 97, 4 + late, -28, [=] { return singer(l, pos(97, 4), (pos(103, 4) - pos(97, 4)) * S, cents, size, life, 'o', 'a', seed); }, pan); } }

  // the curve `growl`: how bright the beast is, roars and pulls
  { auto shine = [&](double s, double len, const Fn& e) { const long a = p.at(88, s); for (long i = std::max(0l, a); i < std::min<long>(a + smp(len), n); i++) p.light[i] = std::max(p.light[i], float(e((i - a) / double(smp(len))))); };
    for (const Pull& q : G) shine(q.s, q.len, [=](double u) { return q.vel * std::pow(u, q.up); });
    for (auto& w : W) { const std::vector<double> h = arrivals(w.first); for (double s : h) shine(pos(w.first, s), w.second.len, [=](double u) { return .35 * (1 - u) + .65 * std::exp(-u * w.second.len * S / (3 * w.second.keep)); }); }
    shine(pos(103, 8), 8, [](double u) { return .35 + .65 * u; }); }

  p.call(103, 4);
  p.snare(100, 4, .85); p.snare(100, 12, .9);
  p.play();

  // ---- kick and sub, one oscillator on the path of the ground
  { Low l = lows(n, K, note, amp); add(p.bus("kick"), St(l.kick), 0, db(-3.9)); add(p.bus("sub"), St(l.sub), 0, db(-6.4)); for (size_t i = 0; i < K.size(); i++) add(p.bus("kick"), St(knock(K[i].vel, 1000 + i)), std::lround(K[i].t * SR), db(-11)); }

  for (const char* q : {"roar", "panel", "box", "ball", "brass", "bell", "wires", "net", "rings", "glass", "moon", "light"}) run(p.bus(q), Lr4(90, true));      // kick and sub own what is below

  // ---- far things leave a thin tail in twenty seconds of nothing
  { St x(n); add(x, p.bus("sprites"), 0); add(x, p.bus("stroke"), 0, .5); for (long i = p.at(94); i < n; i++) x.l[i] = x.r[i] = 0; St w = deepSpace(x, 7); for (int k = 0; k < 2; k++) run(w, Bq::hp(420, .7)); run(w, Bq::lp(3500, .6)); cut(w, p.at(94)); add(p.bus("space"), w, 0, .30); }

  // ---- and behind every hit the same space opens, and is shut by the cut of the picture
  { St x(n); for (const char* q : {"panel", "box", "ball", "brass", "bell", "wires", "net", "rings", "glass", "light", "snare"}) add(x, p.bus(q), 0); add(x, p.bus("roar"), 0, .6); St w = deepSpace(x, 10); for (int k = 0; k < 2; k++) run(w, Bq::hp(300, .7)); run(w, Bq::lp(5000, .6)); const long a = p.at(103, 3.7), b = p.at(103, 8); for (int c = 0; c < 2; c++) { Lr4 l(600, false); for (long i = a - 4800; i < b; i++) { const float v = float(l(w[c][i])); if (i >= a) w[c][i] = float(mix(w[c][i], v, smooth(0, 200, i - a))); } }
    add(p.bus("void"), w, 0, db(-13)); }      // behind the call only what comes through a shut door

  // ---- nothing is there without light: the singers stand in the dark, and every stroke shows them for as long as it glows
  { V g(n, 1.f); for (long i = p.at(97); i < p.at(103); i++) { const double s = double(i) / S16; g[i] = float(std::max(mix(.38, 1, std::pow(light(s), .45)), s > pos(99) && s < pos(99, 4) ? 1.3 * smooth(pos(99), pos(99, 3.8), s) : 0.)); } mul(p.bus("singers"), g); }

  // ---- every cut of the picture is a cut of the sound, dead, but for the space: like the eye the ear keeps an after-image. (Without it the cuts sound like a broken file.) So the first true nothing is 104.0. Into a hit the pull bows, 35 ms before it (the kit's bow)
  for (const char* q : {"roar", "void", "panel", "box", "ball", "brass", "bell", "wires", "net", "rings", "glass", "moon", "dust", "fall", "halo", "light"}) { St& s = p.bus(q); const float rest = std::string(q) == "void" ? float(db(-4)) : 0;
    for (int b = 95; b < 104; b++) { const long e = p.at(b), to = p.at(b, arrivals(b)[0]); for (long i = e - 72; i < to; i++) { const float g = float(mix(rest, 1, i < e ? (e - i) / 72. : 0)); s.l[i] *= g; s.r[i] *= g; } } }
  { V g(n, 1.f); for (auto& k : K) if (k.t > pos(94) * S - .001) { dip(g, k.t, mix(1, .42, k.vel), .035, .080, .035); } mul(p.bus("pull"), g); mul(p.bus("void"), g); for (auto& v : g) v = .5f + .5f * v; mul(p.bus("singers"), g); }
  for (int b = 89; b < 101; b += 2) p.narrow(b, 4, b < 95 ? b + 1 : b, b < 95 ? 0 : arrivals(b)[0], .35);
  { V g(n, 1.f), h(n, 1.f); for (int k = 0; k < 8; k++) { dip(g, pos(103, 8 + k) * S, .25, .022, .05); dip(h, pos(103, 8 + k) * S, .5, .015, .04); } mul(p.bus("fall"), g); mul(p.bus("sub"), h); }     // the strokes stay on the grid and in front
  p.hole(103, 3.7, 1.8, "singers sub");
  for (const char* q : {"ice", "void", "frost", "boom", "ghost", "ring", "cable", "sprites", "stroke", "towers", "light", "roar", "panel", "box", "ball", "brass", "bell", "wires", "net", "rings", "glass", "moon", "dust", "fall", "halo", "pull", "singers", "snare", "hall", "kick", "sub", "space"}) cut(p.bus(q), p.at(104), 120);      // 104.0: nothing
}
