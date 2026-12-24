// Bars 48-63: the slow, black heart. One being, one throat, no drums. The call was its fourth partial all along: 57 shows it, 61 leaves nothing else of it.
//   49.2 the light comes on: one blow of the beast, and it can sing (F C D flat); it holds its last note and grows until 52.0 | 52.0 the whole theme, and with every laser one voice more, 54.2 all of them
//   55.0 white: the chord, then only its hall, a door that opens seven times, each time farther away | 56.2 the white burst
//   57.0 the call's tone stays, and a voice gathers under and over it | 58.1 the whole hall opens, water 31 times too slow | 60.1.2 the jet | 61.542 all but one partial breaks away | 62.0 the well is a pipe
// Digital zero: 56.3.2-57.0, 61.3.2-62.0. Nothing before 49.1, nothing after 63.0.
#include "beast.h"
#include <array>

namespace {

// ================================================================ the being: one throat that sings. A train of glottal pulses, drawn one by one at 8x, through a mouth of fifteen resonances
struct Lf {                                                          // one period of the air that a voice lets through (Fant's model, its derivative); x: 0..1, the period. rd .3 pressed .. 2.7 only breath
  double te, ta, al, ep, w, e0;
  explicit Lf(double rd) {
    const double ra = (-1 + 4.8 * rd) / 100, rk = (22.4 + 11.8 * rd) / 100, rg = rk / 4 / (.11 * rd / (.5 + 1.2 * rk) - ra), tp = 1 / (2 * rg); te = std::min(tp * (1 + rk), .97); ta = std::max(ra, 1e-3); w = PI / tp;
    ep = 1 / ta; for (int i = 0; i < 30; i++) ep = (1 - std::exp(-ep * (1 - te))) / ta;
    const double k = std::exp(-ep * (1 - te)), back = -1 / (ep * ta) * ((1 - k) / ep - (1 - te) * k); double lo = -60, hi = 200;
    for (int i = 0; i < 60; i++) { al = (lo + hi) / 2; const double s = std::sin(w * te), c = std::cos(w * te), area = -((al * s - w * c) + w * std::exp(-al * te)) / (al * al + w * w) / s; (area + back > 0 ? lo : hi) = al; }
    e0 = -1 / std::sin(w * te); }
  double operator()(double x) const { return x < te ? e0 * std::exp(al * (x - te)) * std::sin(w * x) : -(std::exp(-ep * (x - te)) - std::exp(-ep * (1 - te))) / (ep * ta); }
  double open(double x) const { return x < te ? std::pow(std::sin(PI * x / te), 2) : 0; }
};
constexpr int NM = 24;                                                // resonances, at most
struct Lips { std::array<double, 5> f, b; double shut = 0; };         // the five that make the vowel, Hz and their widths, for a man's mouth; shut: lips closed 0..1
Lips lips(char c) {
  static const std::map<char, std::array<double, 5>> F = {{'m', {240, 860, 2050, 2800, 3500}}, {'u', {315, 650, 2200, 2800, 3500}}, {'o', {425, 770, 2350, 2800, 3500}}, {'O', {560, 900, 2400, 2820, 3500}}, {'a', {690, 1090, 2450, 2850, 3550}}, {'A', {660, 1480, 2400, 2900, 3600}}};
  Lips v{F.at(c), {62, 84, 125, 160, 210}}; if (c == 'm') v = {v.f, {55, 260, 300, 300, 300}, 1}; return v; }
Lips blend(const Lips& p, const Lips& q, double x) { Lips v; for (int i = 0; i < 5; i++) { v.f[i] = glide(p.f[i], q.f[i], x); v.b[i] = mix(p.b[i], q.b[i], x); } v.shut = mix(p.shut, q.shut, x); return v; }

double wander(double t, double rate, uint64_t seed) { const double x = t * rate + 1000; const long i = long(std::floor(x)); auto h = [&](long k) { Rng r(seed * 1000003 + uint64_t(k)); return r.b(); }; const double u = x - i; return mix(h(i), h(i + 1), u * u * (3 - 2 * u)); }   // slow noise, -1..1

struct Act { Fn f, e, rd, air, sub, rough, size; std::function<Lips(double)> mouth; double poles = 15, loose = .06; };   // what the throat does, over time in seconds: Hz; effort 0..1; pressed .. breathy; air beside the voice; the second pair of cords, which close every other time (an octave below); hoarse; mouth against a man's; loose: how much the mouth wanders by itself
St sing(const Act& a, double T, uint64_t seed, std::vector<double>* marks = nullptr) {   // marks: when every pulse began, s
  const long n = std::lround(T * SR), N = n * OS; V v(N), nz[2] = {V(N), V(N)}; Rng r(seed), q[2] = {Rng(seed * 3 + 1), Rng(seed * 3 + 2)}; double t = 0, z = 0, y = 0;
  for (int k = 0; t < T; k++) {
    const double e = a.e(t), f = a.f(t), h = a.rough(t), sub = a.sub(t); z = .7 * z + .7 * r.g(); y = .6 * y + .8 * r.g(); const bool odd = k & 1;
    const double P = 1 / f * (1 + clamp((.0020 + .016 * h) * z, -.1, .1)) * (1 + (odd ? .035 : -.035) * sub * h), g = e * (1 + (.018 + .13 * h) * y) * (odd ? 1 - .35 * sub : 1), at = t * SR8, per = P * SR8;
    if (marks) marks->push_back(t);
    if (e > 1e-4) { const Lf c(clamp(a.rd(t) * (odd ? 1 + .35 * sub : 1), .32, 2.7)); const double air = a.air(t);
      for (long i = long(std::ceil(at)); i < std::min(N, long(std::ceil(at + per))); i++) { const double x = (i - at) / per, m = 1 - sub * (.5 - .5 * std::cos(PI * (odd + x))) * .8; v[i] = float(g * m * c(x)); const float w = float(air * g * (.22 + .78 * c.open(x)) * m); for (int s = 0; s < 2; s++) nz[s][i] = float(q[s].b() * w); } }
    t += P; }
  // the mouth, at 24 kHz: poles spread evenly up to 12 kHz are a tube that loses nothing on the way up (Klatt's cascade); analogue low-passes in a row would eat the highs.
  static const V half = [] { const int H = 64; V c(2 * H + 1); double sum = 0; for (int i = -H; i <= H; i++) { const double x = PI * i * .47, w = .5 + .5 * std::cos(PI * i / (H + 1)); c[i + H] = float((i ? std::sin(x) / x : 1) * w); sum += c[i + H]; } for (auto& q : c) q = float(q / sum); return c; }();
  St o(n); par(2, [&](int s) { V in(N); for (long i = 0; i < N; i++) in[i] = v[i] + nz[s][i]; in = down8(in); const int H = 64, M = int(n / 2); V y(M); const int NP = int(a.poles); double z1[NM] = {}, z2[NM] = {}, A[NM], B[NM], C[NM], gain = 1, sz = 1; One c1, c2; Lips m0 = lips('o'), m1 = m0;
    for (int i = 0; i < M; i++) { double p = 0; for (int k = -H; k <= H; k++) { const long j = 2l * i + k; if (j >= 0 && j < n) p += in[j] * half[k + H]; }
      if (i % 24 == 0) { const double u = i / 24000.; auto at = [&](double t) { Lips l = a.mouth(t); for (int j = 0; j < 5; j++) l.f[j] *= 1 + a.loose * (.7 * wander(t, 2.1, seed * 11 + j) + .3 * wander(t, 7, seed * 13 + j)); return l; }; m0 = i ? m1 : at(u); m1 = at(u + .001); sz = a.size(u); } const Lips m = blend(m0, m1, (i % 24) / 24.);   // every sample a new mouth: steps would hiss
      const double top = m.f[4] * sz * (s ? 1.004 : .996), step = (12000 - top) / (NP - 4.5); for (int j = 0; j < NP; j++) { const double f = j < 5 ? m.f[j] * sz * (j > 1 ? s ? 1.006 : .994 : 1) : top + step * (j - 4), b = j < 5 ? m.b[j] * std::sqrt(sz) : 260 + 90. * (j - 4), e = std::exp(-PI * b / 24000); C[j] = -e * e; B[j] = 2 * e * std::cos(TAU * f / 24000); A[j] = 1 - B[j] - C[j]; }
      if (i % 24 == 0) { c1.set(glide(11000, 420, m.shut), 24000); c2.set(glide(11000, 420, m.shut), 24000); gain = db(-7 * m.shut); }
      for (int j = NP - 1; j >= 0; j--) { const double q = A[j] * p + B[j] * z1[j] + C[j] * z2[j]; z2[j] = z1[j]; z1[j] = q; p = q; } y[i] = float(gain * c2(c1(p))); }
    for (int i = 0; i < n; i++) { double q = 0; for (int k = (i & 1) ? -H + 1 - (H & 1) : -H + (H & 1); k <= H; k += 2) { const int j = (i + k) / 2; if (j >= 0 && j < M) q += y[j] * half[k + H]; } o[s][i] = float(2 * q); } });
  run(o, Lr4(42, true)); return o; }

struct Nt { double s, len; const char* n; double vel; const char* vow; double grace = 0; };   // sixteenths, note, 0..1, the vowels it glides through; an m closes the lips for a moment, an h lets air through first. grace: cents above the note, where it begins for a moment, with a catch in the throat
Act perform(std::vector<Nt> m, uint64_t seed, double vib = 40, double rate = 4.9, double gl = .12) {
  std::vector<double> f; for (auto& q : m) f.push_back(hz(q.n)); const int M = int(m.size());
  auto cur = [=](double t) { int j = 0; while (j + 1 < M && t >= m[j + 1].s * S) j++; return j; }; auto tied = [=](int j) { return j > 0 && m[j - 1].s + m[j - 1].len > m[j].s - .1; };
  Act a;
  a.f = [=](double t) { int j = cur(t + gl * .6); const double u = t - m[j].s * S; const bool td = tied(j); const double x = td ? smooth(-gl * .6, gl * .4, u) : smooth(-.01, .17, u), from = td ? f[j - 1] : f[j] * std::pow(2, -80 / 1200.);
    const double over = td ? (f[j] > f[j - 1] ? 15 : -12) * std::exp(-std::pow((u - gl * .4 - .05) / .05, 2)) : 0, len = m[j].len * S;
    const double c = m[j].grace * (1 - smooth(.055, .10, u)) * smooth(-.03, .005, u) + over + vib * smooth(.28, .95, u) * smooth(.3, .7, len) * (1 + .3 * wander(t, 1.1, seed + 1)) * std::sin(TAU * rate * t + 1.2 * wander(t, .9, seed + 2)) + 6 * wander(t, 1.6, seed + 3) + 4 * wander(t, 6, seed + 4); return glide(from, f[j], x) * std::pow(2, c / 1200); };
  a.e = [=](double t) { const int j = cur(t); const double u = t - m[j].s * S, len = m[j].len * S; if (u < 0) return 0.; const bool td = tied(j), next = j + 1 < M && tied(j + 1); const double was = td ? m[j - 1].vel : 0;
    double e = mix(was * .8, m[j].vel, td ? smooth(0, .12, u) : 1 - std::exp(-u / .045)) * (.84 + .16 * std::sin(PI * clamp(u / len, 0, 1))) * (1 + .05 * std::sin(TAU * rate * t + 1) * smooth(.4, 1, u)); if (m[j].grace) e *= 1 - .6 * std::exp(-std::pow((u - .075) / .018, 2)); if (!next) e *= 1 - smooth(len - .004, len, u); return e; };
  a.rd = [e = a.e](double t) { return mix(1.7, .50, clamp(e(t), 0, 1)); }; a.air = [=, e = a.e](double t) { const int j = cur(t); return mix(1.9, .65, clamp(e(t), 0, 1)) + (m[j].vow[0] == 'h' ? 5 * (1 - smooth(.02, .14, t - m[j].s * S)) : 0); };
  a.sub = a.rough = [](double) { return 0.; }; a.size = [](double) { return 1.; };
  a.mouth = [=](double t) { const int j = cur(t); const double u = std::max(0., t - m[j].s * S), len = m[j].len * S; auto at = [&](int k, double u, double len) { std::string v = m[k].vow; const bool shut = v[0] == 'm'; if (shut || v[0] == 'h') v = v.substr(1); const double x = clamp(u / len, 0, 1) * (double(v.size()) - 1); const int i = std::min(int(x), std::max(0, int(v.size()) - 2)); Lips p = v.size() < 2 ? lips(v[0]) : blend(lips(v[i]), lips(v[i + 1]), smooth(0, 1, x - i)); return shut ? blend(lips('m'), p, smooth(.06, .17, u)) : p; };
    Lips p = at(j, u, len); if (tied(j)) p = blend(at(j - 1, 1e9, 1), p, smooth(0, .10, u)); return p; };
  return a; }

// ================================================================ a sung note taken apart: every partial can go a way of its own, and when all have come back the sum is the voice again, to the sample
struct Way { double gain = 1, pan = 0, turn = 0, own = 0, level = 0; };   // turn: periods added to the partial's own; own 0..1: how far it has the loudness `level` instead of what the mouth gave it
St colours(const V& x, std::vector<double> marks, double f0, int K, const std::function<Way(int, double)>& way) {   // way(k, seconds), k = 0: what is left over, breath and hiss
  const int n = int(x.size()), H = 32, M = n / H + 4, W = int(4 * SR / f0); { const auto m = marks; for (size_t i = 5; i + 5 < m.size(); i++) { double z = 0; for (int k = -5; k <= 5; k++) z += m[i + k]; marks[i] = z / 11; } } std::vector<double> ph(n); { size_t k = 0; for (int i = 0; i < n; i++) { const double t = double(i) / SR; while (k + 2 < marks.size() && marks[k + 1] <= t) k++; ph[i] = k + (t - marks[k]) / (marks[k + 1] - marks[k]); } }
  V h(2 * W + 1); for (int j = -W; j <= W; j++) { const double q = PI * f0 * j / SR; h[j + W] = float(f0 / SR * (j ? std::sin(q) / q : 1) * (.5 + .5 * std::cos(PI * j / (W + 1)))); }   // zero at every other period: the partials' bands add up to one
  std::vector<std::vector<cd>> c(K + 1, std::vector<cd>(M)); par(M, [&](int m) { for (int j = -W; j <= W; j++) { const int i = (m - 1) * H + j; if (i < 0 || i >= n) continue; const double v = x[i] * h[j + W], a = -TAU * (ph[i] - std::floor(ph[i])), er = std::cos(a), ei = std::sin(a); double pr = v, pi = 0; for (int k = 0; k <= K; k++) { c[k][m] += cd(pr, pi); const double q = pr * er - pi * ei; pi = pr * ei + pi * er; pr = q; } } });
  St y(n); V rest = x; std::mutex mu; par(K + 1, [&](int k) { St o(n); V dry(n); Way a, b; for (int i = 0; i < n; i++) {
      const int m = i / H; const double u = double(i % H) / H; if (i % H == 0) { a = way(k, double(i) / SR); b = way(k, double(i + H) / SR); } const cd p = c[k][m], q = c[k][m + 1], r = c[k][m + 2], w = c[k][m + 3], z = q + .5 * u * (r - p + u * (2. * p - 5. * q + 4. * r - w + u * (3. * (q - r) + w - p)));   // Catmull and Rom
      const double t = TAU * std::fmod(k * (ph[i] - std::floor(ph[i])), 1.), d = (k ? 2 : 1) * (z.real() * std::cos(t) - z.imag() * std::sin(t)); dry[i] = float(d); if (!k) continue;
      const double t2 = t + TAU * mix(a.turn, b.turn, u), mag = 2 * std::abs(z), self = mix(a.own, b.own, u), e = 2 * (z.real() * std::cos(t2) - z.imag() * std::sin(t2)) * mix(a.gain, b.gain, u) * (self > 0 ? std::pow(mix(a.level, b.level, u) / std::max(mag, 1e-5), self) : 1.), pn = (mix(a.pan, b.pan, u) + 1) * PI / 4; o.l[i] = float(e * std::cos(pn) * 1.4142); o.r[i] = float(e * std::sin(pn) * 1.4142); }
    std::lock_guard<std::mutex> g(mu); add(y, o, 0); for (int i = 0; i < n; i++) rest[i] -= dry[i]; });
  for (int i = 0; i < n; i++) { const float g = float(way(0, double(i) / SR).gain); y.l[i] += g * rest[i]; y.r[i] += g * rest[i]; } return y; }

// ================================================================ water at 1 : 31, as slow as the picture's: what rings at 3 kHz in a real splash rings at 100 Hz, 31 times as long
St slowWater(double seconds, int count, double r0, double r1, double pw, const Fn& when, uint64_t seed, double slow = 31.4) {   // bubbles of radius r0..r1 mm; when(0..1): their moment
  const int n = int(seconds * SR); St y(n); Rng r(seed); for (int i = 0; i < count; i++) { const double a = std::pow(r0, 1 - pw), b = std::pow(r1, 1 - pw), mm = std::pow(a + (b - a) * r.u(), 1 / (1 - pw)), R = mm / 1000, f = 3.26 / R / slow, d = (.13 / R + .0072 * std::pow(R, -1.5)) / slow, g = std::pow(mm / r1, 1.1) * r.in(.3, 1), t = when((i + r.u()) / count), p = r.b() * smooth(40, 160, f);
    const Ring q{f, 1 / d, g, 0, .003, .02, 1.2 / d}; ring(y.l.data(), n, t * SR, q, std::cos((p + 1) * PI / 4) * 1.414); ring(y.r.data(), n, (t + .0004 * std::abs(p)) * SR, q, std::sin((p + 1) * PI / 4) * 1.414); } run(y, Lr4(32, true)); return y; }

// ================================================================ the well as a pipe: rain and wind keep the air in it swinging. f(t): its note; blow 0..1; bright: Hz; stopped: closed by the water below, so it sounds an octave lower and hollow
St pipe(double seconds, const Fn& f, const Fn& blow, const Fn& bright, uint64_t seed, double back = .97, bool stopped = true, double rainy = .3, const std::vector<std::pair<double, double>>& hits = {}) {   // hits: seconds, strength: blows into its mouth
  const int n = int(seconds * SR), M = 1 << 12; St y(n), rn = rain(seconds, seed); Lr4 lo[2] = {{45, true}, {45, true}};
  for (int c = 0; c < 2; c++) { Rng r(seed * 2 + c); V d(M); One lp, w1, w2; Bq dc = Bq::hp(18, .7); double e = 0; V hit(n); for (auto [at, g] : hits) { Rng h(seed + uint64_t(at * 1e4)); for (int i = int(at * SR); i < std::min(n, int((at + .06) * SR)); i++) hit[i] += float(g * h.b() * std::exp(-(i / double(SR) - at) / .008)); }
    for (int i = 0; i < n; i++) { const double t = double(i) / SR, q = f(t) * (c ? 1.0012 : .9988), b = blow(t); if (i % 16 == 0) { lp.set(bright(t)); w1.set(.5 * bright(t)); w2.set(.5 * bright(t)); }
      const double in = b * (.5 * w2(w1(r.b())) * (1 + 6 * std::max(0., -e)) + rainy * rn[c][i]) + hit[i], D = SR / q * (stopped ? .5 : 1) - (1 - lp.a) / lp.a - .3, w = i - D; const long j = long(std::floor(w)); const double u = w - j; auto at = [&](long k) { return k < 0 ? 0. : double(d[k & (M - 1)]); };   // the wind comes in puffs: the pipe's own swing draws it in
      const double p0 = at(j - 1), p1 = at(j), p2 = at(j + 1), p3 = at(j + 2), v = p1 + .5 * u * (p2 - p0 + u * (2 * p0 - 5 * p1 + 4 * p2 - p3 + u * (3 * (p1 - p2) + p3 - p0))); e = dc((stopped ? -1 : 1) * back * lp(v)); const double z = std::tanh(1.2 * (e + in)) / 1.2 * (1 + .03 * e); d[i & (M - 1)] = float(z); y[c][i] = float(lo[c](e + .25 * in)); } } return y; }

// A lightning far above, heard at the bottom of the well: some hundred pieces of a crooked channel, one after the other, thrown down a stone tube
St crack(double g, uint64_t seed) {                                  // g 0..1: how near
  const int n = int(.50 * SR); V x(n); Rng r(seed); const int N = int(60 + 140 * g); const double spread = mix(.05, .16, g); for (int i = 0; i < N; i++) { const double at = .0005 + spread * std::pow(r.u(), 2.2), w = r.in(.10, .55) * .001 * (1 + 3 * at / spread), a = std::pow(r.u(), 2) * std::exp(-3 * at / spread) * (r.u() < .5 ? -1 : 1);   // each an N-wave
    for (int k = int(std::ceil(at * SR)); k < std::min(n, int((at + 2 * w) * SR) + 1); k++) { const double u = (k / double(SR) - at) / w; if (u >= 0 && u < 2) x[k] += float(a * (1 - u)); } }
  St o(x), h = wet(o, walls('p', 87, seed), 60, n), far = wet(o, hall("drop_far", 2.5, .6), 90, n); o = norm(o); add(o, norm(h), 0, .4); add(o, norm(far), 0, .25); One a[2], b[2]; for (int c = 0; c < 2; c++) { a[c].set(mix(500, 2200, g)); b[c].set(mix(500, 2200, g)); for (auto& v : o[c]) v = float(b[c](a[c](v))); } o = norm(o); for (int c = 0; c < 2; c++) at8(o[c], [](double v) { return std::tanh(2.2 * v); }); fadeEnd(o, 300); return norm(o); }

Act throaty(Act a, const Fn& x) {                                    // 0 a man .. 1 a man who lets the folds above his cords swing along, every other time: the tune with its lower octave (kargyraa)
  a.sub = [=](double t) { return .9 * x(t); }; a.rough = [=](double t) { return .06 + .14 * x(t); }; a.rd = [=, r = a.rd](double t) { return r(t) * mix(1.1, .75, x(t)); }; return a; }

// ================================================================ the ground: one very low note with its first overtones, so that a phone has it too
St ground(double seconds, const Fn& f, const Fn& amp, uint64_t seed) {
  const int n = int(seconds * SR); V y(n); double ph = 0; for (int i = 0; i < n; i++) { const double t = double(i) / SR; ph += f(t) / SR; const double a = amp(t), b = 1 + .1 * wander(t, 2.3, seed); y[i] = float(a * std::sin(TAU * ph)); y[i] += float(a * a * (.35 * b * std::sin(2 * TAU * ph + 1) + .2 * std::sin(3 * TAU * ph + 2) + .12 * b * std::sin(5 * TAU * ph))); }
  at8(y, [](double v) { return std::tanh(1.6 * v); }); return St(y); }

// A room heard through a door: x in the hall, open only from `a` to `b` (samples)
void gate(St& x, long a, long b, int in = 24, int out = 96) { for (long i = 0; i < x.n(); i++) { const float g = float(clamp(double(i - a) / in, 0, 1) * clamp(double(b - i) / out, 0, 1)); x.l[i] *= g; x.r[i] *= g; } }
void cut(St& x, long at, int fade = 96) { for (long i = std::max(0l, at - fade); i < x.n(); i++) { const float g = i < at ? float(at - i) / fade : 0; x.l[i] *= g; x.r[i] *= g; } }
St piece(const St& x, long a, long b) { St y(x.n()); for (long i = std::max(0l, a); i < std::min<long>(b, x.n()); i++) { y.l[i] = x.l[i]; y.r[i] = x.r[i]; } return y; }

double comes(int k) { return k < 5 ? (4 - k) * 2 : 4 + 4.5 * Rng(5750 + k).u(); }       // 57.0: the sixteenth in which partial k arrives: the call first, then what lies under it, down to the note itself; the high ones one by one, as they like

St burst() {                                                         // 56.2: every colour at once, fourteen men among them
  const int m = 6 * S16; St o(m); const char* q[] = {"Gb3", "Gb2", "Db3", "Gb4"}; std::vector<St> v(5); par(5, [&](int k) { if (k == 4) { v[k] = choir({{0, 6, "Gb3", 1, 'a', 'A'}}, 6 * S, 14, 562); return; } Act a = perform({{0, 6, q[k], 1, "A"}}, 560 + k, 0); a.rd = [](double) { return .36; }; a.sub = [](double) { return .6; }; a.rough = [](double) { return .4; }; v[k] = norm(sing(a, 6 * S, 560 + k)); });
  for (int k = 0; k < 5; k++) add(o, v[k], 0, k ? .5 : .8, k == 1 ? -.4 : k == 2 ? .4 : 0); { St h = wet(o, hall("drop_far", 6.5, 12), 60, m); add(o, norm(h), 0, .25); }
  add(o, ground(6 * S, [](double) { return hz("Gb1"); }, [](double t) { return smooth(0, .004, t); }, 56), 0, .4);
  add(o, norm(drops(.64, 4000, .4, 8, 2.4, .25, 563)), 0, .4); add(o, norm(strike(::gate(), .64, 565, 1)), 0, .5); for (int c = 0; c < 2; c++) at8(o[c], [](double x) { return std::tanh(1.4 * x); });
  for (int i = 0; i < m; i++) { const float g = float(db(4.5 * smooth(.1, 1, double(i) / m))); o.l[i] *= g; o.r[i] *= g; } fadeEnd(o, 1.5); return o; }

// 52-55, three lasers in the drop: red strikes its wall from 52.0 on, green from 53.0, blue from 54.0, not quite on the beat, each at its own pace; on 55.0 they are in one point
St ahead(const St& x, double len, double bright) {                     // the hall of what is about to happen, before it happens: x rings in it, backwards, len sixteenths long
  const int n = x.n(), m = int(len * S16); St d(n + m); add(d, x, 0); d = wet(d, hall("drop_far", 6.5, 12), 90, n + m); St y(m); for (int c = 0; c < 2; c++) { One a, b; for (int i = 0; i < m; i++) { const double u = double(i) / m; if (i % 16 == 0) { a.set(glide(300, bright, u)); b.set(glide(300, bright, u)); } y[c][i] = float(b(a(d[c][n + m - 1 - i])) * std::pow(u, 1.5)); } } fadeEnd(y, 3); return y; }
struct Laser { double from, every; int hits; std::vector<Nt> line; double size, lp; };   // sixteenths since 52.0; the notes: roots, fifths, the root above, no third in it; how large the throat is; how bright its knock
const Laser LASERS[3] = {{0, 4.060, 12, {{0, 26, "Bb2", .8, "O"}, {26, 6, "F2", .8, "O"}, {32, 18, "Gb2", .9, "O"}}, .92, 420}, {16, 3.900, 9, {{16, 10, "F3", .8, "O"}, {26, 6, "C4", .7, "O"}, {32, 18, "Db4", .9, "O"}}, 1, 620}, {32, 3.4133, 5, {{32, 18, "Gb4", .9, "O"}}, 1.08, 900}};
double wave(const Laser& q, double s) {                                // between two hits its light opens and closes once; 48: all three, wide open
  if (s >= 48) return 1; const double u = (s - q.from) / q.every; if (u < 0) return 0; const int k = std::min(int(u), q.hits - 1); const double x = u - k; return smooth(0, .3, x) * (k == q.hits - 1 ? 1 : 1 - smooth(.4, 1, x)); }

const std::vector<Nt> FIRST = {{0, 12, "F3", .80, "O"}, {12, 6, "C3", .62, "a", 110}, {18, 8, "Db3", .86, "O", 200}},                                                             // 49.2
  WHOLE = {{0, 12, "F3", .74, "mO"}, {12, 6, "C3", .56, "a", 110}, {18, 8, "Db3", .80, "mO"}, {26, 6, "A2", .66, "o", 110}, {32, 8, "Bb2", .82, "mO"}, {40, 10, "Gb3", 1, "a"}},   // 52.0
  LAST = {{0, 16, "Gb3", .8, "OOOa"}, {16, 12, "F3", .76, "O"}, {28, 6, "C3", .56, "a", 110}, {34, 8, "Db3", .80, "mO"}, {42, 6, "Gb2", .7, "o", 110}, {48, 4, "F2", .7, "ou"}, {54, 10, "Gb3", .7, "hOa"}, {64, 14, "Gb4", .7, "O"}};   // 57.0
}

void sec_48(Part& p) {
  p.level(48, 0, 0);
  auto notes = [&](int bar, const std::vector<Nt>& m) { for (auto& q : m) p.event("lead", bar, q.s, q.vel, hz(q.n), std::min(q.len, bar == 57 && q.s == 64 ? 8.67 : 99.)); };
  // ---- 49.2 the light comes on: the beast of the drop opens its mouth, and it can sing. No room at all: the light has touched nothing yet. 50.3.2 it reaches the wall of the crown, and the glass answers; from there on it fills the crown, and the voice holds its note, opens its mouth and grows until 52.0
  p.put("ahead", 49, 4, 0, [] { return loud(ahead(norm(sing(perform({{0, 6, "F3", .8, "O"}}, 480), 6 * S, 480)), 4, 3000), -33); }); p.event("breath", 49, 4, .3, hz("F2"), 4); notes(49, {{8, 12, "F3", .8, ""}, {20, 6, "C3", .62, ""}, {26, 22, "Db3", .86, ""}});
  p.put("first", 49, 8, 0, [] { auto grow = [](double t) { return smooth(22 * S, 39 * S, t); }; auto held = [](const Fn& q) { return Fn([q](double t) { return q(std::min(t, 22 * S)); }); };
    Act a = throaty(perform(FIRST, 481), [=](double t) { return mix(.55, .9, grow(t)); }); a.rough = [](double t) { return std::max(.2, .9 * (1 - smooth(.03, .55, t))); }; a.e = [=, e = held(a.e)](double t) { return e(t) * mix(1, 1.15, grow(t)) * (1 - smooth(39.6 * S, 40 * S, t)); }; a.f = [f = a.f](double t) { return f(t) * std::pow(hz("F3") / hz("Db3"), smooth(38.6 * S, 40 * S, t)); }; a.rd = [=, r = held(a.rd)](double t) { return r(t) * mix(1, .7, grow(t)); }; a.air = held(a.air);
    a.mouth = [m = a.mouth](double t) { return t < 22 * S ? m(t) : blend(blend(lips('O'), lips('a'), smooth(26 * S, 39 * S, t)), lips('m'), smooth(39 * S, 39.9 * S, t)); }; St o = sing(a, 40 * S, 481); scale(o, .38227533);
    Syl y; y.f = hz("F2"); y.len = 5; y.v0 = 'a'; y.v1 = 'O'; y.p = .8; y.vel = 1; St g = norm(roar(y, 482, Cords{})); for (int i = 0; i < g.n(); i++) { const float q = float(1 - smooth(.03 * SR, .30 * SR, i)); g.l[i] *= q; g.r[i] *= q; } add(o, g, 0, 1.); scale(o, db(-9.326531)); return o; });
  p.put("ground", 49, 8, 0, [] { St o = ground(26 * S, [](double) { return hz("F1"); }, [](double t) { return smooth(0, .008, t) * .9 * std::exp(-t / .16); }, 49); return loud(o, -29, 0, SR / 3); });
  p.put("ground", 51, 4, 0, [] { return loud(ground(12 * S, [](double) { return hz("Gb1"); }, [](double t) { return .9 * smooth(0, 10 * S, t) * (1 - smooth(11 * S, 12 * S, t)); }, 51), -26); }); p.event("thud", 51, 4, .4, hz("Gb1"), 12);   // G flat, three beats, as in every odd bar of the drop
  p.call(51, 4);
  // ---- 52.0 the whole theme, half as fast as the drop had it, every note in a hall of its own; with every laser one voice more, low, middle, high, and it opens and closes with the light between two walls. 54.2 its sixth note: one throat has become many, and the ground stays under them. 55.0 all three in one point
  p.put("being", 52, 0, 0, [] { return loud(sing(throaty(perform(WHOLE, 521), [](double t) { return mix(.55, 1, smooth(38 * S, 42 * S, t)); }), 50 * S, 521), -19); }); notes(52, WHOLE);
  for (int k = 0; k < 3; k++) { p.put("lasers", 52, 0, 0, [=] { const Laser& q = LASERS[k]; const double T = 50 * S; St o(int(T * SR)); std::vector<St> v(2); par(2, [&](int j) { Rng r(800 + 2 * k + j); const double c = (j ? 1 : -1) * r.in(6, 14); Act a = throaty(perform(q.line, 800 + 2 * k + j, r.in(20, 34), r.in(4.4, 5.3), .14), [=](double) { return k ? .1 : .8; });
      a.f = [f = a.f, c](double t) { return f(t) * std::pow(2, c / 1200); }; a.size = [&](double) { return q.size; }; a.e = [&, e = a.e](double t) { return e(t) * mix(mix(.3, .75, smooth(38 * S, 46 * S, t)), 1, wave(q, t / S)); }; a.mouth = [&](double t) { return blend(lips('u'), t > 48 * S ? lips('A') : lips('a'), .15 + .85 * wave(q, t / S)); }; v[j] = norm(sing(a, T, 800 + 2 * k + j)); });
      for (int j = 0; j < 2; j++) add(o, v[j], long(.012 * j * SR), .6, (j ? 1 : -1) * .7); fadeEnd(o, 2); return loud(o, k == 0 ? -25 : k == 1 ? -25 : -25.5, long(k) * BAR); });
    const Laser& q = LASERS[k]; for (int i = 0; i < q.hits; i++) { const double s = q.from + i * q.every, v = std::pow(.93, i), side = .7 * std::sin(2.2 * k + 2.45 * i); p.put("knocks", 52, s, (s > 39 ? -10 : -14) + todb(v), [=] { St y(knock(.8, 5200 + 20 * k + i, .05)); run(y, Bq::lp(q.lp, .6)); return norm(y); }, side); p.event("thud", 52, s, .7 * v, hz(q.line[0].n), 2); } }
  p.put("many", 54, 8, 0, [] { St o(int(10 * S * SR)); const char* q[] = {"Gb3", "Db4", "Db3", "Gb2", "Db4", "Gb3", "Gb4"}; std::vector<St> v(7); par(7, [&](int k) { Rng r(540 + k); const double c = (k & 1 ? 1 : -1) * r.in(5, 17), z = r.in(.88, 1.1); Act a = throaty(perform({{0, 10, q[k], .9, "a"}}, 540 + k, 26, r.in(4.4, 5.3)), [=](double) { return k % 3 ? 0. : 1.; }); a.e = [e = a.e](double t) { return e(t) * mix(.3, 1, smooth(0, 8 * S, t)); };
      a.f = [f = a.f, c](double t) { return f(t) * std::pow(2, c / 1200); }; a.size = [z](double) { return z; }; v[k] = norm(sing(a, 10 * S, 540 + k)); }); for (int k = 0; k < 7; k++) { Rng r(560 + k); add(o, v[k], long(k * .007 * SR), .5, (k & 1 ? 1 : -1) * r.in(.35, 1)); } fadeEnd(o, 2); return loud(o, -20); });
  p.put("ground", 52, 0, 0, [] { St o = ground(64 * S, [](double t) { const double s = t / S; return s < 26 ? hz("Bb1") : s < 32 ? hz("F1") : hz("Gb1"); }, [](double t) { const double s = t / S; int j = 0; while (j < 5 && s >= WHOLE[j + 1].s) j++; const double u = (s - WHOLE[j].s) * S, x = (s - WHOLE[j].s) / WHOLE[j].len, hit = smooth(0, .006, u) * std::exp(-u / .13);
      return j == 5 ? (.7 * hit + smooth(0, .1, u) * mix(.75, 1.05, std::min(x, 1.))) * mix(1, .3, smooth(50 * S, 51 * S, t)) * (1 - smooth(50 * S, 64 * S, t)) : .75 * hit + .32 * smooth(.05, .4, x) * (1 - .8 * smooth(.6, 1, x)); }, 54); fadeEnd(o, 2); return loud(o, -21, long(40 * S * SR), long(50 * S * SR)); });   // the heart: a low stroke under every note, a breath after it; under the sixth it stays, and sinks through 55 until F answers on 56.0
  p.put("knocks", 55, 0, -11, [] { St y(knock(1, 5290, .05)); run(y, Bq::lp(700, .6)); return norm(y); }); p.event("flash", 55, 0, .8, hz("Gb3"), 2); p.call(55, 4);
  // ---- 56.0 the answer, far below, and the hall of the burst, before it bursts. 56.2 the white burst, every colour at once. 56.3.2 nothing
  p.put("answer", 56, 0, 0, [] { return loud(boom(1.2, 56, .1), -24); }); p.event("answer", 56, 0, .6, hz("F1"), 4); p.put("ahead", 56, 1, 0, [] { return loud(ahead(burst(), 7, 5000), -24); }); p.event("breath", 56, 1, .8, hz("F2"), 7);
  p.put("burst", 56, 8, 0, [] { return loud(burst(), -7.5); });
  p.event("flash", 56, 8, 1, hz("Gb3"), 6);
  // ---- 57.0 the call's tone, and this time it stays: it is the fourth partial of a voice (without the tap of the drop; with it the bar sounded like a game). What lies under it comes, one an eighth, down to the note itself; what lies above it comes one by one. 57.2.1 one tremor seizes them all, 57.3 they turn towards each other and are the voice, which goes on: the theme with its other end
  auto marks = std::make_shared<std::vector<double>>();
  p.put("whole", 57, 0, 0, [=] { const double T = 78 * S, up = 64 * S; Act a = throaty(perform(LAST, 571, 0), [](double t) { return t < 16 * S || t > 52 * S ? 0 : mix(.9, 0, smooth(18 * S, 46 * S, t)); });
    a.f = [f = a.f](double t) { const double x = t / S, depth = x < 9 ? 0 : x < 16 ? 48 * smooth(9, 11, x) : x < 54 ? 24 * (.55 + .45 * std::sin(x * .7)) : x < 64 ? 24 * smooth(56, 59, x) : 40 * smooth(65, 68, x) * (1 - smooth(70, 72.6, x)), rate = x < 54 ? 4.9 : 5.6;   // the tremor
      return f(t) * std::pow(2, (depth * std::sin(TAU * rate * (t - 9 * S) + .7 * wander(t, 1., 9)) + (x > 54 && x < 72 ? 14 * wander(t, 3, 6) : 0)) / 1200); };
    a.rd = [=, r = a.rd](double t) { return mix(r(t), 1.9, smooth(up - .01, up + .03, t)); }; a.air = [=, r = a.air](double t) { return r(t) * (1 + 1.5 * smooth(up, up + 4 * S, t)); }; a.rough = [r = a.rough](double t) { return t > 72.6 * S ? 0 : r(t) + (t > 54 * S ? .07 : 0) + .35 * smooth(66 * S, 72 * S, t); };
    a.e = [e = a.e](double t) { const double x = t / S; return e(t) * (1 - .6 * smooth(66, 73, x)) * (1 - .8 * std::exp(-std::pow((x - 64) / .25, 2))); };   // on 61.0 the drop lets go: the voice breaks and goes on an octave higher
    return norm(sing(a, T, 571, marks.get())); }); notes(57, {LAST.begin() + 1, LAST.end()});
  for (int k = 1; k <= 24; k++) p.event("colour", 57, comes(k), .8, k * hz("Gb3"), 13 - comes(k));
  // ---- 58.0 TIME falls. 58.1 the whole hall stands open. From 58.1.2 on matter moves: water, 31 times too slow, comes up from below hearing. 59.2 the crown is down. 60.0 the crater closes, 60.1.2 the jet, 61.0 its drop lets go, 61.542 its column breaks, by 61.3.2 its light has gone out
  p.put("water", 58, 0, 0, [] { const double T = 64 * S; const int n = int(T * SR); auto surge = [](double t) { const double s = t / S; return smooth(5, 12, s) * (1 - .75 * smooth(13, 24, s)) + .9 * std::exp(-std::pow((s - 24.5) / 2.2, 2)) + .3 * smooth(24, 26, s) * (1 - smooth(30, 36, s)) + .8 * smooth(37, 39, s) * (1 - smooth(41, 48, s)); };
    St w = slowWater(T, 260, .4, 7, 2.0, [](double u) { return u < .75 ? (6 + 28 * u / .75) * S : (38 + 14 * (u - .75) / .25) * S; }, 580), d(n); for (int c = 0; c < 2; c++) { Rng r(581 + c), m(583); Svf f, g; double z = 0; for (int i = 0; i < n; i++) { const double t = double(i) / SR, a = surge(t); if (i % 32 == 0) { f.set(70 + 330 * a, .6); g.set(70 + 330 * a, .6); } z = .998 * z + r.b(); f(z); g(m.b()); d[c][i] = float(f.lp * a); } }
    St o(n); add(o, norm(w), 0, 1); add(o, norm(d), 0, .8); for (int i = 0; i < n; i++) { const float g = float(.05 + surge(double(i) / SR)); o.l[i] *= g; o.r[i] *= g; } lowMono(o, 110); run(o, Lr4(30, true)); fadeEnd(o, 300); return loud(o, -26); });
  p.put("jet", 60, 6, 0, [] { St x(int(2.2 * SR)); add(x, plink(), 0); x = warp(x, [](double t) { return .015 + t / 16; }); fadeEnd(x, 200); return loud(x, -20, 0, SR / 2); });   // the drop's own sound, the call, sixteen times slower
  p.event("boom", 60, 6, .8, hz("Gb1"), 10); p.event("letgo", 61, 0, .8, hz("Gb4"), 8.67); p.event("last", 61, 8.67, .5, hz("Gb5"), 5.33);
  p.put("open", 58, 4, 0, [] { St b = boom(2.4, 58, .05), o = wet(b, hall("drop_far", 6.5, 3), 35, int(2.4 * SR)); add(o, norm(b), 0, .5 * peak(o)); for (int c = 0; c < 2; c++) { One l; l.set(260); for (auto& v : o[c]) v = float(l(v)); } fadeEnd(o, 900); return loud(o, -27, 0, SR); }); p.event("boom", 58, 4, .7, hz("F1"), 8);
  // ---- 62.0 the light leaves: through the rain that hangs there, up the well. The well is a pipe, and what the rain plays on it is what the beast played in the drop. The open air cuts off its fifth note; the sixth is the call of 63.1
  static const double FLASH[8][3] = {{62.30, 5, -.02}, {62.36, 9, .05}, {62.47, 3, -.1}, {62.62, 7, .15}, {62.68, 16, .1}, {62.75, 6, -.2}, {62.88, 20, -.25}, {62.94, 12, .3}};   // the city's lightning over the mouth of the well: bar, brightness, side
  p.put("pipe", 62, 0, 0, [] { const double T = 16 * S; std::vector<St> v(4); const double rank[4][2] = {{1, 1}, {.5, .8}, {2, .5}, {3, .3}}; par(4, [&](int k) { v[k] = norm(pipe(T, [=](double t) { const double s = t / S; return rank[k][0] * (1 + .0009 * std::sin(k * 2.4)) * (s < 6 ? hz("F2") : s < 9 ? hz("C3") : s < 13 ? hz("Db3") : hz("A3")); }, [=](double t) { return mix(.25, 1, t / T); }, [=](double t) { return glide(1500, 5000, t / T); }, 620 + k, 1.05, false, .1, {{0, 1.5}})); });
    St o(v[0].n()); for (int k = 0; k < 4; k++) add(o, v[k], 0, rank[k][1], k ? (k & 1 ? .4 : -.4) : 0); St h = wet(o, hall("drop_far", 6.5, 12), 90, o.n()); o = norm(o); add(o, norm(h), 0, .35); for (int i = 0; i < o.n(); i++) { const float g = float(db(mix(-7, 0, double(i) / o.n()) + 5 * std::exp(-i / (.05 * SR)))); o.l[i] *= g; o.r[i] *= g; } fadeEnd(o, 1); return loud(o, -12.5); });
  for (auto [s, l, q] : std::vector<std::tuple<double, double, const char*>>{{0, 6, "F2"}, {6, 3, "C3"}, {9, 4, "Db3"}, {13, 3, "A3"}}) p.event("pipe", 62, s, .5 + s / 32, hz(q), l);
  int k = 0; for (auto& q : FLASH) { const double s = (q[0] - 62) * 16, g = q[1] / 20; p.put("cracks", 62, s, todb(g) - 7, [=] { return crack(g, 6200 + k); }, q[2]); p.event("flash", 62, s, g, hz("F2"), 1); k++; }
  p.play();

  for (const char* q : {"first", "being", "lasers", "many", "whole"}) for (int c = 0; c < 2; c++) { run(p.bus(q)[c], Bq::bell(520, .7, -4)); run(p.bus(q)[c], Bq::shelf(3000, 4, true)); }   // less horn, more breath
  // ---- what the rooms make of it
  const St& big = hall("drop_far", 6.5, 12); St &being = p.bus("being"), &whole = p.bus("whole");
  { St c = piece(whole, p.at(57), p.at(58, 1)); V x(size_t(p.at(58, 1) - p.at(57))); for (size_t i = 0; i < x.size(); i++) x[i] = .5f * (c.l[i + p.at(57)] + c.r[i + p.at(57)]);
    const double seize = 9 * S, turn = 10 * S, home = 13 * S; St y = colours(x, *marks, hz("Gb3"), 32, [=](int k, double t) { if (!k) return Way{smooth(turn, home, t)};
      Rng r(5700 + k); const double at = comes(k) * S, back = smooth(turn, home, t), side = k == 1 ? 0 : k == 4 ? .15 : (k & 1 ? 1 : -1) * std::min(1., .25 + .75 * k / 10.), own = 1 - smooth(seize, seize + .25, t); Way w;
      w.gain = smooth(0, k < 5 ? .05 : .25, t - at) * (1 + own * .3 * std::sin(TAU * r.in(.8, 2.2) * t + r.u() * TAU)); w.own = 1 - back; w.level = (k < 5 ? .17 : .12) * std::pow(k, -.62); w.pan = side * (1 - back);
      const double cents = k < 5 ? 0 : 2.4 * std::pow(k - 4, 1.15); w.turn = -k * hz("Gb3") * cents / 1731 * std::max(0., home - .5 * S - t) * (1 - back) + (k == 4 ? 0 : own * .2 * std::sin(TAU * r.in(.3, .8) * t + r.u() * TAU)); return w; });   // the high ones stretched like a bell's, until they are a voice
    St col(p.n()); add(col, y, p.at(57)); gate(col, p.at(57), p.at(58)); St pre = col; { const double g = peak(piece(col, p.at(57), p.at(57, 2))); for (long i = p.at(55); i < p.at(57); i++) pre.l[i] = pre.r[i] = float(g * std::sin(TAU * hz("Gb5") * (i - p.at(57)) / SR)); } St h = wet(pre, big, 150, p.n()); gate(h, p.at(57), p.at(58));   // a door opens into a hall where the call has been ringing for long
      add(p.bus("colours"), loud(col, -19, p.at(57, 8), p.at(58)), 0); add(p.bus("halls"), loud(h, -23, p.at(57, 8), p.at(58)), 0); }
  const double broken = 8.67;                                        // 61.542: the column of water breaks. All that is left of the voice is its second partial, the call, as steady as a lamp, and it goes out with it
  St last; { const long a = p.at(60, 14), m = p.at(61, 14) - a; V x(m); for (long i = 0; i < m; i++) x[i] = .5f * (whole.l[i + a] + whole.r[i + a]); std::vector<double> mk; for (double t : *marks) mk.push_back(t - 62 * S); while (mk.size() > 1 && mk[1] <= 0) mk.erase(mk.begin());
    auto rest = [&](bool only) { return colours(x, mk, hz("Gb4"), 16, [=](int k, double t) { const double s = t / S - 2, go = k == 2 ? 99 : k < 4 ? broken : 2.5 + 20. / k; Way w; w.gain = only && k != 2 ? 0 : 1 - smooth(go - (k > 3 ? 1.5 : .12), go, s); if (k == 2) { w.own = smooth(broken - 1, broken - .1, s); w.level = .1; } return w; }); };
    St y = rest(false), one = rest(true); for (long i = p.at(61); i < p.at(61, 14); i++) { whole.l[i] = y.l[i - a]; whole.r[i] = y.r[i - a]; } last = St(p.n()); add(last, one, a); gate(last, p.at(61), p.at(61, 14)); }
  { const double g = db(-18 - lufs(whole, p.at(58), p.at(59))); gate(whole, p.at(58) - 96, p.at(61, 14), 96); scale(whole, g); scale(last, .4 * g); St h = wet(last, big, 200, p.n()); gate(h, p.at(61, broken), p.at(61, 14), 480); add(p.bus("halls"), h, 0, 1.6); }
  { St x = being; std::vector<double> at; for (auto& q : WHOLE) at.push_back(p.sec(52, q.s)); add(x, p.bus("many"), 0); add(x, p.bus("lasers"), 0); St h = ownHalls(x, at, big, 8); for (const char* q : {"lasers", "many"}) cut(p.bus(q), p.at(55, 2)); scale(h, db(-20.5 - lufs(h, p.at(52), p.at(55)))); St far = h; gate(h, p.at(52), p.at(55, 2)); add(p.bus("halls"), h, 0);
    // 55.0.2 the voices stop, their hall doesn't: from drop to drop the light finds a door to it, 55.1, .1½, .1¾, .2, .2½, .3, .3½, each time farther away: softer, darker, wider
    static const double DOOR[] = {4, 6, 7, 8, 10, 12, 14, 16}; for (int k = -1; k < 7; k++) { St d = far; if (k < 0) gate(d, p.at(55, 2), p.at(56), 96, 9000); else gate(d, p.at(55, DOOR[k]), p.at(55, DOOR[k + 1] - .2), 1200, 3600); run(d, Bq::lp(k < 0 ? 600 : 3600 * std::pow(.78, k), .6)); if (k == 1 || k == 2) run(d, Bq::bell(hz("Gb5"), 6, -6)); width(d, [=](int) { return k < 0 ? .5 : .7 + .12 * k; }); add(p.bus("doors"), k < 0 ? d : loud(d, -17 - 1.25 * k, p.at(55, DOOR[k]), p.at(55, DOOR[k + 1])), 0, k < 0 ? .25 : 1); } }
  { std::vector<double> at; for (size_t i = 1; i < LAST.size(); i++) at.push_back(p.sec(57, LAST[i].s)); St h = ownHalls(whole, at, big, 5); gate(h, p.at(58, 4), p.at(61, broken), 24, 480); add(p.bus("halls"), loud(h, -22, p.at(58, 4), p.at(61)), 0);
    for (long i = p.at(58); i < p.at(62); i++) { const double s = double(i - p.at(58)) / S16, g = s < 38 ? mix(1, .45, smooth(12, 34, s)) : s < 48 + broken ? mix(.55, .4, smooth(48, 56, s)) : .4; whole.l[i] *= float(g); whole.r[i] *= float(g); } }   // away from us, note by note
  { St h = wet(p.bus("first"), big, 60, p.n()); gate(h, p.at(49, 8), p.at(52, 4), 24, 4 * S16); add(p.bus("halls"), h, 0, .8935366); }
  { St g = room(piece(p.bus("first"), p.at(50, 14), p.at(52)), [](double) { return .08; }, .8, [](double) { return 7000.; }, 50); gate(g, p.at(50, 14), p.at(52), 24, 4 * S16); for (long i = p.at(51, 2); i < p.at(52, 4); i++) { const float k = float(db(-5 * smooth(0, 6 * S16, i - p.at(51, 2)))); g.l[i] *= k; g.r[i] *= k; } add(p.bus("glass"), g, 0, db(-11.520035)); }
  width(p.bus("halls"), [](int) { return 1.15; }); lowMono(p.bus("halls"), 160);
  for (const char* q : {"water", "jet"}) cut(p.bus(q), p.at(61, broken), 480); for (const char* q : {"pipe", "cracks"}) cut(p.bus(q), p.at(63), 48);   // outdoors, at once
  p.zero(56, 14, 57, 0); p.zero(61, 14, 62, 0);
}
