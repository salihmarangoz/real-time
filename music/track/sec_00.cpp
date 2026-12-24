// Bars 0-24. Rain, stopped by hand | the four laws of light: it needs time, it stays, it leaves, it comes four times | the first beat | the canon in the mirror | Medusa | the inside of a drop | time brakes until one hears the light's own waves.
// The theme is there from the first second, and light plays it: the rain drips it (0), it lights six columns one after the other (6), the beast hums it (12), the columns and the water play it in canon (14), a drop splits white into it (20). README.md says what is where.
#include "kit.h"
#include <array>

namespace {
constexpr double S = double(S16) / SR, BEAT = 4 * S;                   // a sixteenth, a beat, in seconds
long smp(double s) { return std::lround(s * S16); }                  // sixteenths -> samples
void cut(St& x, long a, int f = 48) { for (long i = std::max(0l, a - f); i < x.n(); i++) { const float g = i < a ? float((a - i) / double(f)) : 0; x.l[i] *= g; x.r[i] *= g; } }   // nothing after sample a
template <class G> void shape(St& x, G g) { for (int i = 0; i < x.n(); i++) { const float k = float(g(double(i) / SR)); x.l[i] *= k; x.r[i] *= k; } }     // g(seconds)
St longer(St x, long n) { x.l.resize(n); x.r.resize(n); return x; }

// ================================================================ rain. TIME runs from 1 to 13 000 000 in bar 2; matter's own seconds pass ever slower, and with them every sound that water makes
struct Time { std::vector<double> own, pace; };                        // for every sample since 0.0: matter's seconds, and how slow they are
Time clockwork(int n, bool stops) { Time t; double o = 0; for (int i = 0; i <= n; i++) { const double u = double(i) / BAR - 2, p = u <= 0 || !stops ? 1 : std::exp(std::log(13e6) * std::pow(std::min(u, 1.), 1.6)); t.own.push_back(o); t.pace.push_back(p); o += 1 / p / SR; } return t; }
const Time& brake() { static const Time t = clockwork(3 * BAR, true); return t; }
struct Grain { double at, f, tau, a, ph, pan, up = 0; };               // one ring of water, in matter's seconds and Hz; up: how much its pitch rises within tau. It may lie far above hearing: when time is slow enough, it comes down to us
St water(const std::vector<Grain>& g, int n, const Time& T) {
  std::vector<St> part(threads()); par(int(part.size()), [&](int k) { part[k] = St(n); St& y = part[k];
    for (size_t j = k; j < g.size(); j += part.size()) { const Grain& q = g[j]; long i = std::lower_bound(T.own.begin(), T.own.end(), q.at) - T.own.begin(); const double L = std::cos((q.pan + 1) * PI / 4) * 1.414, R = std::sin((q.pan + 1) * PI / 4) * 1.414;
      while (i < n && q.f / T.pace[i] > 19000) i++;
      for (; i < n; i++) { const double x = T.own[i] - q.at; if (x > 7 * q.tau) break; const double v = q.a * std::exp(-x / q.tau) * (1 - std::exp(-x * q.f * 6)) * std::sin(TAU * q.f * x * (1 + .5 * q.up * x / q.tau) + q.ph) * (1 - smooth(14000, 19000, q.f / T.pace[i])); y.l[i] += float(v * L); y.r[i] += float(v * R); } } });
  St y(n); for (auto& p : part) add(y, p, 0); return y; }
// a drop falls, d metres from us. Into the pool: the tap, then the bubble it leaves, which rises and shrinks; on stone: a dull tap and splinters. micro: how loud is what lies above hearing; wet: how many swings the bubble makes
void drop(std::vector<Grain>& g, Rng& r, double at, double mm, double a, double pan, double micro, double d = 1, double swings = 1.8, bool pool = true) {
  const double f = 3260 / mm, air = std::exp(-(d - 1) / 9); a /= d;
  if (pool) { g.push_back({at, f * 1.9, .9 / f, a * air, r.u() * TAU, pan}); if (r.u() < .6) { const double b = r.in(.6, 1.4) * swings / f; g.push_back({at + .001 + .004 * r.u(), f * r.in(.8, 1.3), b, a * .9, 0, pan, .10}); } }
  else for (int k = 0; k < 3; k++) g.push_back({at, r.in(420, 1900), r.in(.7, 1.3) / 1100, a * r.in(.3, .8), r.u() * TAU, pan});
  for (int k = 0; k < 5; k++) g.push_back({at + .006 * r.u() * r.u(), 3400 * std::pow(4, r.u()), r.in(.6, 1.5) / 6000, a * .7 * r.u() * air * air, r.u() * TAU, clamp(pan + .3 * r.b(), -1, 1)});
  if (micro) for (int k = 0; k < 26; k++) { const double w = 9000 * std::pow(2., 9 * r.u()), d = k < 9 ? 0 : 30 / w * std::pow(40., r.u()); g.push_back({at + d, w, r.in(.6, 1.6) / w, micro * a * (k < 9 ? .55 : .35 * r.u()), r.u() * TAU, clamp(pan + .5 * r.b(), -1, 1)}); } }
const double STEPS[] = {3.7, 4.2, 4.8, 5.6, 6.6, 8};                    // the last drops of the rain, in sixteenths after 2.0. So slow a drop is a blow on a drum
std::vector<Grain> shower(uint64_t seed, const Time& T, double until, double brakes) {   // ever denser, near and far; until, brakes: matter's seconds
  std::vector<Grain> g; Rng r(seed); for (double t = 0; t < until;) { const double u = clamp(t / brakes, 0, 1), dense = mix(55, 1500, std::pow(u, 1.6)); t += -std::log(1 - r.u()) / dense; const double mm = .28 + .55 * -std::log(1 - .985 * r.u()), d = .7 + 9 * std::pow(r.u(), .6);
    drop(g, r, t, mm, std::pow(mm / 2, .9) * r.in(.4, 1) * 2, mix(.35, 1, smooth(brakes, until, t)) * r.b() * std::min(1., .4 + d / 5), t > brakes - .02 ? 1 : 0, d, t > brakes - .01 ? 1.3 : 3.4, r.u() < .78); }
  if (&T == &brake()) for (int k = 0; k < 6; k++) { const long i = 2 * BAR + smp(STEPS[k]); const double at = T.own[i], z = T.pace[i], f = mix(230, 125, k / 5.) * z, pan = (k & 1 ? .5 : -.5) * (1 - k / 5.);
    g.push_back({at, f, 2.25 / f, .3 * (.9 + .35 * k), 0, pan * .4}); g.push_back({at, f * 2.7, 2 / f, .12, 1, pan}); drop(g, r, at, .8, 1.3, pan, 1.1);
    for (int j = 0; j < 40; j++) { const double w = z * 90 * std::pow(50., r.u()); g.push_back({at + .004 / z * r.u(), w, r.in(1, 2.6) / w, (.5 + .16 * k) * std::pow(w / z / 90, -.42) * r.in(.4, 1), r.u() * TAU, clamp(pan + .5 * r.b(), -1, 1)}); } }   // a slab of water that is hit: everything from 90 Hz up, dead after two swings
  return g; }
const double M[6][3] = {{0, 6, 0}, {6, 3, 1}, {9, 4, 2}, {13, 3, 3}, {16, 4, 4}, {20, 12, 5}}; const char* const NOTE[6] = {"F", "C", "Db", "A", "Bb", "Gb"};   // the theme: position, length in sixteenths
const char* const ROW[6] = {"F3", "C3", "Db3", "A2", "Bb2", "Gb3"};     // and as the columns sing it

St opening() {                                                          // bars 0-3: the rain, the hall it falls in, the breath of the well, the heavy drops that already have the theme's rhythm. All of it on matter's clock
  const Time& T = brake(); const int n = 3 * BAR, m = 2 * BAR + int(.5 * SR); const double two = 2. * BAR / SR; const Time real = clockwork(m, false); auto rise = [&](double t) { return db(-15 + 15 * smooth(-.1, two, t)); };
  St dry = water(shower(1, T, T.own[2 * BAR + smp(3.2)], two), n, T); shape(dry, [&](double t) { return rise(t); });
  St nat = water(shower(2, real, m / double(SR), two), m, real); shape(nat, rise);
  Rng r(5); St tap(m); for (int k = 0; k < 5; k++) { const double f = hz(std::string(NOTE[k]) + (k == 0 || k == 3 || k == 4 ? "2" : "3")), at = M[k][0] * S, pan = k & 1 ? .35 : -.3; std::vector<Grain> g; drop(g, r, at, 2.2, 1, pan, 0); drop(g, r, at + .001, 1.2, .8, pan, 0); add(tap, water(g, m, real), 0, 1);
    for (long i = smp(M[k][0]), e = i + long(.075 * SR), j = i; j < e; j++) { const double t = double(j - i) / SR; const float v = float(.9 * std::sin(TAU * f * t * (1 + .25 * std::exp(-t / .006))) * std::sin(PI * std::min(1., t / .075)) * std::exp(-t / .05)); tap.l[j] += v * (1 - .3f * float(pan)); tap.r[j] += v * (1 + .3f * float(pan)); } }
  St air(m); for (int c = 0; c < 2; c++) { Rng q(70 + c), q0(69); Svf f[4]; const double hzs[4] = {hz("F1"), hz("F2"), hz("C3"), hz("F3")}, a[4] = {1, .8, .35, .12}; for (int k = 0; k < 4; k++) f[k].set(hzs[k], 28); for (int i = 0; i < m; i++) { const double w = q.g() * .6 + q0.g() * .8; double v = 0; for (int k = 0; k < 4; k++) { f[k](w); v += a[k] * f[k].bp; } air[c][i] = float(v * smooth(0, two, double(i) / SR)); } }   // the shaft hums, as every well does under wind
  St room = nat; add(room, tap, 0, 1.6); room = wet(room, hall("drop_close", 6.5), 60, m); St far(m); add(far, loud(room, -33, 0, 2 * BAR), 0); add(far, loud(air, -40, BAR, 2 * BAR), 0); add(far, tap, 0, .12);
  far = warp(longer(far, n), [&](double t) { return T.own[std::min<long>(n, std::lround(t * SR))]; });
  St y(n); add(y, loud(dry, -33, BAR, 2 * BAR), 0); add(y, far, 0); run(y, Bq::hp(22, .7)); run(y, Bq::hp(22, .7)); lowMono(y, 120); cut(y, 2 * BAR + smp(11), 4800); return y; }

// ================================================================ light that falls, and stone and iron that it strikes
St stone(double size, double hard, uint64_t seed) { auto m = slab(); for (auto& k : m) { k.f /= size; k.tau *= std::sqrt(size); } St y = strike(m, .34 * size, seed, hard), d = grit(.16, .02, seed + 1, 1400, 7000); d = longer(d, y.n()); y = norm(y); add(y, d, 0, .6 * hard); fadeEnd(y, 5); return norm(y); }
// 3.73-4.0: the front of the light, 10.5 m above the water at first, comes down at one speed like something solid. It strikes every drop that hangs in its way; the air under it is a pipe that gets shorter, as in a bottle that is filled
St falling() {
  const double T = .27 * BAR / SR, gap = .024; const int n = int(T * SR); Rng r(33); auto high = [&](double t) { return 10.5 * (1 - t / T); }; auto near = [&](double t) { const double h = high(t); return 1.5 / std::sqrt(h * h + 1.5 * 1.5); };
  std::vector<Grain> g; for (double t = 0; t < T;) { t += -std::log(1 - r.u()) / 900; const double d = 1 / near(t) * r.in(.7, 2.2) * 1.5, mm = .3 + .8 * -std::log(1 - .97 * r.u()); drop(g, r, t, mm, std::pow(mm / 2, .6) * 2, r.b() * mix(.2, 1, near(t)), 0, d, 1.2, r.u() < .5); }
  static const Time real = clockwork(n, false); St tick = water(g, n, real), y(n), rail(int(.10 * SR)); for (int c = 0; c < 2; c++) for (int k = 0; k < 60; k++) { const double f = 240 * std::pow(20., (k + r.u()) / 60); ring(rail[c].data(), rail.n(), 0, {f * (1 + .006 * c), .010 + .03 * r.u() * std::pow(240 / f, .4), r.in(.3, 1) * std::pow(f / 240, -.5), r.u() * TAU, 6e-5}); }
  add(y, norm(tick), 0, .9); add(y, norm(convolve(tick, rail, n)), 0, .55);
  St up(n); for (int c = 0; c < 2; c++) { Rng q(3 + c), q0(5); Svf a, b; for (int i = 0; i < n; i++) { const double t = double(i) / SR, h = std::max(.25, high(t)); if (i % 16 == 0) { a.set(clamp(343 / (4 * (h + .3)), 30, 260), 5); b.set(clamp(343 * 3 / (4 * (h + .3)), 60, 700), 5); } const double w = q.g() * .5 + q0.g() * .8; a(w); b(w); up[c][i] = float((a.bp + .35 * b.bp) * std::pow(near(t), .8)); } } add(y, norm(up), 0, .85);
  cut(y, n - long(gap * SR), 60); return norm(y); }
// where it lands: a door of iron on stone, dry. low: how long F1 rings, s; ring: how long the iron does; chord: the iron is tuned to it
St slam(double low, double ring, uint64_t seed, const std::vector<const char*>& chord, double hard, double splash) {
  const int n = int((std::max(low * 3.5, ring) + .1) * SR); St y(n); Low l = lows(n, {{0, 1, hz("F1")}}, [](double) { return hz("F1"); }, [=](double t) { return std::exp(-t / low); }); add(y, St(l.kick), 0, .72); add(y, St(l.sub), 0, .50);
  add(y, St(knock(1, seed)), 0, .6); add(y, stone(3.6, .9, seed + 2), 0, .8); add(y, stone(1.7, .9, seed + 9), 0, .5); { V c = snare(1, seed + 3); run(c, Lr4(900, true)); add(y, St(c), 0, .30); }
  std::vector<Mode> m; for (auto* c : chord) for (int k = 0; k < 2; k++) m.push_back({hz(c) * (1 + (k ? .0016 : -.0012)), 1.5 * std::pow(100 / hz(c), .3), std::pow(hz(c) / 100, -.3), k ? .5 : -.5}); St g = norm(strike(m, ring + .1, seed, .2)); add(g, norm(strike(gate(), ring + .1, seed + 5, hard)), 0, 1.8); shape(g, [=](double t) { return .32 * (1 - smooth(ring * .5, ring, t)); }); add(y, g, 0);
  if (splash > 0) { St d = drops(1.2, 2200, .5, 8, 2.4, .20, seed + 4); run(d, Bq::hp(500, .7)); add(y, norm(d), 0, .45 * splash); } for (int c = 0; c < 2; c++) at8(y[c], [](double v) { return std::tanh(1.1 * v); }); return y; }
St clunk(uint64_t seed) {                                               // one row of columns, struck by light: a dull block with the switch of a giant lamp in it
  St y(int(.5 * SR)); for (auto [f, tau, a] : {std::tuple{96., .055, 1.}, {210., .040, .7}, {340., .030, .45}}) { V v(y.n()); ring(v.data(), y.n(), 0, {f, tau, a, .3, 2e-4, .25, .012}); add(y, St(v), 0); } add(y, stone(1.9, .5, seed), 0, .8);
  std::vector<Mode> g; for (auto& k : gate()) if (k.f > 380) g.push_back({k.f * .8, k.tau * .09, k.a, k.pan}); St c = norm(strike(g, .12, seed, .5)); add(y, c, 0, .30); add(y, c, int(.011 * SR), .18); return norm(y); }

// ================================================================ 6.0: every row of columns is a string of the hall, and light plays it
St pillarA(double f, double sec, uint64_t seed) {                       // a giant who hums behind closed lips
  Throat o = Throat().calm(); o.size = .55; o.uni = .7; o.det = 7; o.low = .5; o.hp = 60; o.flat = .3; o.teeth = .1; o.wind = .25; o.notch = .5; o.fold = .3; o.chest = 1.4; Rng r(seed); const double a = r.u() * TAU, b = r.in(.5, .9);
  return norm(throat(long(sec * SR), [=](double t) { return f * (1 + .0025 * std::sin(TAU * .37 * t + a)); }, [=](double) { return f; }, [=](double t) { return (.34 + .10 * std::sin(TAU * b * t + a)) * smooth(0, .06, t); }, [=](double t) { return blend(vowel('u', .55), vowel('o', .55), .5 + .5 * std::sin(TAU * .31 * t + a)); }, o, seed)); }
St pillarB(double f, double sec, uint64_t seed, double pure = 1) {                       // wind over a bar of iron: noise through its own modes, so it breathes and never repeats
  static const double M[][3] = {{.5, 40, .25}, {1, 90, 1}, {2.0, 90, .5}, {2.756, 80, .55}, {3.01, 80, .25}, {5.404, 90, .30}, {8.933, 100, .16}, {13.34, 100, .08}}; const int n = int(sec * SR); St y(n); Rng w0(seed); std::vector<float> c0(n); for (auto& v : c0) v = float(w0.g());
  for (int c = 0; c < 2; c++) { Rng w(seed * 3 + c + 1); Svf q[8][2]; for (int k = 0; k < 8; k++) for (int j = 0; j < 2; j++) q[k][j].set(f * M[k][0] * (1 + (j ? .0022 : -.0018) * (c ? 1.3 : 1)), M[k][1] * (k == 1 || k == 2 || k == 4 ? pure : 1)); for (int i = 0; i < n; i++) { const double t = double(i) / SR, v = (.7 * c0[i] + .7 * w.g()) * (1 + 3 * std::exp(-t / .03)); double s = 0; for (int k = 0; k < 8; k++) for (int j = 0; j < 2; j++) { q[k][j](v); s += q[k][j].bp * M[k][2] * std::sqrt(M[k][0]); } y[c][i] = float(s); } }
  { double e = std::max(rms(y.l), 1e-9); for (int c = 0; c < 2; c++) for (auto& v : y[c]) v = float(std::tanh(v / e * .45)); } return norm(y); }

// ================================================================ 10.0: four knocks on the door of the hall
St ram(double force, uint64_t seed, double ring) {                     // ring: seconds until the iron is choked
  const int n = int((ring + .02) * SR); St y(n); Low l = lows(n, {{0, .75 + .25 * force, hz("F1")}}, [](double) { return hz("F1"); }, [](double) { return 0.; }); add(y, St(l.kick), 0, .9); add(y, St(knock(force, seed)), 0, .6); add(y, stone(2.4, .5 + .5 * force, seed + 1), 0, .6 * force);
  St g = norm(strike(gate(), ring + .02, seed + 2, .35 + .5 * force)); add(y, g, 0, .75 * force); { V c = snare(1, seed + 3); run(c, Lr4(1200, true)); add(y, St(c), 0, .25 * force); }
  for (int c = 0; c < 2; c++) at8(y[c], [](double v) { return std::tanh(1.4 * v); }); shape(y, [=](double t) { return 1 - smooth(ring - .004, ring, t); }); return y; }

// ================================================================ 12-24: small things of the first beat
// The beast with its mouth shut: everything leaves through the nose, one deep resonance that hums and little above it. Its false cords, which no man uses, beat at half the pitch, and it purrs, about 26 times a second and never evenly
St murmur(double f, double sec, double vel, uint64_t seed) {
  const double WILD = 1.6; const int n = int(sec * SR); St y(n); Rng r(seed * 7 + 1), w(seed * 7 + 2), b(seed * 7 + 3); V br(n), body(n); double z = 0, z2 = 0, purr = r.u() * TAU, cp = 0, e0 = 0; const double tune = r.in(-.5, .5);
  static const double CH[8][3] = {{143, 9, -10}, {236, 8, -11}, {391, 6.5, -13}, {547, 5.5, -14}, {812, 4.5, -18}, {1180, 3.6, -20}, {1630, 3, -24}, {2390, 2.2, -27}};
  int k = 0; for (double t = .0005; t < sec; k++) {
    const double u = t / sec, e = vel * (1 - std::exp(-t / .016)) * std::pow(clamp(1 - u, 0, 1), .30); z = .86 * z + .51 * w.g(); z2 = .7 * z2 + .71 * w.g();
    const double cents = -210 * std::exp(-t / .028) + 14 * WILD * z - 45 * smooth(.7, 1, u), ff = f * std::pow(2., cents / 1200); purr += TAU * (26 + 3 * z2) / ff; const bool odd = k & 1;
    const double g = e * (1 + .08 * WILD * w.g()) * (odd ? 1 - .42 * WILD * (.6 + .4 * u) : 1) * (1 - .34 * WILD * (.5 - .5 * std::cos(purr)) * (1 + .4 * z2)), at = (t + (odd ? .055 * WILD / f : 0) + .004 * r.g() / f) * SR, open = .5 + .5 * std::sin(TAU * (.8 * u + tune));   // open: the tongue behind the shut lips
    const double F[6] = {205 + 30 * open, 470 + 150 * open, 1010 - 160 * open, 1620, 2300, 3100}, B[6] = {42, 70, 105, 140, 190, 260}, A[6] = {0, -7, -13, -21, -27, -33};
    for (int c = 0; c < 2; c++) { for (int i = 0; i < 6; i++) ring(y[c].data(), n, at, {F[i] * (1 + (c ? .004 : -.004) * (i > 1)), 1 / (PI * B[i]), db(A[i] - 9 * (1 - e) * (i > 0)), 0, i ? 2.4e-4 : 9e-4}, g); for (auto& m : CH) ring(y[c].data(), n, at, {m[0] * (1 + .003 * r.b()), m[1] / 1000, db(m[2]), .3, 2e-4}, g); }
    const long c0 = long(t * SR), c1 = std::min<long>(n, long((t + 1 / ff) * SR)); for (long i = c0; i < c1; i++) { const double x = mix(e0, g, double(i - c0) / std::max(1l, c1 - c0)); body[i] = float(x * (.42 * std::sin(cp) + .30 * std::sin(2 * cp + .4) + .10 * std::sin(3 * cp + 1))); cp += TAU * ff / SR; br[i] += float(b.b() * g * (.25 + .75 * std::exp(-(i - c0) / (.0022 * SR)))); } e0 = g; t += 1 / ff; }
  Svf n1, n2; n1.set(520, 2.2); n2.set(1500, 1.2); for (int i = 0; i < n; i++) { n1(br[i]); n2(br[i]); const float h = float(body[i] + .16 * n1.bp + .07 * n2.bp); y.l[i] += h; y.r[i] += h; }
  for (int c = 0; c < 2; c++) run(y[c], Bq::hp(62, .7)); y = norm(y); for (int c = 0; c < 2; c++) at8(y[c], [](double v) { return std::tanh(1.3 * v); }); fadeEnd(y, 3); return y; }
St beast(const Syl& y, uint64_t id, double open = .55) {                 // the closed mouth, and under it a little (open) of the throat that will be heard in bar 32; as loud as growl()
  St x = growl(y, id), m = murmur(y.f, y.len * S, .55 + .5 * y.vel, id), o(x.n()); add(o, m, 0, (1.15 - .55 * open) * rms(x.l) / std::max(1e-9, rms(m.l))); add(o, x, 0, open); return o; }
void hum(Part& p, int bar, const std::string& line, double dB = 9, std::function<double(double)> note = nullptr, double open = .55) {   // notes as in say(), sung behind the teeth
  if (!note) note = [bar](double s) { return hz(motif(bar % 2 ? 33 : 32, s)); };
  for (Syl y : lyrics(line, note)) { const uint64_t id = uint64_t(bar * 100 + y.s); p.put("growl", bar, y.s, dB - 1, [=] { return beast(y, id, open); }); p.sub(bar, y.s, y.len, y.f < 75 ? y.f : y.f / 2, .85); p.event("wob", bar, y.s, y.vel, y.f, y.len);
    if (y.room) p.put("rooms", bar, y.s, dB, [=] { St x = beast(y, id, open), w = wet(x, walls(y.room, y.f, id), 260); scale(w, 1.1 * rms(x.l) / std::max(1e-6, rms(w.l)) * (y.room == 'h' ? .62 : .48)); width(w, [](int) { return .9; }); fadeEnd(w, 3); return w; }); } }
St ground(double sec, const std::vector<const char*>& notes, uint64_t seed) {   // the floor under the beat: the columns of bar 6 still sing, far down and hardly to be heard. It is there when the beast is silent, and gone where nothing shall be
  St x(int(sec * SR)); double a = 1; for (size_t k = 0; k < notes.size(); k++, a *= .62) add(x, pillarB(hz(notes[k]), sec, seed + k, 2), 0, a); run(x, Bq::lp(500, .7)); return loud(x, -20); }
St rattle() {                                                           // 16.0.2-17.1, eight dry shells that hit one another, as on a snake's tail: 64ths, a burst on every stroke of the rhythm under everything, once around the head; on 17.0, close by, twice as fast
  const int n = int(18 * S16); St y(n); Rng r(1600); static const int AKSAK[] = {0, 2, 4, 6, 9, 11, 13};
  for (double s = 0; s < 17.9; s += s < 14 ? .25 : .125) { const double u = s / 18, b = std::fmod(s + 2, 16), side = .95 * std::cos(PI * 1.5 * u); double since = 9; for (int a : AKSAK) if (b >= a) since = b - a; const double g = std::pow(u, 1.4) * std::exp(-since / .7) * r.in(.75, 1);
    for (int j = 0; j < 10; j++) { const double at = (s * S + .012 * std::pow(r.u(), 1.6)) * SR, f = 2500 * std::pow(4.8, r.u()), pn = clamp(side + .25 * r.b(), -1, 1); Ring q{f, r.in(.8, 2.2) / f, g * r.in(.2, 1) * std::pow(f / 5000, .3), r.u() * TAU, 2e-5}; ring(y.l.data(), n, at, q, 1 - .85 * pn); ring(y.r.data(), n, at, q, 1 + .85 * pn); } }
  run(y, Bq::hp(1800, .7)); return norm(y); }
St drawnIn() {                                                          // the column of 14.0 and the hall behind it, backwards: they come out of the dark and stop just before the blow
  const int n = int((4 * S - .041) * SR); St x = pillarB(hz("F2"), 2.2 * S, 1400, 2); shape(x, [](double t) { return std::exp(-t / .12); }); x = longer(x, n); add(x, clunk(1480), 0, .5); St w = wet(x, hall("drop_close", 5, 4), 60, n), y(n); add(y, norm(x), 0, .4); add(y, norm(w), 0, .8);
  for (int c = 0; c < 2; c++) std::reverse(y[c].begin(), y[c].end()); run(y, Bq::lp(1400, .7)); shape(y, [=](double t) { return std::pow(clamp(t * SR / n, 0, 1), 1.3); }); lowMono(y, 150); fadeEnd(y, 3); return norm(y); }
void dive(St& x, long a, long b) {                                      // from sample a on the water closes over x: first its top goes, at b only the bottom is left
  for (int c = 0; c < 2; c++) { Svf f, g; for (long i = a; i < std::min<long>(b, x.n()); i++) { const double u = double(i - a) / (b - a); if ((i - a) % 32 == 0) { const double h = glide(12000, 320, std::pow(smooth(-.15, .95, u), .8)); f.set(h, .6); g.set(h, .8); } f(x[c][i]); g(f.lp); x[c][i] = float(mix(x[c][i], g.lp, smooth(0, .03, u))); } } }
St gateOpens(double sec) {                                              // 12.0: the bolt, the slab that swings on its hinge, and behind them a room that grows from a coffin to the hall
  const int n = int(sec * SR); St x(n); add(x, stone(3, 1, 121), 0, .8); std::vector<Mode> g; for (auto k : gate()) { k.tau *= .16; g.push_back(k); } St b = norm(strike(g, .4, 122, .9)); add(x, b, 0, .8); add(x, b, int(.5 * S16), .35); add(x, drops(.4, 500, .4, 4, 2.4, .08, 123), 0, .2);
  St h(n); Rng r(125); const double T = .62 * sec; for (double t = .03; t < T;) { const double u = t / T, v = std::sin(PI * std::pow(u, .6)) * r.in(.7, 1); for (int k = 0; k < 14; k++) { const double f = 118 * std::pow(1.42, k) * (1 + .02 * r.b()), pn = .5 * r.b(); Ring q{f, 6 / (f + 160), v * std::pow(f / 118, -.55), r.u(), 2e-4}; ring(h.l.data(), n, t * SR, q, 1 - pn); ring(h.r.data(), n, t * SR, q, 1 + pn); } t += (1 + .12 * r.g()) / glide(24, 52, std::sin(PI * u)); }   // iron sticks and slips, 24 to 52 times a second
  add(x, norm(h), 0, .5);
  St w = x; add(w, grit(sec * .8, .5, 124, 500, 5000), 0, .35); w = room(w, [=](double t) { return .06 * std::pow(26., smooth(0, .75 * sec, t)); }, 2.2, [=](double t) { return glide(7500, 2600, clamp(t / sec, 0, 1)); }, 12); run(w, Bq::hp(110, .7)); St y(n); add(y, x, 0, .55); add(y, norm(w), 0, .75); fadeEnd(y, 4); return norm(y); }

// ================================================================ 18-22: glass. White light is one note with all its harmonics, so closely together that they are one thing. In the water every harmonic bends by itself, to the nearest tone of a dark chord:
// F with its natural fifth becomes F A Db, B flat with its natural major third becomes minor. At the far wall each of them opens like a fan: red down and to the left, violet up and to the right
struct Ray { double t, f, a, rise, fall, f0, at, glide, p0, p1, pT, glint = 0; };   // start s, Hz at last, level, attack s (negative: it swells for so long before t), decay s; it begins at f0 Hz and moves to f, from `at` to at + glide s after its beginning; pan from p0 to p1 within pT s; glint 0..1: how much of it comes as flashes, like the bright lines on the floor of a pool
St glass(const std::vector<Ray>& rays, double seconds, uint64_t seed) { // each a pure tone with a twin that beats against it, as every glass has, and the finger that rubs it
  const int n = int(seconds * SR); std::vector<St> part(threads()); par(int(part.size()), [&](int w) { part[w] = St(n);
    for (size_t j = w; j < rays.size(); j += part.size()) { const Ray& q = rays[j]; Rng r(seed * 977 + j); const double split = r.in(.2, .8), ph1 = r.u() * .8, pre = q.rise < 0 ? -q.rise : 0, bend = std::log(q.f / q.f0); double a1 = r.u() * TAU, a2 = a1; Svf rub; rub.set(q.f, 40); double wob = 0, goal = 0, g0 = r.in(0, .5), gl = r.in(.12, .4);
      for (long i = std::max(0l, long((q.t - pre) * SR)), e = std::min<long>(n, long((q.t + 6.5 * q.fall) * SR)); i < e; i++) {
        const double x = double(i) / SR - q.t; if (i % 2400 == 0) goal = r.b(); wob += (goal - wob) * .0002; const double f = q.f0 * std::exp(bend * smooth(q.at, q.at + q.glide, x + pre)) * (1 + .0005 * wob); a1 += TAU * (f + split / 2) / SR; a2 += TAU * (f - split / 2) / SR;
        const double env = (x < 0 ? (pre > 0 ? std::pow(clamp(1 + x / pre, 0, 1), 2.2) : 0.) : (q.rise < 0 ? 1 : 1 - std::exp(-x / q.rise)) * std::exp(-x / q.fall)) * (1 + .18 * wob) * (q.glint > 0 ? 1 - q.glint + q.glint * 2.4 * (x > g0 && x < g0 + gl ? std::pow(std::sin(PI * (x - g0) / gl), 2) : 0) : 1), pan = mix(q.p0, q.p1, smooth(0, q.pT, x + pre)); rub(r.b()); if (x > g0 + gl) { g0 = x - .3 * std::log(1 - r.u()); gl = r.in(.12, .4); } const double s1 = std::sin(a1), s2 = std::sin(a2 + ph1), z = .15 * rub.bp;
        part[w].l[i] += float(q.a * env * ((.62 * s1 + .38 * s2 + z) * std::cos((pan + 1) * PI / 4) * 1.414)); part[w].r[i] += float(q.a * env * ((.38 * s1 + .62 * s2 + z) * std::sin((pan + 1) * PI / 4) * 1.414)); } } });
  St y(n); for (auto& q : part) add(y, q, 0); return y; }
double tone(double f, const std::vector<const char*>& chord, int step) {   // the tone of the chord nearest to f, or `step` tones above it
  std::vector<double> t; for (auto* c : chord) for (int o = 2; o < 9; o++) t.push_back(hz(std::string(c) + char('0' + o))); std::sort(t.begin(), t.end()); size_t k = 0; for (size_t i = 0; i < t.size(); i++) if (std::abs(std::log(t[i] / f)) < std::abs(std::log(t[k] / f))) k = i; return t[size_t(clamp(double(k) + step, 0, double(t.size() - 1)))]; }
St prism(int what = 7) {                                                // what (for trials): 1 the fronts, 2 the fans, 4 the tune
  std::vector<Ray> v; Rng r(18); const std::vector<const char*> aug = {"F", "A", "Db"}, minor = {"Bb", "Db", "F"}; const double end = 16 * BEAT - .041;
  for (int j = 0; j < 4; j++) { const double t0 = 4 * j * BEAT, root = hz(j & 1 ? "Bb2" : "F2"), loud = j ? 1 : 1.5; const auto& chord = j & 1 ? minor : aug;
    if (what & 1) for (int k = 1; k <= 36 && root * k < 4300; k++) { const double f0 = root * k, u = std::log2(double(k)) / 5.2; v.push_back({t0, tone(f0, chord, 0), loud * .6 * std::pow(k, -.62) * r.in(.35, 1) * (k == 1 ? .5 : 1), .004, mix(1.05, .24, u), f0, (.10 + .4 * u) * BEAT, (.9 + 1.0 * r.u()) * BEAT, -.75 * (1 - .4 * u), mix(-.7, .8, u), 3 * BEAT, k < 3 ? 0 : .35 + .4 * u}); }
    if (what & 2 && j < 3) for (int h : {2, 3, 4, 5, 6, 8, 10, 12, 16}) for (int d = -2; d <= 2; d++) { const double f0 = root * h, f = tone(f0, chord, d), u = std::log2(h / 2.) / 3; if (f0 > 2500) continue;   // the wall is three beats away
        v.push_back({t0 + (3 + .05 * (d + 2)) * BEAT, f, loud * (j < 2 ? .17 : .10) * std::pow(f0 / 175, -.42) * (d ? 1 : .7) * r.in(.6, 1), .003, mix(1.7, .55, u), f0, .10 * BEAT, (1.5 + .5 * std::abs(d)) * BEAT, 0, .42 * d, 2 * BEAT, .25});
        if (j < 2) v.push_back({t0 + (6 + .30 * (d + 2)) * BEAT, f, loud * .05 * std::pow(f0 / 175, -.42) * r.in(.5, 1), .012, mix(.9, .35, u), f, 0, 1, .42 * d, -.42 * d, 2 * BEAT, .4}); } }   // and back at this side after six, every colour by itself
  if (what & 2) for (int h : {2, 3, 4, 6, 8, 12, 16}) for (int d = -2; d <= 2; d++) { const double f = hz("F2") * h; v.push_back({end, f, .24 * std::pow(f / 175, -.40) * r.in(.7, 1), -2.95 * BEAT, .05, tone(f, minor, d), .4 * BEAT, (2.0 + .1 * d) * BEAT, .42 * d, 0, 2.6 * BEAT, 0}); }   // 21.1-22.0: the fan closes, all colours run back into one white note
  if (what & 4) { const char* T[] = {"F5", "C5", "Db5", "A4", "Bb4", "Gb5"}; for (int k = 0; k < 6; k++) { const double t = (8 + M[k][0] / 4) * BEAT, f = hz(T[k]), pan = mix(-.6, .6, k / 5.);
      for (auto [h, a, d] : {std::tuple{1., .30, 1.7}, {2., .07, .9}, {.5, .09, 1.5}, {2.76, .045, .5}, {5.4, .02, .25}}) v.push_back({t, (k < 5 ? f : hz("F5")) * h, a, k ? -.22 : .02, d * (k < 5 ? 1 : 1.5), f * h, 1.3 * BEAT, 1.5 * BEAT, pan * .5, pan, 1, .15}); } }   // the theme; its last tone, G flat on 21.1, sinks to F: the answer on 22.0
  return glass(v, 16 * BEAT + 1, 18); }
}

// ================================================================ what is left while light is on its way: one tone, dark and soft
St hangs() {                                                            // 2.2-3.3: the rain's last blow does not end. Time stands, so its tone stands, a low dark F; on 3.1, when far up the light sets out, it leans to G flat
  const double T = 19.7 * S, lean = 12 * S; const int n = int(24 * S * SR); St x(n);
  for (auto [h, a, up] : {std::tuple{.5, .5, .20}, {1., 1., .12}, {2., .5, .20}, {3., .10, .30}, {4., .16, .45}, {6., .07, .6}, {8., .02, .8}}) for (int c = 0; c < 2; c++) for (int j : {-1, 1}) { double ph = h * (j + 2.2 * c); for (int i = 0; i < n; i++) { const double t = double(i) / SR; x[c][i] += float(a * std::sin(ph) * (1 - std::exp(-t / up))); ph += TAU * (h * hz("F2") * (1 + .4 * std::exp(-t / .05)) * std::pow(16 / 15., smooth(lean, lean + 2.5 * S, t)) + .06 * j) / SR; } }
  shape(x, [=](double t) { return (1 - smooth(T, T + .12, t)) * mix(1, .7, smooth(0, lean, t)) * mix(1, 1.6, smooth(lean, T, t)); }); St w = wet(x, hall("drop_close", 6.5), 40, n), y(n); add(y, norm(x), 0, .7); add(y, norm(w), 0, .5);
  lowMono(y, 150); cut(y, smp(24) - long(.024 * SR), 60); return loud(y, -36, smp(2), smp(12)); }
St thread() {                                                            // 8.2-10.0: the last of the six, G flat, is taken away as well, but its light is still under way. It loses its body first, then the iron in it, until a thread is left, far away in the middle
  const double T = 23 * S; const int n = int(T * SR); std::vector<Ray> v; const double f = hz("Gb3");
  for (auto [h, a, d] : {std::tuple{.5, .30, .5}, {1., 1., 2.4}, {2., .46, 3.4}, {2.756, .16, .6}, {3.01, .12, .7}, {5.404, .05, .35}}) v.push_back({3 * S, f * h, a, -3 * S, d, f * h, 0, 1, -.7, 0, 9 * S, 0});
  St x = glass(v, T, 810), w = wet(x, hall("drop_far", 6.5, 5), 60, n), y(n); add(y, norm(x), 0, .5); add(y, norm(w), 0, .8); run(y, Bq::lp(1500, .7)); y = loud(y, -29.5, smp(3), smp(11)); shape(y, [=](double t) { return db(-.6 * std::max(0., t / S - 7)) * (1 - smooth(T - 1.2 * S, T, t)); }); return y; }

void sec_00(Part& p) {
  const int n = p.n(); p.level(0, 0, 0);
  // ---- 0-3 rain, and it stops. 3.1 far up a point of light; 3.3 it falls
  p.put("water", 0, 0, -4, opening); p.fade("water", 1, 2, 4, 0, -5); p.fade("water", 1, 4, 8, -5, -5); p.fade("water", 1, 8, 12, -5, 0);
  for (int k = 0; k < 5; k++) p.event("plink", int(M[k][0]) / 16, std::fmod(M[k][0], 16), .4, hz("F3"), 1); for (double q : STEPS) p.event("plink", 2, q, .5, hz("F2"), 1); p.event("answer", 2, 0, .5, hz("F5"), 4);
  p.put("hangs", 2, 8, 0, hangs); p.call(1, 4); p.call(3, 4); p.call(11, 4); p.put("falls", 3, 16 * .73, -9, falling);
  p.put("flight", 3, 5, 0, [] { const int m = int(7 * S16); St x(m); for (int c = 0; c < 2; c++) { Rng q(31 + c); Lr4 lo(230, false), hi(45, true); for (int i = 0; i < m; i++) { const double u = double(i) / m; x[c][i] = float(hi(lo(q.g())) * std::pow(std::sin(PI * std::pow(u, .8)), 2) * (1 + (c ? .6 : -.6) * std::sin(TAU * u))); } } lowMono(x, 120); return loud(x, -44); });
  // ---- 4.0 it lands, dry: nothing but this spot is lit. A row of columns on every eighth, and with every row the room is larger; nearer and nearer, past us, and on beat 3 the end wall closes it: now the whole hall rings, until it is shut on 5.3
  p.put("law", 4, 0, -7, [] { return slam(.30, .9, 40, {"F2", "C3"}, .45, 1); }); p.event("boom", 4, 0, 1, hz("F1"), 4); p.event("answer", 4, 0, 1, hz("F1"), 4);
  { const char* R[] = {"row_w01", "row_w02", "row_w03", "row_w04", "row_w05"}; const double g[] = {-16, -13, -9.5, -6, -8.5}; for (int k = 0; k < 5; k++) { p.put("rows", 4, 2 * (k + 1), g[k], [=] { const double sec = .22 * (k + 2); return norm(wet(longer(clunk(60 + k), int(sec * SR)), hall(R[k], 6.5, sec, true), 40)); }); p.event("thud", 4, 2 * (k + 1), .5 + .1 * k, hz("F2"), 1); } }
  p.put("wall", 4, 12, -7, [] { const int m = int(17 * S16); St x = slam(.22, .7, 47, {"F2", "C3"}, .25, 0); run(x, Bq::lp(5200, .6)); add(x, stone(5, .6, 48), 0, .7); x = longer(x, m); St w = norm(wet(x, hall("drop_far", 6.5, 5), 55)); St y(m); add(y, x, 0, .55); add(y, w, 0, .85); return y; }); p.event("thud", 4, 12, 1, hz("F1"), 4); p.hole(5, 12, 4, "wall rows law", 6);
  // ---- 6.0 it comes from the left and stays: six rows, six notes. 8.0 it goes, and takes them away again in the same order; the water keeps them for a while
  p.put("law", 6, 0, -8, [] { return slam(.34, 1.1, 60, {"F2", "C3", "Gb3"}, .4, .3); }, -.5); p.event("boom", 6, 0, 1, hz("F1"), 32); p.event("boom", 8, 0, 0, hz("F1"), 1);
  { for (int k = 0; k < 6; k++) { const double at = 2 * (k + 1), pan = mix(-.85, .85, k / 5.); p.put("strings", 6, at, -24.5, [=] { St x = pillarB(hz(ROW[k]), 32 * S, 600 + k, 2), a = pillarA(hz(ROW[k]), 32 * S, 640 + k); add(x, a, 0, .5); run(x, Bq::shelf(3600, -14, true)); shape(x, [](double t) { return smooth(0, .02, t) * (1 + 1.8 * std::exp(-t / .20)) * mix(.55, 1.25, std::pow(t / (32 * S), 1.4)); }); cut(x, smp(32), 100); return x; }, pan);
      p.put("rows", 6, at, -13, [=] { return norm(wet(longer(clunk(620 + k), int(.7 * SR)), hall("drop_close", 4, .7, true), 60)); }, pan); p.event("thud", 6, at, .7, hz(ROW[k]), 1); p.event("strike", 6, at, .7, hz(ROW[k]), 32); } }
  p.put("air", 6, 0, 0, [] { const int m = int(32 * S16); St x(m); for (int c = 0; c < 2; c++) { Rng q(170 + c), q0(169); Svf f[3]; f[0].set(hz("F1"), 20); f[1].set(hz("F2"), 20); f[2].set(hz("C2"), 14); for (int i = 0; i < m; i++) { const double w = q.g() * .4 + q0.g() * .9; for (auto& z : f) z(w); x[c][i] = float(f[0].bp + .7 * f[1].bp + .4 * f[2].bp); } } x = loud(x, -31); shape(x, [&](double t) { return smooth(0, 1.2, t); }); cut(x, m, 48); return x; });
  // ---- 10.0 four knocks; they run out through the grid of columns, a row on every eighth. 11.1 the tape stands, then everything runs back into the lamp
  const double V4[] = {.85, .7, .8, 1}; for (int k = 0; k < 4; k++) { p.put("knocks", 10, k, -9.5, [=] { return ram(V4[k], 100 + 7 * k, k < 3 ? S : .8); }); p.event("boom", 10, k, V4[k], hz("F1"), 1); }
  for (int row = 1; row <= 10; row++) for (int k = 0; k < 4; k++) if (2 * row + k < 24) { const double far = row / 11.; p.put("rings", 10, 2 * row + k, -13 - 1.5 * row, [=] { St x = stone(2.2 - .5 * far, V4[k] * (.9 - .5 * far), 800 + 10 * row + k); add(x, clunk(900 + row), 0, .4); run(x, Bq::lp(7000 * std::pow(.12, far), .7)); St w = wet(longer(x, int(.6 * SR)), walls('h', 0, 0), 200); add(x, norm(w), 0, .4); return norm(x, V4[k]); }, (row & 1 ? -1 : 1) * std::min(.9, .25 + far)); p.event("thud", 10, 2 * row + k, V4[k] * (1 - .7 * far), hz("F2"), 1); }
  p.put("thread", 8, 9, 0, thread);
  p.put("air", 10, 4, -10, [] { St x = ground(28 * S, {"F1", "C2", "Gb2"}, 1001); shape(x, [](double t) { return smooth(0, 1.2, t); }); return x; });
  p.play();
  { St x = p.bus("strings"); std::swap(x.l, x.r); St w = wet(x, hall("drop_far", 6.5, 8), 60, n); run(w, Lr4(700, false)); w = warp(w, [&](double t) { return t + .0022 * std::sin(TAU * .55 * t) * smooth(p.sec(8), p.sec(8, 8), t); }); for (long i = 0; i < n; i++) { const float k = float(.55 * (1 - smooth(p.at(8, 12), p.at(9, 12), i))); w.l[i] *= k; w.r[i] *= k; } add(p.bus("mirror"), w, 0); }
  { St &k = p.bus("knocks"), w = wet(k, hall("drop_close", 5, 5), 90, n); add(p.bus("cave"), w, 0, .28); }
  for (const char* b : {"knocks", "cave", "rings", "air"}) { p.fade(b, 11, 9, 15.6, 0, -5); p.fade(b, 11, 15.6, 15.8, -5, -70); } p.narrow(11, 7, 12, 0, .15, 12000);
  p.scratch(11, 4, 2, 4, 0); p.scratch(11, 6, 10, 4, -2); p.hole(12, 0, 16, ""); p.zero(11, 15.8, 12, 0); }

// ================================================================ 21.1-24: light is a wave
// What was a tone is only very fast: when time brakes, one hears its crests one by one. x: beats since 22.0
struct Sea { double from; int n; std::vector<double> way; double x(double t) const { return t / BEAT - from; } };   // way: how many crests have passed at every sample; whole numbers are a crest that passes us, on 22.0, 22.1, 22.2 ...
Sea sea(double from, double to) { Sea q{from, int((from + to) * BEAT * SR), {}}; double w = 0; for (int i = 0; i < q.n; i++) { q.way.push_back(w); const double x = q.x(double(i) / SR); w += std::exp(.62 * std::pow(std::max(0., -x), 1.5)) / BEAT / SR; } const double at = q.way[size_t(std::lround(from * BEAT * SR))]; for (auto& v : q.way) v -= at; return q; }
double crest(double way, double narrow, double late = 0) { return std::exp(narrow * (std::cos(TAU * (way - late)) - 1)); }
double tall(double x) { static const double A[] = {1, .72, .70, .74, .80, .88, .95, 1.04, 1.1}; const double u = clamp(x, 0, 7.99); const int k = int(u); return mix(A[k], A[k + 1], smooth(.3, .7, u - k)); }   // over us on 22.0, then farther away, and nearer again until the wall
St waves() {                                                            // from far, over us, away again: the floor, the beast's hum on it, and the iron of bar 6. F, and from 23.1 on G flat
  const Sea q = sea(3, 8 - .041 / BEAT); const int n = q.n; auto up = [&](double t) { return std::pow(16 / 15., smooth(4.4, 4.6, q.x(t))); }; auto w = [&](double t) { return q.way[size_t(clamp(t * SR, 0, n - 1))]; }; auto in = [&](double t) { return smooth(-2.6, -.2, q.x(t)); };
  St y(n); { Low l = lows(n, {}, [&](double t) { return hz("F1") * up(t); }, [&](double t) { return in(t) * tall(q.x(t)) * crest(w(t), 1.2, .03); }); add(y, St(l.sub), 0, .5); }
  { Throat o = Throat().calm(); o.size = .3; o.wind = .06; o.teeth = .1; o.low = .5; o.uni = .7; o.det = 9; o.hp = 60;
    St h = throat(n, [&](double t) { return hz("F1") * up(t); }, [&](double t) { return hz("F1") * up(t); }, [&](double t) { return in(t) * tall(q.x(t)) * mix(.12, .8, crest(w(t), 1.3)); }, [&](double t) { return blend(vowel('u', o.size), vowel('o', o.size), crest(w(t), 1.5)); }, o, 2200);
    for (int c = 0; c < 2; c++) { Svf f[2]; for (int i = 0; i < n; i++) { if (i % 32 == 0) for (auto& z : f) z.set(glide(180, 900, crest(q.way[i], 1.5)), .6); f[0](h[c][i]); f[1](f[0].lp); h[c][i] = float(f[1].lp); } } add(y, norm(h), 0, .4); }
  for (int k = 0; k < 6; k++) { const char* const NOTES[6] = {"F2", "C3", "F3", "Gb2", "Db3", "Gb3"}; const bool late = k > 2; St x = pillarB(hz(NOTES[k]), n / double(SR), 2210 + k, 2); const double lag = -.05 * (k % 3), a = std::array{1., .7, .55}[k % 3];
    for (int i = 0; i < n; i++) { const double t = double(i) / SR, e = in(t) * tall(q.x(t)) * crest(q.way[i], 1.4, lag) * (late ? smooth(4.4, 4.6, q.x(t)) : 1 - smooth(4.4, 4.6, q.x(t))), pan = (k % 3) * .3 * std::sin(TAU * q.way[i]); x.l[i] *= float(e * std::cos((pan + 1) * PI / 4) * 1.414); x.r[i] *= float(e * std::sin((pan + 1) * PI / 4) * 1.414); } run(x, Bq::shelf(1200, -10, true)); add(y, x, 0, a * .22); }
  St s = deepSpace(y, 12); run(s, Lr4(700, false)); add(y, s, 0, .25); lowMono(y, 150); fadeEnd(y, 3); return y; }
St braked(St x, long a, long b) {                                       // the drop's glass from sample a on: the tape loses its speed, down to a quarter, and the slower it is the more it falls apart into crests. The one of 22.0 takes it with it
  const Sea q = sea(3, 1.5); const long o = b - std::lround(3 * BEAT * SR); std::vector<double> at; double p = 0; const int n = int(b + long(.9 * BEAT * SR) - a); for (int i = 0; i <= n; i++) { at.push_back(p / SR); p += std::pow(2., -2 * smooth(0, (b - a) * .92, i)); }
  St t(n); for (int c = 0; c < 2; c++) std::copy(x[c].begin() + a, x[c].begin() + a + n, t[c].begin()); t = warp(t, [&](double s) { return at[size_t(clamp(std::lround(s * SR), 0, n))]; }); x = longer(x, a + n);
  for (int i = 0; i < n; i++) { const double u = double(i) / (b - a), g = mix(1, crest(q.way[size_t(clamp(a + i - o, 0, q.n - 1))], 1.2), .9 * smooth(.15, .85, u)) * mix(1, 1.8, smooth(0, .8, u)) * (1 - smooth(1.15, n / double(b - a), u)), w = smooth(0, 48, i); for (int c = 0; c < 2; c++) x[c][a + i] = float(g * mix(x[c][a + i], t[c][i], w)); } return x; }

void sec_12(Part& p) {
  p.level(12, 0, -5); p.fade("kick", 12, 0, 96, 1, 1); p.fade("sub", 12, 0, 91.6, 3, 3); p.fade("sub", 12, 91.6, 92, 3, 0); p.like("door", "impact"); p.like("columns", "iron");
  // ---- 12-14 the door opens
  p.put("floor", 12, 0, -4, [] { return ground(96 * S, {"F1", "F2", "C2"}, 1201); });
  p.put("door", 12, 0, -5, [] { return gateOpens(7.6 * S); }); p.event("strike", 12, 0, 1, hz("F2"), 4);
  p.kick(12, 0, 1); p.kick(12, 10, .6); p.snare(12, 8, 1, 6); p.kick(13, 0, 1); p.kick(13, 4, .78); p.snare(13, 8, 1, 3);
  p.put("drawn", 13, 12, -12, drawnIn); p.hole(13, 12, 4, "hall rooms growl sub door floor", 6);   // and for one beat there is nothing but the first column of the canon, drawn in before it is struck
  hum(p, 12, "0+5buo4 6+2buu3 9+3buo4h 13+2buu3"); hum(p, 13, "0+3buo4 4+3.6buO5");
  // ---- 14-16 the canon in the mirror: everything comes back once, two beats later, from below. The first voice stops at 15.2; the water goes on alone
  p.kick(14, 0, 1); p.snare(14, 8, 1, 2); p.kick(15, 0, 1); p.kick(15, 4, .9);
  for (int k = 0; k < 6; k++) { const int bar = 14 + int(M[k][0]) / 16; const double at = std::fmod(M[k][0], 16), len = std::min(M[k][1], 4.) - .8, f = hz(ROW[k]) / 2; p.event("strike", bar, at, .8, f, len); p.put("columns", bar, at, -8, [=] {   // the six columns of bar 6, now struck
    St x = pillarB(f, len * S + .02, 1400 + k, 2); add(x, pillarA(f, len * S + .02, 1440 + k), 0, .4); shape(x, [=](double t) { return (1 - std::exp(-t / .002)) * (.55 + .45 * std::exp(-t / .12)) * (1 - smooth(len * S - .006, len * S, t)); }); St y = longer(clunk(1480 + k), std::max<long>(x.n(), int(.3 * SR))); scale(y, .8); run(x, Bq::shelf(900, -4, true)); add(y, x, 0, .9); return y; }, k & 1 ? .25 : -.25); }
  hum(p, 14, "0+5buo4 9+3buo4"); hum(p, 15, "0+3buo4"); p.later(13, 8, 15, 8, 8, -6, 1000, "kick snare hall smash growl sub columns rooms"); p.hole(15, 8, 8, "floor", 20);
  // ---- 16-18 Medusa. Snakes; and at 17.3 she looks at the beat, and it stands
  p.kick(16, 0, 1); p.kick(16, 10, .6); p.snare(16, 8, 1, 3); p.kick(17, 0, 1); p.snare(17, 8, 1, 8); hum(p, 16, "0+5buO5 6+2buo4 9+3buO5h 13+2buo4", 9, nullptr, .85); hum(p, 17, "0+3.6buO6 9+7guO6", 9, nullptr, .85); p.call(17, 4);
  p.put("snakes", 16, 2, -7, rattle);
  p.hole(17, 4, 4, ""); p.free("glass");
  p.bend(17, 12, 4, [](double x) { const double u = clamp(x - 12, 0, 4); return 12 + u - u * u / 8; });
  // ---- 18-22 inside the drop
  p.put("glass", 18, 0, 0, [] { St y = prism(), w = deepSpace(y, 12); V g(y.n(), 1.f); for (int j = 0; j < 4; j++) for (double b : {0., 3.}) dip(g, (4 * j + b) * BEAT, b ? .25 : .12, .10, 1, .03); w = norm(w); mul(w, g); add(y, w, 0, .8 * peak(y));   // every front and every burst strikes dry, then the water behind it blooms
    run(y, Bq::shelf(200, 7, false)); y = loud(y, -17, 0, 4 * BAR); return braked(y, 3 * BAR + smp(4.8), 4 * BAR); }); for (int k = 0; k < 4; k++) p.event("pad", 18 + k, 0, 1, hz(k & 1 ? "Bb3" : "A3"), 16);
  // ---- 22-24 the light itself: one long low crest on every beat, and nearly nothing between them. The landing on 24.0 belongs to the next section
  p.put("waves", 21, 4, 3, waves); for (int k = 0; k < 8; k++) p.event("pad", 22, 4 * k, tall(k) / 1.04, hz(k < 5 ? "F2" : "Gb2"), 4); p.call(23, 4); p.zero(23, 15.62, 24, 0);
  p.zero(17, 6, 17, 8 - 41 * 48. / S16);
  // ---- from 17.0 on we go towards the drop at her eye, and into it: the water closes over everything
  p.play(); for (const char* b : {"growl", "rooms", "snare", "hall", "snakes", "floor"}) dive(p.bus(b), p.at(17), p.at(18));
}
