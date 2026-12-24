// Bars 63-88: the storm over Istanbul. No walls any more. One idea holds it together, the climb: a low note stands still and light climbs its overtones, as the stroke climbs into the cloud.
// 63 outdoors, the hum of a city nobody notices; the gold of the well's last tone climbs on, to | 64.0 the first climb, three beats, its cracks where the picture's channel forks; 64.3 the cloud catches fire
// 65 techno: every kick sends an arc up the channel | 68 the dark room: five strokes through one small hole, and on its wall the storm, two beats old, upside down | 70 left and right meet in the middle | 71.1 we fly to the hole, and it opens on 72.0
// 72 the bridge: its hangers cut the iron, 24 a beat | 74 from four directions | 75.1 the call as a scream | 76 the answer: the theme, one note a beat, each from another side | 77 light pours over the roofs, one wave a beat
// 78 the power fails. The hum goes out borough by borough; a ground on G flat stays, and two knocks of a slow pulse; 78.2 sheet lightning as pressure | 79 the theme from far away: its four strokes are the pulse now, each nearer; an eighth of nothing
// 80 the second drop: beside the tip, into the cloud on 80.3 | 81 one blow, its fifteen walls | 82 the theme, one note every half bar | 86 what was, beat by beat, then eighths | 87.2 white, one octave a sixteenth | 88.0 cut
#include "beast.h"                                                    // the first drop's beast, a second time

namespace {
void cut(St& x, long at, int fade = 96) { for (long i = std::max(0l, at - fade); i < x.n(); i++) { const float g = i < at ? float(at - i) / fade : 0; x.l[i] *= g; x.r[i] *= g; } }

// ================================================================ the storm's instruments
// Thunder has the shape of its channel: every piece of it sends one N-wave, and because it is long and crooked they arrive one after the other. D: metres to its foot; `fast` times faster than in nature
St thunder(double seconds, double D, uint64_t seed, double fast = 4, double wide = .8) {
  const int n = int(seconds * SR); St y(n); Rng r(seed); double x = 0, z = 0; const int N = 1400;
  for (int i = 0; i < N; i++) {
    const double h = 1281 * std::pow((i + r.u()) / N, 1.4); x += 7 * r.g(); z += 7 * r.g(); const double R = std::sqrt((D + x) * (D + x) + z * z + h * h), t0 = std::max(0., R - .97 * D) / 343 / fast * SR, big = std::pow(r.u(), 2.5);
    const double L = glide(.0012, .022, big) * SR, edge = std::max(1.5, .35 * (1 + R / 260) / 11000 * SR), a = std::pow(D / R, .8) * (.12 + big), p = clamp(wide * z / 90, -1, 1), gl = std::cos((p + 1) * PI / 4) * 1.414, gr = std::sin((p + 1) * PI / 4) * 1.414;
    for (long k = long(std::ceil(t0)); k < std::min<long>(n, long(t0 + L)); k++) { const double u = k - t0, v = a * (1 - 2 * u / L) * std::min(1., u / edge) * std::min(1., (L - u) / edge); y.l[k] += float(v * gl); y.r[k] += float(v * gr); } }
  y = norm(y); for (int c = 0; c < 2; c++) at8(y[c], [](double v) { return std::tanh(2.6 * v); }); fadeEnd(y, std::min(400., seconds * 300)); return norm(y); }

// The thunder of a kick is the kick: every piece of a crooked channel, three kilometres long, sends it once more, so it arrives nine hundred times, later and later. It rolls because of the channel's shape, not because of an echo
St rolled(const St& kick, double drive, uint64_t seed) {
  const int m = int(1.6 * SR); St ir(m); Rng r(seed); double x = 0, z = 0; const int N = 900; for (int i = 0; i < N; i++) { const double h = 1600 * std::pow((i + r.u()) / N, 1.25); x += 9 * r.g(); z += 9 * r.g(); const double D = 260, R = std::sqrt((D + x) * (D + x) + z * z + h * h), t = std::max(0., R - .97 * D) / 343 / 4 * SR, a = std::pow(D / R, 1.1) * std::pow(r.u(), 2.) * (r.u() < .5 ? -1 : 1), p = clamp(z / 120, -1, 1); if (t + 1 < m) { ir.l[int(t)] += float(a * std::cos((p + 1) * PI / 4)); ir.r[int(t)] += float(a * std::sin((p + 1) * PI / 4)); } }
  for (int c = 0; c < 2; c++) { double e = 0; for (float v : ir[c]) e += v * v; for (float& v : ir[c]) v /= float(std::sqrt(e)); }
  St d = kick; for (int c = 0; c < 2; c++) run(d[c], Bq::hp(45, .7)); St y = wet(d, ir, 40, kick.n()); for (int c = 0; c < 2; c++) { run(y[c], Lr4(240, false)); run(y[c], Bq::hp(55, .7)); } y = norm(y); for (int c = 0; c < 2; c++) { at8(y[c], [=](double v) { return std::tanh(drive * v); }); run(y[c], Lr4(390, false)); } lowMono(y, 110); return norm(y); }

// The sky answers: fifteen kilometres of cloud, no reflection one could point at, dark and seconds long. The only room in these bars, and every hole shuts it
St skyOf(const St& x, double t60, double hi, uint64_t seed) {
  const int m = int(t60 * 1.1 * SR); St ir(m); Rng r(seed); for (int c = 0; c < 2; c++) { double lump = 1, aim = 1; for (int i = 0; i < m; i++) { if (i % 2400 == 0) aim = std::pow(r.u(), 2) * 2.2; lump += .0012 * (aim - lump); const double t = double(i) / SR; ir[c][i] = float(r.g() * lump * (1 - std::exp(-t / .09)) * std::pow(10., -3 * t / t60)); } run(ir[c], Lr4(hi, false)); double e = 0; for (float v : ir[c]) e += v * v; for (float& v : ir[c]) v /= float(std::sqrt(e)); }
  return wet(x, ir, 130, x.n()); }

// An electric arc: the generator with burning air instead of a mouth. Its cords stay on f; what climbs is the resonance, from overtone lo to overtone hi while h(t) goes from 0 to 1. air: how much of it is tearing, 0 .. 1.5
St arc(long n, double f, const Fn& h, const Fn& env, double lo, double hi, double air, uint64_t seed, double sharp = .07) {
  Throat o; o.uni = .55; o.det = 9; o.alt = .9; o.late = .03; o.chaos = .007; o.flutter = .25; o.wind = .35 * air; o.teeth = .5 + air; o.chest = .12; o.low = 0; o.hp = 150; o.flat = .4; o.notch = .35; o.fold = .6;
  return throat(n, [=](double) { return f; }, [=](double) { return f; }, env, [=](double t) { const double x = clamp(h(t), 0, 1), R = f * glide(lo, hi, x); Vowel v; const double F[NF] = {R, R * 1.498, R * 2.02, 1900 * (1 + .8 * x), 3300 * (1 + .6 * x), 5200 * (1 + .4 * x), 8000}, A[NF] = {2, -7, -8, -15 + 6 * x, -15 + 7 * x, -18 + 9 * x, -22 + 10 * x};
    for (int i = 0; i < NF; i++) { v.f[i] = F[i]; v.b[i] = i < 3 ? 14 + sharp * F[i] : .16 * F[i]; v.a[i] = A[i]; } return v; }, o, seed); }

// Air that tears: cracks of N-waves, ever more of them and ever shorter, as the tip climbs; every one is a piece of the channel. Nothing in it rings and nothing slides: a rising tone would be a laser gun
St ascent(double seconds, double from, uint64_t seed) {                // from: where in the climb it begins, 0 .. 1
  const int n = int(seconds * SR), N = int(3400 * seconds); St y(n), low(n); Rng r(seed); for (int i = 0; i < N; i++) { const double u = std::pow(r.u(), .6), h = from + (1 - from) * u, t = u * n, L = glide(.0042, .00034, std::pow(h, .8)) * std::exp(.5 * r.g()) * SR, a = std::pow(r.u(), 4) * (.10 + .90 * std::pow(h, 1.4)) * (r.u() < .03 ? 2.5 : 1), p = clamp((.10 + .9 * h) * r.g() * .7, -1, 1), gl = std::cos((p + 1) * PI / 4), gr = std::sin((p + 1) * PI / 4), edge = std::max(1.5, .08 * L);
    for (long k = long(std::ceil(t)); k < std::min<long>(n, long(t + L)); k++) { const double q = k - t, v = a * (1 - 2 * q / L) * std::min(1., q / edge) * std::min(1., (L - q) / edge); y.l[k] += float(v * gl); y.r[k] += float(v * gr); } }
  Env lump(5, 40); double aim = 1; Svf f[2]; for (int i = 0; i < n; i++) { const double h = from + (1 - from) * i / n; if (i % 700 == 0) aim = r.in(.3, 1.6); const double g = lump(aim) * std::pow(h, 1.3); if (i % 32 == 0) for (auto& q : f) q.set(140 + 260 * h, .9); f[0](r.g()); f[1](r.g()); low.l[i] = float(g * f[0].lp); low.r[i] = float(g * f[1].lp); }
  y = norm(y); add(y, norm(low), 0, .55); y = press(y, 2.2); fadeEnd(y, 5); return norm(y); }

// One syllable of the arc: a rattle on the pulses of f that is torn rather than sung. h: where in the channel it stands; there it stays, for what slides or rings clean is a toy
St tongue(double f, double len, double h, double air, uint64_t seed, double sharp = .5, double p = .25) { const long m = std::lround(len * S16); const double T = len * S; St y = arc(m, f, [=](double t) { return h + .06 * t / T; }, [=](double t) { const double u = t / T; return u >= 1 ? 0. : (1 - std::exp(-t / .0004)) * std::pow(1 - u, p); }, 4, 30, air, seed, sharp); fadeEnd(y, 2); return y; }

// Light that runs along the bridge is cut by its hangers, 24 a beat, and so is the ringing iron: near and hard at first, far and dull at last, the left row and the right row in turn
St strobed(const St& x, double beats) {
  const int n = x.n(); St y(n); for (int c = 0; c < 2; c++) { Svf q; for (int i = 0; i < n; i++) { const double b = double(i) / (4 * S16), u = std::fmod(b, 1), k = std::floor(u * 24), t = (u * 24 - k) / 24 * 4 * S; const bool mine = (int(k) & 1) == c; if (i % 16 == 0) q.set(glide(11000, 1300, u), .7); const double g = (1 - std::exp(-t / .0004)) * std::exp(-t / glide(.0055, .011, u)) * (1 - .5 * u) * (mine ? 1 : mix(.15, .75, u)); q(x[c][i] * g); y[c][i] = float(b < beats ? q.lp : 0); } }
  for (int c = 0; c < 2; c++) at8(y[c], [](double v) { return std::tanh(1.8 * v); }); return norm(y); }

// The hum of a city: transformers, ballasts, signs, all on one grid. off[k]: when district k goes dark, seconds; sag(t): how fast the grid turns, 50 Hz while it holds
St hum(double seconds, const std::vector<double>& off, const Fn& turn, uint64_t seed) {
  const int n = int(seconds * SR), K = int(off.size()), M = 22; St y(n); Rng r(seed); std::vector<cd> w[2]; for (auto& q : w) q.resize(K * M); static const double A[M] = {0, -3, -3, -9, -10, -9, -14, -13, -17, -18, -19, -20, -22, -23, -24, -25, -26, -27, -28, -29, -30, -31};
  for (int k = 0; k < K; k++) { const double pan = r.b(); for (int m = 0; m < M; m++) { const double a = db(A[m] + 5 * r.g()) / std::sqrt(double(K)), ph = r.u() * TAU; w[0][k * M + m] = std::polar(a * std::cos((pan + 1) * PI / 4) * 1.414, ph); w[1][k * M + m] = std::polar(a * std::sin((pan + 1) * PI / 4) * 1.414, ph + (m ? r.g() : 0)); } }
  std::vector<double> fl(K, 0.), aim(K, 0.); double ph = 0; std::vector<cd> now[2]; now[0].resize(M); now[1].resize(M); for (int i = 0; i < n; i++) { const double t = double(i) / SR; if (i % 48 == 0) { for (int c = 0; c < 2; c++) std::fill(now[c].begin(), now[c].end(), cd(0)); for (int k = 0; k < K; k++) { if (i % 4800 == 0) aim[k] = r.g(); fl[k] += .012 * (aim[k] - fl[k]); const double g = (1 - smooth(off[k], off[k] + .006, t)) * std::exp(.35 * fl[k]); if (g > 0) for (int c = 0; c < 2; c++) for (int m = 0; m < M; m++) now[c][m] += w[c][k * M + m] * std::polar(g, fl[k] * (m + 1) * .5); } }
    const cd z = std::polar(1., ph); cd q = z; double l = 0, R = 0; for (int m = 0; m < M; m++) { l += (now[0][m] * q).imag(); R += (now[1][m] * q).imag(); q *= z; } y.l[i] = float(l); y.r[i] = float(R); ph += TAU * 2 * turn(t) / SR; if (ph > TAU) ph -= TAU; }
  return y; }

// A front on its way to us, `beats` of light away; it arrives at the end. Loudness goes as one over its distance, and the air lets go of its highs only when it is near
St front(double beats, uint64_t seed, double tone) {
  const int n = int(beats * 4 * S16); St y(n); Rng r(seed); Svf a[2], b[2], c0[2]; Env lump(9, 60); double g0 = 0, ph = 0; for (int i = 0; i < n; i++) { const double d = beats * (1 - double(i) / n), g = .10 / (d + .10); if (i % 16 == 0) { const double fc = 160 + 7500 * std::pow(g, 1.1); for (int c = 0; c < 2; c++) { a[c].set(fc, .8); b[c].set(fc * .45, 1.6); c0[c].set(70, 1.1); } } if (i % 900 == 0) g0 = r.in(.45, 1.35);
    const double q = lump(g0), z = r.b(); ph += TAU * tone / SR; for (int c = 0; c < 2; c++) { const double w = .75 * z + .55 * r.b(); a[c](w); b[c](w); c0[c](w); y[c][i] = float(g * q * (a[c].lp * .8 + b[c].bp * 1.1 + c0[c].bp * 1.4) + g * .25 * std::sin(ph) * (1 + .6 * std::sin(TAU * 28.07 * i / SR))); } }
  return y; }

// Inside the cloud: walls 320 m apart, a sixteenth of light. A blow comes back from one after the other, left and right in turn, each time thicker and darker
St canyon(int walls, double fall, double cutoff, double darker, uint64_t seed) {
  St y((walls + 3) * S16); Rng r(seed); for (int k = 1; k <= walls; k++) { const int m = int((.004 + .0032 * k) * SR); St b(m * 5); for (int c = 0; c < 2; c++) { for (int i = 0; i < b.n(); i++) { const double u = double(i) / m; b[c][i] = float(r.g() * std::pow(u * 1.6, .6) * std::exp(-1.6 * u)); } run(b[c], Lr4(cutoff * std::pow(darker, k - 1), false)); run(b[c], Bq::hp(300, .7)); }
    const double e = std::sqrt((rms(b.l) * rms(b.l) + rms(b.r) * rms(b.r)) / 2 * b.n()); add(y, b, long(k) * S16, std::pow(fall, k - 1) / e, (k & 1 ? .85 : -.85)); } return y; }

// 63: the light that went up the well comes out of it. Without the well's walls only the thin gold of its last tone is left, and it climbs: overtone after overtone of F1, from the tenth, that A, to the seventeenth, the call's G flat, all of it two octaves up, one an eighth, each there before the last has gone. Between two of them it purrs, at F1: what is about to answer
St gold(uint64_t seed) {
  const int n = 16 * S16; St y(n); std::vector<St> v(8); par(8, [&](int k) { v[k] = St(n); for (int c = 0; c < 2; c++) { Rng r(seed + k * 40 + 12 + c); const double f = 4 * (10 + k) * hz("F1"); Svf a, b; a.set(f, 90); b = a; One slow; slow.set(5); double ph = r.u() * TAU; const double w = TAU * f * (1 + (c ? 1 : -1) * .00242) / SR;
      for (int i = 0; i < n; i++) { const double x = std::min(7., 8. * i / n), e = std::floor(x), h = e + smooth(.30, 1, x - e), d = (h - k) / .72, g = std::exp(-d * d); a(r.b()); b(a.bp * a.k); const double z = 1 + 9 * slow(r.b()); ph += w; if (g > 4.5e-4) v[k][c][i] = float(g * (.55 * z * std::sin(ph) + 9 * b.bp * b.k)); } } });
  for (auto& q : v) add(y, q, 0); y = press(norm(y), 1.6);
  for (int i = 0; i < n; i++) { const double b = double(i) / (4 * S16); double g = mix(1, .5, smooth(0, .7, b)) * db(5 * smooth(2, 4, b)); for (double at : {1., 2.}) if (b > at) g *= 1 + .6 * smooth(0, .12, b - at) * std::exp(-(b - at) / .5); y.l[i] *= float(g); y.r[i] *= float(g); }      // more of it on 63.1 and 63.2
  fadeEnd(y, 2); return norm(y); }

// Through one small hole into a dark room: no sides, and of what is outside only what lies below cut(u), u from 0 to 1
void through(St& x, long from, long to, const Fn& cut) {
  Svf a, b; for (long i = from; i < to; i++) { if ((i - from) % 16 == 0) { const double c = cut(double(i - from) / (to - from)); a.set(c, .54); b.set(c, 1.31); } a(.5 * (x.l[i] + x.r[i])); b(a.lp); x.l[i] = x.r[i] = float(b.lp); } }
St indoors(St x, uint64_t seed, double close = .3) {      // and the close walls of that room around it
  const St w = norm(wet(x, walls('c', 0, seed), 110)); x = norm(x); add(x, w, 0, close); run(x, Bq::hp(70, .7)); return norm(x); }

// What the wall of the dark room shows of a sound: all of it, but small and turned round
St onTheWall(const St& x) { const int n = int(x.n() / 1.6); St y(n); for (int c = 0; c < 2; c++) for (int i = 0; i < n; i++) { const double q = x.n() - 1 - i * 1.6; const int k = int(q); if (k > 0) y[c][i] = float(mix(x[c][k], x[c][k - 1], q - k)); } through(y, 0, n, [](double) { return 1800.; }); fadeEnd(y, 200); return norm(y); }

// Light that pours over roofs, towards us: eight ridges a beat, each nearer, brighter and farther to its side than the last
St poured(const St& x) {
  const int n = x.n(); St y(n); Svf q[2]; for (int i = 0; i < n; i++) { const double u = std::min(.9999, double(i) / (4 * S16)), k = std::floor(u * 8), near = (k + 1) / 8, t = (u * 8 - k) / 8 * 4 * S, side = (int(k) & 1 ? 1 : -1) * .8 * near, g = std::pow(near, 1.6) * (1 - std::exp(-t / .002)) * std::exp(-t / mix(.030, .055, near)); if (i % 16 == 0) for (auto& f : q) f.set(glide(500, 9000, std::pow(near, 1.5)), .7);
    for (int c = 0; c < 2; c++) { q[c](x[c][i]); y[c][i] = float(q[c].lp * g * (1 + (c ? side : -side))); } }
  y = norm(press(norm(y), 1.6)); fadeEnd(y, 5); return y; }

St knocks(double size, double hard, uint64_t seed) { auto m = slab(); for (auto& k : m) { k.f /= size; k.tau *= size; } St y = strike(m, .3 * size, seed, hard), d = grit(.12, .016, seed + 1, 1300, 6000); d.l.resize(y.n()); d.r.resize(y.n()); y = norm(y); add(y, d, 0, .5); fadeEnd(y, 5); return norm(y); }
// The iron gate of the first drop falls shut on a borough
St shutOff(uint64_t seed) { auto m = gate(); for (auto& k : m) { k.f *= 1.1; k.tau *= .3; } St y = norm(strike(m, .5, seed, .5)); add(y, St(knock(1, seed, .3)), 0, .8); fadeEnd(y, 60); return norm(y); }

// Where the stroke of 64.0 forks: sixteenths after it began, metres of the branch, how much it shines, place on the screen. From the picture's own channel: music/track/forks.cc
const double FORKS[][4] = {{.982, 105, 3.8, .006}, {2.183, 49, 1.6, .010}, {2.429, 98, 4.5, .006}, {2.636, 126, 6.9, .004}, {3.772, 154, 18.8, .001}, {4.078, 31, 2.3, .004}, {4.632, 305, 47.6, -.005}, {5.014, 66, 4.0, -.011}, {5.269, 46, 2.7, -.010}, {5.612, 308, 53.5, .006}, {5.968, 63, 3.7, 0}, {6.239, 150, 17.8, .010}, {6.350, 46, 3.2, -.003}, {6.519, 63, 5.5, .008}, {6.723, 144, 19.3, .007}, {7.349, 49, 2.1, .011},
  {7.488, 220, 9.8, .013}, {7.622, 140, 15.6, .014}, {8.079, 105, 5.0, .019}, {8.211, 543, 98.1, .020}, {8.593, 154, 13.3, .018}, {9.334, 133, 15.3, .013}, {9.408, 234, 22.9, .027}, {9.682, 94, 4.7, .006}, {9.918, 147, 9.8, .026}, {9.927, 388, 63.5, .002}, {10.129, 119, 4.6, -.001}, {10.232, 189, 10.6, 0}, {10.818, 140, 10.9, .002}, {11.225, 98, 5.9, -.002}};
}

void sec_63(Part& p) {
  const int n = p.n();
  p.level(63, 0, 0); p.level(64, 0, 2); p.level(65, 0, 3.6); p.level(72, 0, 3.6); p.level(78, 0, 0); p.level(80, 0, 3.2); p.level(86, 0, 3);

  // ================================================================ 63 outdoors
  // ---- the city hums from the first sample to 78.3, and only the holes let one hear it. 78.0-78.3: six boroughs go dark, one an eighth. The grid holds its 50 Hz to the last lamp: a falling buzz would be a game that is over
  { std::vector<double> off; for (int k = 0; k < 78; k++) off.push_back(p.sec(78, 2 + 2 * std::min(5, int(6 * std::sqrt(k / 78.))))); St h = hum(p.sec(78, 13), off, [](double) { return 50.; }, 63), w = skyOf(h, 1.1, 1500, 630); for (int c = 0; c < 2; c++) run(h[c], Bq::lp(900, .6)); h = norm(h); add(h, norm(w), 0, .9);
    h = loud(h, -40, p.at(63, 4), p.at(64)); for (long i = p.at(77, 8); i < h.n(); i++) { const float g = float(db(18 * smooth(p.at(77, 8), p.at(78), i)) * (1 - smooth(p.at(78, 12), p.at(78, 13), i))); h.l[i] *= g; h.r[i] *= g; } add(p.bus("hum"), h, 0); }
  // ---- and its breath: ten thousand roads, all of them too far away to be heard one by one. As wide as nothing in the piece before it
  { St w(p.sec(78, 13) * SR); for (int c = 0; c < 2; c++) { Rng r(630 + c); One a, b2; a.set(170); b2.set(900); Env slow(900, 900); double aim = 1; for (int i = 0; i < w.n(); i++) { if (i % 30000 == 0) aim = r.in(.6, 1.4); const double z = r.g(); w[c][i] = float(slow(aim) * (a(z) + .35 * b2(z))); } run(w[c], Bq::hp(70, .7)); } w = loud(w, -44, p.at(63, 4), p.at(64)); for (int i = 0; i < w.n(); i++) { const float g = float(std::min(1., i / 60.) * (1 - smooth(p.at(78), p.at(78, 12), i))); w.l[i] *= g; w.r[i] *= g; } add(p.bus("hum"), w, 0); }
  // ---- 63.1: the spark that leaves the well climbs into the cloud within a beat
  p.put("gold", 63, 0, 0, [] { return loud(gold(63), -27); }); p.event("lead", 63, 0, .8, hz("A4"), 16);
  p.call(63, 4); p.put("spark", 63, 4, 0, [] { const int m = 4 * S16; St y(m); Rng r1(1), r2(2); Svf f[4]; for (int i = 0; i < m; i++) { const double u = double(i) / m; if (i % 16 == 0) { const double c = glide(hz("Gb5"), 7000, u); f[0].set(c, 9); f[1].set(c * 1.02, 9); f[2].set(c * 2.1, 5); f[3].set(c * 2.13, 5); } const double a = r1.b(), b = r2.b(), g = std::pow(u, .5) * std::pow(1 - u, 1.2); f[0](a); f[1](.6 * a + .6 * b); f[2](a); f[3](b); y.l[i] = float(g * (f[0].bp + .4 * f[2].bp)); y.r[i] = float(g * (f[1].bp + .4 * f[3].bp)); } return loud(y, -45); });

  // ================================================================ 64 the stroke
  p.event("strike", 64, 0, 1, hz("F1"), 12); p.event("answer", 64, 0, 1, hz("F2"), 4);
  p.put("stroke", 64, 0, -2, [] { St y(4 * S16); add(y, thunder(1.2, 90, 640, 6), 0, 1); add(y, St(snare(1, 640)), 0, .7); add(y, boom(1.2, 640, .2), 0, .6); cut(y, long(1.7 * S16), 3000); return norm(y); });      // its foot, close and dry
  p.put("stroke", 64, 0, -4, [] {                                    // the climb: three beats, narrow at first, then as wide as the sky; it cracks where the picture's channel forks
    const long m = 12 * S16; St a = ascent(12 * S, 0, 641); a.l.resize(m); a.r.resize(m);
    for (auto& f : FORKS) { const double sz = std::pow(f[2] / 98, .45), up = f[0] / 12; const uint64_t id = uint64_t(f[0] * 1000); const long at = std::lround(f[0] * S16); St c = thunder(.05 + .3 * sz, 60, id, 14); for (int q = 0; q < 2; q++) run(c[q], Bq::hp(160 + 900 * up, .7)); add(a, c, at, 1.1 * sz * (.4 + .6 * up), clamp(f[3] * 30, -.8, .8)); }
    width(a, [=](int i) { return .25 + 1.1 * std::pow(double(i) / m, 1.5); }); cut(a, long(11.6 * S16), 60); return norm(a); });
  p.put("stroke", 64, 0, -9, [] { St b(6 * S16); add(b, thunder(1.1, 160, 644, 5, 1.4), 0, 1); add(b, boom(1.2, 644, .5), 0, .8); St w = skyOf(b, 6, 3000, 640); w.l.resize(12 * S16); w.r.resize(12 * S16); for (int c = 0; c < 2; c++) std::reverse(w[c].begin(), w[c].end()); for (int i = 0; i < w.n(); i++) { const float g = float(std::pow(double(i) / w.n(), 1.6)); w.l[i] *= g; w.r[i] *= g; } cut(w, long(11.6 * S16), 60); return norm(w); });      // the cloud glows from inside before the stroke is there: its own thunder, backwards
  for (auto& f : FORKS) if (f[2] > 9) p.event("thud", 64, f[0], std::pow(f[2] / 98, .5), hz("F3"), f[1] / 427 * 4);
  // ---- 64.3: the cloud catches fire
  p.event("strike", 64, 12, 1, hz("F1"), 4); p.kick(64, 12, 1, hz("F1")); p.sub(64, 12, 3, hz("F1"), .9);
  p.put("rain", 65, 0, -14, [] { St w = rain(11 * BAR / double(SR), 88); for (int c = 0; c < 2; c++) { run(w[c], Bq::hp(900, .7)); run(w[c], Bq::lp(7000, .7)); } return norm(w); });      // one hears the rain where light falls on it: it breathes with the kick
  p.put("rain", 76, 0, -14, [] { St w = rain(2 * BAR / double(SR), 76); for (int c = 0; c < 2; c++) { run(w[c], Bq::hp(900, .7)); run(w[c], Bq::lp(7000, .7)); } return norm(w); });
  p.put("stroke", 64, 12, -1, [] { const int m = 3 * S16; St y(m); add(y, thunder(1.1, 160, 644, 5, 1.4), 0, 1); add(y, boom(1.2, 644, .5), 0, .8); Rng r1(3), r2(4); Svf f[2]; for (int i = 0; i < m; i++) { const double t = double(i) / SR; if (i % 16 == 0) for (auto& q : f) q.set(300 + 6500 * (1 - std::exp(-t / .03)) * std::exp(-t / .16), .7); const double g = (1 - std::exp(-t / .012)) * std::exp(-t / .28); f[0](r1.b()); f[1](r2.b()); y.l[i] += float(1.3 * g * f[0].lp); y.r[i] += float(1.3 * g * f[1].lp); } for (int c = 0; c < 2; c++) at8(y[c], [](double v) { return std::tanh(1.7 * v); }); fadeEnd(y, 30); return norm(y); });

  // ================================================================ 65-78 the beat
  auto root = [](int b, int q) { return b > 65 && b % 2 && q ? "Gb1" : "F1"; };      // the floor stays where it is; only X lifts it, by a semitone, for three beats. A bass that follows the tune makes a video game of it
  for (int b = 65; b < 78; b++) for (int q = 0; q < 4; q++) {
    if (b == 71 && q) continue; const double f = hz(root(b, q)); p.kick(b, q * 4, 1, f); p.event("surge", b, q * 4, 1, f, 12); if (b == 65 || (b == 71 && !q)) continue;
    p.sub(b, q * 4 + 1.9, .95, f, .95); p.sub(b, q * 4 + 3, .75, f, .8); }                                                   // the floor: a kick, a hole, two short steps
  p.sub(71, 4, 11.6, hz("Gb1"), .8);
  // ---- the riff, 2-2-2-3-2-2-3 over the straight four: a low electric rattle, 44 pulses a second, and the iron bar at its corners (Constantinople called with a hammered bar before it had bells; 66 is Hagia Sophia)
  static const int LIMP[7] = {0, 2, 4, 6, 9, 11, 13}; p.like("riff", "growl"); p.like("sing", "growl"); p.like("tiny", "stones");
  auto rattle = [=](int b, int s) { const bool lng = s == 6 || s == 13; return tongue(hz(b % 2 && s >= 4 ? "Gb1" : "F1"), lng ? 2.3 : 1.45, .24 + .05 * ((b * 7 + s) % 3) + .016 * (b - 66), 1.3, b * 100 + s, .30, lng ? .3 : .4); };
  for (int b = 66; b < 72; b++) for (int s : LIMP) { if ((b == 71 && s >= 4) || (b / 2 == 34 && s >= 8) || b == 70) continue; p.put("riff", b, s, -7, [=] { St y = rattle(b, s); for (int c = 0; c < 2; c++) run(y[c], Lr4(2200, false)); return y; }, .22 * ((s >> 1) & 1 ? 1 : -1)); p.event("wob", b, s, .7, hz("F1"), 1.5);
      if (s == 0 || s == 6 || s == 13) { p.put("bar", b, s, -5, [=] { return iron(b % 2 && s ? std::vector<double>{hz("Gb3"), hz("Db4")} : std::vector<double>{hz("F3"), hz("C4"), hz("F4")}, 1.9 * S, .9, b * 100 + s); }); p.event("stab", b, s, .9, hz("F4"), 2); } }
  // ---- a crack on the fourth beat from 68; small sand in sixteenths, limping, from 70. No open hat between the kicks: that is a dance, not a storm
  static const char* SAND = "2.5.3.6.2.5.4.7."; for (int b = 68; b < 78; b++) { if (b != 71 && b != 76) { p.put("crack", b, 12, -4, [=] { St y(snare(1, b * 7 + 12)); for (int c = 0; c < 2; c++) run(y[c], Lr4(500, true)); return norm(y); }); p.event("snare", b, 12, .8, 174.6, 2); }
    if (b >= 70 && b != 71) for (int s = 0; s < 16; s++) if (SAND[s] != '.') p.put("hats", b, s, -13, [=] { St y = hat(.03, (SAND[s] - '0') / 7., b * 16 + s); for (int c = 0; c < 2; c++) run(y[c], Bq::lp(8000, .7)); return y; }, .3 * (s & 2 ? 1 : -1)); }

  // ---- 68-70: what the wall of the dark room shows is two beats old: every hit of the riff comes back backwards, tiny, left and right exchanged
  for (int b : {68, 69}) { for (int s : {0, 2, 4, 6}) { p.put("tiny", b, 8 + s, -12, [=] { St x = rattle(b, s); add(x, iron({hz(b % 2 && s >= 4 ? "Gb3" : "F3"), hz("C4")}, 1.4 * S, .8, b * 10 + s), 0, s ? 0 : .8); return onTheWall(x); }, s % 4 ? .5 : -.5); p.event("drop", b, 8 + s, s ? .7 : 1, hz("F5"), 1); } }

  // ---- 70: a stroke on either shore on every beat, F on the left, G flat on the right. They run towards each other and meet on the eighth; what they are together comes towards us
  for (int k = 0; k < 5; k++) { const int b = 70 + k / 4; const double s = k % 4 * 4; p.event("front", b, s + 2, 1, hz("F3"), 2);
    p.put("shore", b, s, -5, [=] { const int m = 4 * S16; St o(m); for (int side : {0, 1}) { const St a = iron(side ? std::vector<double>{hz("Gb3"), hz("Db4"), hz("Gb4")} : std::vector<double>{hz("F3"), hz("C4"), hz("F4")}, 3.9 * S, 1, 7000 + k * 2 + side); for (int i = 0; i < std::min(m, a.n()); i++) { const double u = double(i) / S16, near = smooth(0, 2., u), pn = (side ? 1 : -1) * (1 - .85 * near), x = .5 * (a.l[i] + a.r[i]) * (u < 2 ? 1 : 1 + .9 * smooth(2, 3.9, u)); o.l[i] += float(x * std::cos((pn + 1) * PI / 4)); o.r[i] += float(x * std::sin((pn + 1) * PI / 4)); } }
      o = norm(o); St c = thunder(.3, 80, 7050 + k, 9, .3); run(c, Bq::hp(250, .7)); add(o, c, 2 * S16, .5); add(o, St(snare(.8, 70 + k)), 2 * S16, .5); fadeEnd(o, 5); return o; }); }
  // ---- 68-71: the dark room. Five strokes behind the old city, and each comes in through one small hole: a blow without an edge, its iron only a glow, and it sinks softly
  static const double BOLT[5][2] = {{68, 8}, {69, 8}, {70, 0}, {70, 8}, {71, 0}};
  auto muffled = [](bool x, uint64_t id) { const int m = 7 * S16; St y(m); add(y, thunder(.7, 160, id, 5, 1.4), 0, .35); add(y, St(snare(1, id)), 0, .2); add(y, boom(1.1, id, .3), 0, .8); add(y, iron(x ? std::vector<double>{hz("Gb2"), hz("Db3"), hz("Gb3")} : std::vector<double>{hz("F2"), hz("C3"), hz("F3")}, 6.9 * S, 1, id), 0, 2); through(y, 0, m, [](double u) { return glide(900, 380, u); });
    y = press(norm(y), 2.2); for (int i = 0; i < m; i++) { const float g = float(std::exp(-std::max(0., double(i) / S16 - 1.5) / 2.2)); y.l[i] *= g; y.r[i] *= g; } y = indoors(y, id); fadeEnd(y, 200); return loud(y, -14, 0, 4 * S16); };
  for (auto& q : BOLT) { const int b = int(q[0]); const uint64_t id = uint64_t(b * 16 + q[1]); const bool x = b == 69; p.event("strike", b, q[1], 1, hz(x ? "Gb1" : "F1"), 6); p.put("room", b, q[1], 0, [=] { return muffled(x, id); }); }
  // ---- 71.1: the storm goes on outside. We fly to the hole: what comes through it gets nearer and brighter from beat to beat, until it opens on 72.0
  p.put("room", 71, 4, -4, [=] { const int m = 12 * S16; const double f = hz("Gb1"); const std::vector<Hit> beats{{0, 1, f}, {4 * S, 1, f}, {8 * S, 1, f}}; St o(m); add(o, St(lows(m, beats, [=](double) { return f; }, [](double) { return 0.; }).kick), 0, .6); for (auto& q : beats) add(o, St(knock(1, uint64_t(q.t * 1e4))), long(q.t * SR), .4); for (int s : {4, 6, 9, 11, 13}) add(o, rattle(71, s), long(s - 4) * S16, .4); for (int s : {6, 13}) add(o, iron({hz("Gb3"), hz("Db4")}, 1.9 * S, .95, 7100 + s), long(s - 4) * S16, .6);
    through(o, 0, m, [](double u) { return glide(260, 6500, std::pow(u, 1.7)); }); o = indoors(o, 71, .5); for (int i = 0; i < m; i++) { const float g = float(db(-14 * (1 - std::pow(double(i) / m, 1.4)))); o.l[i] *= g; o.r[i] *= g; } fadeEnd(o, 5); return o; });
  for (int q = 1; q < 4; q++) p.event("kick", 71, q * 4, .4 + .2 * q, hz("Gb1"), 3);
  p.put("shore", 71, 4, -9, [] { St y = front(3, 71, hz("Gb2")); return norm(y); });

  // ---- 72-76: the iron keeps hammering the corners. The light climbs, the iron goes down against it: F, G flat, E flat, D flat
  { static const std::vector<const char*> UP[4] = {{"F3", "C4", "F4"}, {"Gb3", "Db4", "Gb4"}, {"Eb3", "Bb3", "Eb4"}, {"Db3", "Gb3", "Db4"}}; 
    for (int b = 73; b < 76; b++) for (int s : {0, 6, 13}) { std::vector<double> f; for (auto* c : UP[b > 73 || s ? b - 72 : 0]) f.push_back(hz(c)); const uint64_t id = b * 100 + s; p.put("bar", b, s, -4, [=] { return iron(f, 1.9 * S, .95, id); }); p.event("stab", b, s, .95, f[0], 2); }
    for (int b = 72; b < 78; b++) for (int s : LIMP) { p.put("riff", b, s, -7, [=] { St y = rattle(b, s); for (int c = 0; c < 2; c++) run(y[c], Lr4(2200, false)); return y; }, .22 * ((s >> 1) & 1 ? 1 : -1)); p.event("wob", b, s, .7, hz("F1"), 1.5); } }
  // ---- 72: the bridge. In this bar the iron stands on the beats and the hangers cut it, 24 a beat, away from us
  for (int q = 0; q < 4; q++) { p.event("strike", 72, q * 4, 1, hz("F1"), 4); p.put("rails", 72, q * 4, -8, [=] { St y = iron({hz("F2"), hz("C3"), hz("F3"), hz("C4"), hz("F4")}, 3.95 * S, 1, 7200 + q); return strobed(y, 1); }); for (int k = 0; k < 24; k++) p.event("string", 72, q * 4 + k / 6., .9 - .4 * k / 23, hz("F3"), .4); }
  // ---- 74: four strokes round a mosque, one a beat, from left to right as they stand in the picture; what each one throws on the other side is its shadow, an eighth later
  for (int q = 0; q < 4; q++) { const double side = std::vector<double>{-.95, -.35, .35, .95}[q]; p.event("strike", 74, q * 4, 1, hz("F1"), 4); auto crackOf = [=] { St y = thunder(.32, 70, 740 + q, 9, .3); add(y, St(snare(1, 744 + q)), 0, .6); run(y, Bq::hp(300, .7)); fadeEnd(y, 40); return norm(y); };
    p.put("round", 74, q * 4, -3, crackOf, side); p.put("round", 74, q * 4 + 2, -11, [=] { St y = crackOf(); run(y, Bq::lp(1700, .6)); return y; }, -side); }
  // ---- 73: the light comes over the roofs towards us, ridge by ridge
  for (int q = 0; q < 4; q++) p.event("strike", 73, q * 4, 1, hz("F1"), 4); for (int q = 0; q < 4; q++) for (int k = 0; k < 8; k++) { const double near = (k + 1) / 8.; p.put("roofs", 73, q * 4 + k * .5, -24 + 15 * near * near, [=] { St y = knocks(.75 + .12 * (k % 3), .3 + .7 * near, 7300 + q * 8 + k); run(y, Bq::lp(1200 + 9000 * near * near, .6)); return norm(y); }, (k & 1 ? 1 : -1) * .9 * near); if (k % 2 == 0) p.event("thud", 73, q * 4 + k * .5, near, hz("F3"), .5); }
  // ---- 75.1: the call as a scream: a bow on the iron, G flat in four octaves, for three beats. The answer comes from four sides
  for (int q = 0; q < 4; q++) p.event("strike", 75, q * 4, 1, hz("F1"), 4); p.event("call", 75, 4, 1, hz("Gb5"), 12); p.put("howl", 75, 4, -9, [] { return bowed({{hz("Gb2"), .7}, {hz("Gb3"), 1}, {hz("Db4"), .5}, {hz("Gb4"), .8}, {hz("Gb5"), .55}}, 11.8 * S, [](double t) { return std::pow(clamp(t / (11.8 * S), 0, 1), 1.6); }, 751); });

  // ================================================================ 76 the storm at its height. It strikes the theme, F C D flat G flat, one note a beat, each from another side as the strokes stand round the mosque; an eighth later the shadow of each lies opposite, dark
  static const std::vector<const char*> THEME[4] = {{"F3", "C4", "F4"}, {"C3", "C4"}, {"Db3", "Gb3", "Db4"}, {"Gb2", "Db3", "Gb3"}}; static const double SIDE[4] = {-.8, -.3, .3, .8};
  auto notes = [](const std::vector<const char*>& c) { std::vector<double> f; for (auto* q : c) f.push_back(hz(q)); return f; };
  for (int q = 0; q < 4; q++) { const std::vector<double> f = notes(THEME[q]); auto crackOf = [=] { St y = thunder(.32, 70, 760 + q, 9, .3); add(y, St(snare(1, 764 + q)), 0, .6); run(y, Bq::hp(300, .7)); fadeEnd(y, 40); return norm(y); };
    p.event("strike", 76, q * 4, 1, f[0], 4); p.event("stab", 76, q * 4, 1, f[0], 3); if (q == 3) p.event("snare", 76, 12, .8, 174.6, 2);
    p.put("bar", 76, q * 4, -2.5, [=] { return iron(f, 2.9 * S, 1, 7600 + q); }, .8 * SIDE[q]); p.put("round", 76, q * 4, -4, crackOf, SIDE[q]);
    p.put("round", 76, q * 4 + 2, -8, [=] { St y = iron(f, 1.9 * S, .9, 7610 + q); add(y, crackOf(), 0, .5); run(y, Bq::lp(1300, .6)); return norm(y); }, -SIDE[q]); }
  // ---- 77: light pours over the roofs, one wave a beat: iron that comes from far, cut by the ridges, and breaks over us on the next kick. F, and then G flat three times, each an octave of light more: the answer would be F, on 78.0
  static const std::vector<const char*> WAVE[4] = {{"F2", "C3", "F3"}, {"Gb2", "Db3", "Gb3"}, {"Gb2", "Gb3", "Db4", "Gb4"}, {"Gb2", "Gb3", "Db4", "Gb4", "Gb5"}};
  for (int q = 0; q < 4; q++) { const std::vector<double> f = notes(WAVE[q]); p.event("strike", 77, q * 4, 1, f[0], 4); p.put("roofs", 77, q * 4, -6 + q, [=] { return poured(iron(f, 3.98 * S, 1, 7700 + q)); }); for (int k = 1; k < 8; k += 2) p.event("thud", 77, q * 4 + k * .5, (k + 1) / 8., f[0], .5); }

  // ================================================================ 78 the power fails: the iron gate falls, and then on borough after borough, one an eighth, each farther away. The storm's thunder knocks twice more without its kick, the second time softer, over an iron ground: the G flat that waits for its F until 80.0. From 79.0 on the four strokes are the pulse
  p.event("grid", 78, 0, 1, 0, 12); p.put("dark", 78, 0, -2, [] { return shutOff(760); });
  for (int k = 1; k <= 6; k++) { p.put("dark", 78, 2 * k, -5 - 3.4 * k, [=] { St y = shutOff(760 + k); run(y, Bq::lp(6500 * std::pow(.62, k), .6)); St o(6 * S16); add(o, norm(y), 0, 1 - .1 * k); add(o, norm(skyOf(o, 2.2, 1600, 770 + k)), 0, .15 + .12 * k); fadeEnd(o, 200); return norm(o); }, (k & 1 ? .8 : -.8) * (.2 + .12 * k)); p.event("thud", 78, 2 * k, 1 - .13 * k, hz("F2"), 1); }
  p.put("ground", 77, 8, 0, [] { St y = norm(bowed({{hz("Gb1"), .8}, {hz("Gb2"), 1}, {hz("Db3"), .6}, {hz("Gb3"), .3}}, 38 * S, [](double t) { const double b = t / (4 * S); return smooth(0, 2, b) * db(4 * smooth(3, 9.5, b)); }, 78));
    int k = 0; for (const char* q : {"Db4", "Gb4", "Db5"}) { const double at = 8. * ++k; add(y, bowed({{hz(q), 1}}, (38 - at) * S, [](double t) { return smooth(0, 1.2, t) * db(5 * t); }, 780 + k), long(at * S16), .28 / k); }      // and it climbs, an overtone more every half bar: the pull to 80.0
    run(y, Bq::lp(3000, .6)); return loud(y, -29, 8 * S16); });
  for (int q = 0; q < 2; q++) { p.put("pulse", 78, q * 8, 0, [=] { St k(16 * S16); add(k, St(knock(1, 780 + q)), 0); return loud(rolled(k, 1.3, 78), -21 - 5 * q, 0, 2 * S16); }); p.event("pulse", 78, q * 8, .5, hz("Gb1"), 6); }
  // ---- 78.2: sheet lightning. One sees only the cloud it lights, so there is no blow: the ground swells for a moment, a soft pressure, and the sky holds it
  p.event("flash", 78, 8, .9, hz("Gb2"), 6); p.put("sheet", 78, 8, 0, [=] { const int m = 20 * S16; auto swell = [](double t) { return smooth(0, .22, t) * std::exp(-std::max(0., t - .22) / .3); }; St y(m); add(y, bowed({{hz("Gb2"), 1}, {hz("Db3"), .8}, {hz("Gb3"), .8}, {hz("Db4"), .5}, {hz("Gb4"), .3}}, m / double(SR), swell, 782), 0); y = norm(y); add(y, norm(skyOf(y, 2.6, 2500, 78)), 0, .8);
    Rng r(200); Svf a; a.set(41, 2.2); St low(m); for (int i = 0; i < m; i++) { a(r.g()); low.l[i] = low.r[i] = float(a.bp * swell(double(i) / SR)); } y = norm(y); add(y, norm(low), 0, .4); fadeEnd(y, 400); return loud(y, -26, 0, 4 * S16); }, .25);

  // ================================================================ 79 the theme once more, from far away, and each of its strokes a beat of light nearer: the last thunder first, then the iron, then the crack. After G flat an eighth of nothing, and then the F
  static const double SHORE[4] = {-.18, .28, -.46, .58};
  for (int k = 0; k < 4; k++) { const std::vector<double> f = notes(THEME[k]); const double near = 1. / (4 - k); p.event("strike", 79, k * 4, .4 + .2 * k, f[0], 4);
    p.put("front", 79, k * 4, 0, [=] { St d(8 * S16); add(d, iron(f, 1.9 * S, 1, 790 + k), 0); add(d, thunder(.8, 300. * (4 - k), 795 + k, 6), 0, .8); add(d, St(snare(1, 790 + k)), 0, .7 * near); St w = norm(skyOf(d, 3, 1600, 795 + k)); run(d, Lr4(420 * std::pow(9., (k + 1) / 4.), false)); d = norm(d); add(d, w, 0, .5 * (1 - near)); fadeEnd(d, 200); return loud(d, -26 + 3.6 * k, 0, 2 * S16); }, SHORE[k]); }
  p.call(79, 4);

  // ================================================================ 80 the second drop. Few blows, long floors, and more of it is missing than there
  // ---- 80.0: beside the tip. The beast itself goes up, three beats in one breath, limbs of the channel pass on both sides, and on 80.3 the cloud swallows everything
  const Cords C; p.kick(80, 0, 1, hz("F1")); p.event("strike", 80, 0, 1, hz("F1"), 12); p.event("answer", 80, 0, 1, hz("F2"), 12); p.strikeIron(80, 0, 5.5, {"F3", "C4", "F4"}, 1); ground(p, 80, "0+11.2F1:.85");
  { Syl y; y.len = 11.2; y.f = hz("F2"); y.v0 = 'o'; y.v1 = 'a'; y.vel = 1; y.p = .06; speak(p, 80, y, C, 1, .1); y.rate = .5; y.v0 = 'u'; p.like("giant", "growl"); p.put("giant", 80, 0, -5, [=] { return roar(y, 8001, C, 1, .1); }); }
  p.put("impact", 80, 0, -3, [] { const int m = 3 * S16; St y(m); add(y, thunder(1.0, 60, 800, 7, 1.2), 0, 1); add(y, norm(strike(gate(), 1, 800, 1)), 0, .7); add(y, St(snare(1, 800)), 0, .7); fadeEnd(y, 60); return norm(y); });
  p.put("limbs", 80, 0, -9, [] { St y = ascent(11.2 * S, .35, 803); return y; });
  static const double LIMBS[8][3] = {{3.279, .3, -1}, {4.046, .45, -1}, {5.208, .9, 1}, {6.219, .9, -1}, {7.648, 1, 1}, {9.411, .7, -1}, {9.710, .6, 1}, {10.507, .95, -1}};      // the channel of 80.0: when, how large, which side
  for (auto& q : LIMBS) { p.put("limbs", 80, q[0], -13 + 8 * q[1], [=] { St y = thunder(.05 + .16 * q[1], 40, uint64_t(q[0] * 100), 12, .3); run(y, Bq::hp(260, .7)); fadeEnd(y, 20); return norm(y); }, .85 * q[2]); p.event("thud", 80, q[0], q[1], hz("F3"), 1); }
  p.kick(80, 12, 1, hz("F1")); p.sub(80, 12, 2.4, hz("F1"), .9); p.put("impact", 80, 12, -5, [] { St y = thunder(1.0, 300, 801, 5, 1.4); run(y, Bq::lp(1300, .6)); add(y, boom(.8, 801, .1), 0, .8); fadeEnd(y, 100); return norm(y); });
  // ---- 81: one blow, and its walls: here one learns how they answer, one a sixteenth
  p.kick(81, 0, 1, hz("F1")); ground(p, 81, "0+3F1:.9"); p.strikeIron(81, 0, 1.6, {"F3", "C4", "F4"}, .9); p.put("impact", 81, 0, -4, [] { St y(3 * S16); add(y, slam(1, 810, .8), 0, .9); add(y, stone(2.2, .9, 811), 0, .9); fadeEnd(y, 60); return norm(y); }); p.event("strike", 81, 0, 1, hz("F1"), 4); for (int k = 1; k < 16; k++) p.event("wall", 81, k, std::pow(.86, k), hz("F2"), 1);
  // ---- 82-86: the theme as the first drop has it, F C Db Gb F Gb, at half its speed. Kick, iron and beast together on the one, the snare behind us with its hall open for a whole beat; the iron limps, 0 6 13, as in the storm. The sky is shut before every bar, so that each blow comes out of nothing. 85 is X: one breath from G flat down to F
  static const char* const NOTE[8] = {"F2", "C3", "Db3", "Gb2", "F2", "Gb2", "Gb2", "F2"}; static const char* const WORDS[4] = {"0+5gaO9|h 9+4duO8", "0+5gOa9|h 9+5gaO8", "0+5guA9|h 9+5gaA8h", ""}; static const char* const KICK[4] = {"9.....7....8....", "9...9........7..", "9.....7....8....", "9...8..........."}; static const char* const FLOOR[4] = {"0+5.6F1 6+2F1:.8 9+5F1:.8", "0+5.6F1 9+5Gb1:.8", "0+5.6F1 6+2F1:.8 9+5Gb1:.8", "0+14Gb1>F1:.8"};
  static const std::vector<const char*> CHORD[8] = {{"F3", "C4", "F4"}, {"C3", "C4"}, {"Db3", "Gb3", "Db4"}, {"Gb2", "Db3", "Gb3"}, {"F3", "C4", "F4"}, {"Gb2", "Db3", "Gb3"}, {"Gb3", "Db4", "Gb4"}, {"F3", "C4", "F4"}};
  for (int b = 82; b < 86; b++) { const int k = b - 82; auto note = [=](double s) { return hz(NOTE[k * 2 + (s >= 8)]); }; p.drums(b, KICK[k], "................", k % 2 ? "" : "..............1."); p.snare(b, 8, 1, 4); for (const Syl& y : lyrics(WORDS[k], note)) speak(p, b, y, C); ground(p, b, FLOOR[k]);
    p.strikeIron(b, 0, 2, CHORD[2 * k], .9); if (b < 85) { p.strikeIron(b, 6, 2, CHORD[2 * k], .8); p.strikeIron(b, 13, 2, CHORD[2 * k + 1], .8); } p.event("strike", b, 0, 1, note(0), 5); p.event("strike", b, 8, 1, 174.6, 4); }
  { Groan g; g.s = 0; g.len = 14; g.stop = .2; groan(p, 85, g); }

  // ================================================================ 86 what was
  p.kick(86, 0, 1, hz("F1")); p.kick(86, 8, 1, hz("F1")); p.kick(87, 0, 1, hz("F1"));
  p.put("was", 86, 0, -4, [=] { St y(4 * S16); for (int s : {0, 2}) add(y, rattle(66, s), long(s) * S16); add(y, iron({hz("F3"), hz("C4"), hz("F4")}, 1.9 * S, 1, 860), 0, .7); return norm(y); });
  for (auto [b, s, len] : {std::tuple{86, 4, 4}, {87, 2, 2}}) p.put("was", b, s, -2.5, [=] { St y = muffled(false, 1096); cut(y, long(len) * S16, 96); return y; });      // the dark room: one stroke through its hole, until the cut
  p.put("was", 86, 8, -3, [] { return strobed(iron({hz("F2"), hz("C3"), hz("F3"), hz("C4"), hz("F4")}, 3.95 * S, 1, 862), 1); });
  p.put("was", 86, 12, -4, [] { St y = ascent(3.7 * S, .55, 863); return y; });
  p.put("was", 87, 0, -4, [=] { return rattle(66, 0); });
  p.call(87, 4); p.put("was", 87, 4, -7, [] { St y = strobed(iron({hz("F2"), hz("C3"), hz("F3"), hz("C4"), hz("F4")}, 1.95 * S, 1, 874), 1); cut(y, long(1.95 * S16), 600); return norm(y); });      // the bridge for an eighth where the call was, then an eighth of nothing
  // ---- 87.2: white. Eight sixteenths, and each opens one more octave, until all of them are there
  p.put("white", 87, 8, -3.4, [] { const int m = 8 * S16; St y(m); static const double LV[8] = {0, -1, -3, -5, -7, -9, -11, -13}; for (int o = 0; o < 8; o++) { St x(m); Rng r1(870 + o), r2(970 + o); const double fc = 62.5 * std::pow(2., o); for (int c = 0; c < 2; c++) { Bq a = Bq::bp(fc, 1.1), b = a; Rng& r = c ? r2 : r1; Rng rr(870 + o); for (int i = 0; i < m; i++) x[c][i] = float(b(a(o < 2 ? rr.g() : r.g()))); }
      const double e = rms(x.l); for (int k = o; k < 8; k++) { const long a0 = long(k) * S16, a1 = a0 + long(S16 * mix(.62, 1, k / 7.)); for (long i = a0; i < std::min<long>(a1, m); i++) { const double t = double(i - a0) / SR, g = db(LV[o] - 14 + .9 * k) / e * (1 - std::exp(-t / .0003)) * (k == 7 ? 1 : std::pow(1 - double(i - a0) / (a1 - a0), .3)); y.l[i] += float(x.l[i] * g); y.r[i] += float(x.r[i] * g); } } }
    for (int c = 0; c < 2; c++) at8(y[c], [](double v) { return std::tanh(1.4 * v); }); return norm(y); });
  for (int k = 0; k < 8; k++) { p.event("strike", 87, 8 + k, .4 * std::pow(1.14, k), hz("F1") * std::pow(2., k), 1); p.event("white", 87, 8 + k, (k + 1) / 8., hz("F1") * std::pow(2., k), 1); }
  p.play();

  // ================================================================ space
  St known = p.bus("kick"), late = known; add(known, St(knock(1, 71 * 16 + 12)), p.at(71, 12), db(-11)); for (long i = p.at(76); i < p.at(78); i++) known.l[i] = known.r[i] = 0; for (long i = 0; i < n; i++) if (i < p.at(74) || i >= p.at(78)) late.l[i] = late.r[i] = 0;
  { St& r = p.bus("roll"); r = rolled(known, 1.3, 5); St x = rolled(late, 1.3, 5); double e = 0, f = 0; for (long i = p.at(75); i < p.at(76); i++) { e += r.l[i] * r.l[i]; f += x.l[i] * x.l[i]; } const float g = float(std::sqrt(e / f)); for (long i = 0; i < n; i++) if (i < p.at(64, 12) || i >= p.at(76)) { r.l[i] = i < p.at(76) || i >= p.at(78) ? 0 : g * x.l[i]; r.r[i] = i < p.at(76) || i >= p.at(78) ? 0 : g * x.r[i]; } cut(r, p.at(78)); scale(r, db(-5)); }
  { St d(n); for (const char* q : {"kick", "crack", "bar", "round", "shore", "stroke"}) add(d, p.bus(q), 0, q[0] == 's' ? .3 : .8); cut(d, p.at(78), 400); St o = skyOf(d, 7, 1300, 9); cut(o, p.at(78), 200);
    One z; z.set(110); const double shut = db(-60); for (long i = p.at(66); i < p.at(78); i++) { const double x = std::fmod(double(i - p.at(66)) / S16, 16), len = 3; const bool open = i >= p.at(77) ? std::fmod(x, 4) >= 2 : i >= p.at(76) ? std::fmod(x, 4) < 2 : x < len || (x >= 6 && x < 6 + len) || x >= 13; const float g = float(z(open ? 1 : shut)); o.l[i] *= g; o.r[i] *= g; }      // it opens with the iron and is shut three sixteenths later: a rhythm made of space
    add(p.bus("sky"), o, 0, db(-8)); }
  { St d(n); for (const char* q : {"riff", "crack", "bar"}) add(d, p.bus(q), 0, q[0] == 'c' ? .6 : 1); cut(d, p.at(77, 14)); add(p.bus("slap"), openAir(d, 3200), 0, db(-6)); cut(p.bus("slap"), p.at(78)); }      // outdoors only what is far away answers: slaps after three and seven sixteenths
  { const V g = p.duck('g'), low = p.duck('l'); treat(p, "growl", "beast", {Bq::bell(240, .75, -5), Bq::bell(540, .9, -2), Bq::shelf(1200, 1, true), Bq::shelf(3500, 1, true), Bq::shelf(6500, -6, true)}, 2, true, g, low); treat(p, "rooms", "walls", {Bq::bell(240, .75, -6), Bq::bell(540, .9, -3), Bq::shelf(1200, 1, true), Bq::shelf(6500, -9, true)}, 0, false, g, low);   // as in the first drop
    St d(n); for (const char* q : {"kick", "impact", "iron"}) { const St& x = p.bus(q); const long a = p.at(81), m = std::lround(1.4 * S16); for (long i = 0; i < m; i++) { const float w = float((q[0] == 'k' ? 1.6 : 1) * (1 - smooth(.3 * m, m, i))); d.l[a + i] += x.l[a + i] * w; d.r[a + i] += x.r[a + i] * w; } }
    St w = wet(d, canyon(15, .84, 600, .95, 81), 160, n); cut(w, p.at(82)); add(p.bus("canyon"), w, 0, db(-6));                                                                                       // 81: only the front of the blow, so one hears fifteen walls and not a haze
    St sky(n); for (const char* q : {"kick", "impact", "iron"}) add(sky, p.bus(q), 0, .8); for (long i = 0; i < p.at(80); i++) sky.l[i] = sky.r[i] = 0; cut(sky, p.at(86)); St o = skyOf(sky, 7, 1300, 9); cut(o, p.at(86)); mul(o, p.duck('a')); run(o, Bq::bell(300, .8, -3));
    One z; z.set(200); for (long i = p.at(80); i < p.at(86); i++) { const double x = std::fmod(double(i - p.at(80)) / S16, 16); const float q = float(z(i >= p.at(81) && i < p.at(82) ? .35 : i >= p.at(82) && x >= 14 ? 0 : 1)); o.l[i] *= q; o.r[i] *= q; } add(p.bus("sky"), o, 0, db(-9));      // the walls of 81 stand alone; from 82 on the sky is shut an eighth before every bar
    St ro = rolled(known, 1.3, 7), rg(n); for (long i = p.at(82); i < p.at(86); i++) { rg.l[i] = ro.l[i]; rg.r[i] = ro.r[i]; } add(p.bus("roll"), rg, 0, db(-9));
    const double dip = db(-7); for (long i = p.at(80); i < p.at(80, 12); i++) { const double u = double(i - p.at(80)) / S16; const float q = float(mix(1, dip, smooth(.8, 3, u)) + (1 - dip) * smooth(3, 11, u)); for (const char* x : {"beast", "giant", "limbs"}) { p.bus(x).l[i] *= q; p.bus(x).r[i] *= q; } } }      // 80.0-80.3: a blow, then it climbs back from below
  // ---- from the bridge on the light of every kick needs three beats up into the cloud, so there are always three on their way and it never stops climbing: they lift the iron's own echo, overtone after overtone, out of the sky
  { St d(n); add(d, p.bus("bar"), 0); add(d, p.bus("crack"), 0, .5); St w = skyOf(d, 7, 7000, 10), o(n); const int m = 12 * S16; for (int b = 72; b < 76; b++) for (int q = 0; q < 4; q++) { const long at = p.at(b, q * 4); Svf f[4]; for (int i = 0; i < m && at + i < p.at(76); i++) { const double u = double(i) / m, g = std::pow(std::sin(PI * u), 1.2); if (i % 32 == 0) { const double c = glide(260, 5200, u); const double Q = .8; f[0].set(c, Q); f[1].set(c, Q); f[2].set(c * 1.05, Q); f[3].set(c * 1.05, Q); } for (int c = 0; c < 2; c++) { f[c](w[c][at + i]); f[c + 2](f[c].bp); o[c][at + i] += float(g * f[c + 2].bp * std::pow(1 + 4 * u, .8)); } } }
    cut(o, p.at(76)); add(p.bus("climb"), o, 0, db(-17)); mul(p.bus("climb"), p.duck('g')); }
  for (const char* q : {"bar", "slap", "roofs", "shore", "rails", "howl"}) mul(p.bus(q), p.duck('g')); mul(p.bus("roll"), p.duck('g')); mul(p.bus("rain"), p.duck('a')); mul(p.bus("sky"), p.duck('a')); mul(p.bus("hats"), p.duck('v'));

  for (int b : {68, 69}) p.later(b, 0, b, 8, 8, -5, 2600, "bar riff");      // 68-70: and as a dark echo, two beats late, left and right exchanged

  // ---- a stroke in the dark room is all one hears for an eighth: what goes on outside steps back
  { V dim(n, 1.f); for (auto& q : BOLT) for (long i = 0; i < 4 * S16; i++) { const double u = double(i) / S16; dim[p.at(int(q[0]), q[1]) + i] = float(1 - .5 * smooth(0, .1, u) * (1 - smooth(2, 4, u))); } for (const char* q : {"roll", "sky", "riff", "bar", "later", "tiny", "shore", "slap", "hats", "rain"}) mul(p.bus(q), dim); }

  for (const char* q : {"front", "ground", "pulse"}) { St& x = p.bus(q); for (long i = p.at(79, 13.5); i < p.at(80); i++) { const float g = float(1 - smooth(p.at(79, 13.5), p.at(79, 14), i)); x.l[i] *= g; x.r[i] *= g; } }      // the last sound before 80.0 is taken away, it doesn't click

  // ================================================================ emptiness
  static const char* ALL = "kick sub smash roll sky rain climb riff bar sing slap hats crack tiny room shore rails round roofs howl beast giant walls canyon snare hall debris stroke impact limbs front ground pulse sheet iron ghosts";
  for (auto [b, s, l] : std::vector<std::tuple<int, double, double>>{{64, 15, 1}, {65, 14, 2}, {67, 14, 2}, {69, 14, 2}, {73, 14, 2}, {79, 14, 2}, {80, 15, 1}, {85, 14, 2}}) p.hole(b, s, l, ALL);
  for (auto [b, s, l] : std::vector<std::tuple<int, double, double>>{{86, 3.9, 4.1}, {86, 11.9, 4.1}, {87, 1.95, 2.05}}) p.hole(b, s, l, "kick sub smash");      // 86: cut is cut, nothing of a picture hangs over into the next
}
