// Bars 24-32, the climb: one long sentence that is answered on 32.0, and its whole melody is a semitone, F to G flat.
//   24.0-28.0  six weights. Something as large as a house is dropped; the hall opens around it like a chest that draws breath, and before it is full its door shuts. Each hall hangs in a drop of water of the hall before, so each is smaller
//   between    24-26 two voices of iron that swell and cancel each other; 26.0, 26.2, 27.0 each weight brings one voice more, until they are a chord
//   28.0-30.5  twenty doors fall shut one after the other, from ninety metres away to in front of our face, and behind each there is less room. The ground is taken away, so that 32.0 can give it back
//   under it   the beast's cords: one pulse a beat at 24.0, eight at 28.0, from 29.0 on they are a tone, and the mouth opens
//   30.5       everything stops: its echo in the real hall, and a roar backwards that is drawn into 31.0. Nothing. 31.1 what falls for three beats
// The picture lands on every weight (event `strike`) and on every door (event `snare`).
#include "beast.h"

namespace {
long smp(double s) { return std::lround(s * S16); }                    // positions here are sixteenths since 24.0
struct Fall { double at, next, size; const char* ground; double LUFS; };   // landing, the next one, how large its hall gets, the note it lands on, loudness
const Fall FALLS[] = {{0, 16, 1.7, "F1", -14.5}, {16, 32, 1.35, "F1", -14.2}, {32, 40, 1., "Gb1", -13.5}, {40, 48, .75, "Gb1", -13}, {48, 56, .5, "F1", -12.5}, {56, 64, .33, "F1", -12}};
std::vector<double> doors() { std::vector<double> h; for (int i = 0; i < 4; i++) h.push_back(64 + 4 * i); for (int i = 0; i < 8; i++) h.push_back(80 + 2 * i); for (int i = 0; i < 8; i++) h.push_back(96 + i); return h; }
const double SHUT = .28;                                               // every hall is shut so many sixteenths before the next weight lands: it falls out of nothing
void shut(St& x, double end, double ms = 4) { const long e = smp(end), f = long(ms * 48); for (long i = std::max(0l, e - f); i < x.n(); i++) { const float g = i < e ? float(e - i) / f : 0; x.l[i] *= g; x.r[i] *= g; } }

St weight(int k) {                                                     // one weight in its hall. The hall does not die away, it opens: every wave in it sinks while it grows
  const Fall& f = FALLS[k]; const double len = f.next - f.at, T = len * S; const int n = int(smp(len)); St x(n);
  add(x, slam(1.7, 240 + k, .45), 0, .8); add(x, stone(2.8 - .16 * k, .6, 250 + k, 700, 4000, .03), 0, 1); { St d = drops(.9, 2400, .5, 9, 2.5, .22, 260 + k); run(d, Bq::lp(3000, .6)); add(x, norm(d), 240, .5); }
  St h = norm(room(x, [=](double t) { return .05 + f.size * std::pow(clamp(t / (.75 * T), 0, 1), .8); }, 3.6, [=](double t) { return glide(4500, 650, clamp(t / (.8 * T), 0, 1)); }, 270 + k));
  { Env e(8, 70); e.z = .1; for (int i = 0; i < n; i++) { const double q = std::sqrt(e(.5 * (h.l[i] * h.l[i] + h.r[i] * h.r[i]))) + 1e-3; const float g = float(std::pow(q / .3, -.5)); h.l[i] *= g; h.r[i] *= g; } }
  St z(n); add(z, norm(x), 0, .75); add(z, norm(h), 0, .6); run(z, Bq::hp(70, .7)); shut(z, len - SHUT); return loud(z, f.LUFS); }
St rush(double len, uint64_t seed) {                                   // the next weight on its way down: the air it pushes before it, ever lower, ever louder
  const int n = int(smp(len)); St y(n); for (int c = 0; c < 2; c++) { Rng r(seed + c); Svf a, b; for (int i = 0; i < n; i++) { const double u = double(i) / n; if (i % 16 == 0) { a.set(glide(1100, 150, std::pow(u, .8)), 1.6); b.set(glide(420, 70, u), 2.2); } const double w = r.b(); a(w); b(w); y[c][i] = float(std::tanh(2.5 * (a.bp * a.k * .7 + b.bp * b.k) * std::pow(u, 2.2))); } }
  shut(y, len - SHUT); return norm(y); }
St door(int k, double len) {                                           // one of twenty doors: far, dull and in a large hall; near, hard and in a coffin
  const double u = k / 19.; const int n = int(smp(len)); St x(n); add(x, slam(.9, 500 + k, mix(.25, .75, u)), 0, .8); add(x, stone(mix(2.8, 1.7, u), mix(.4, .85, u), 520 + k, 700, 4000, .03), 0, 1); Low l = lows(std::min(n, int(.3 * SR)), {{0, .8, hz("F1")}}, [](double) { return hz("F1"); }, [](double) { return 0.; }); add(x, St(l.kick), 0, .8);
  St h = room(x, [=](double) { return mix(1.5, .05, std::pow(u, .7)); }, glide(4, .3, u), [=](double) { return glide(1100, 4500, u); }, 540 + k); run(x, Bq::lp(glide(800, 8000, u), .6)); St y(n); add(y, norm(x), 0, mix(.6, 1, u)); add(y, norm(h), 0, mix(.9, .3, u)); fadeEnd(y, 3); return norm(y); }

// ---- the cords, one pulse after the other: a pulse on every landing, and in between ever more of them, until they are F1
St cordsAlone() {                                                      // 24.0 to 29.0
  static const double X[] = {0, 16, 32, 48, 64, 80}; const double Y[] = {.25, .5, .75, 1.3, 2.2, hz("F1") * S}; auto rate = [&](double s) { int i = 0; while (i < 4 && s >= X[i + 1]) i++; return glide(Y[i], Y[i + 1], clamp((s - X[i]) / 16, 0, 1)); };   // pulses a sixteenth
  std::vector<double> at; for (auto& f : FALLS) at.push_back(f.at); for (int s : {64, 68, 72, 76, 80}) at.push_back(s); Cords o; o.uni = .5; o.size = .2; o.drop = .25; o.chest = 1.5; o.low = .1;
  for (size_t j = 0; j + 1 < at.size(); j++) { const double d = 1 / 64.; double sum = 0; for (double s = at[j]; s < at[j + 1]; s += d) sum += rate(s) * d; const double N = std::max(1., std::round(sum)); double c = 0; int i = 0; for (double s = at[j]; s < at[j + 1] && i < N; s += d) { if (c >= i - 1e-9) { o.times.push_back(s * S); i++; } c += rate(s) * d * N / sum; } }
  auto env = [&](double t) { const int i = std::max(0, int(std::upper_bound(o.times.begin(), o.times.end(), t + 1e-6) - o.times.begin()) - 1); const double u = t - o.times[i], gap = i + 1 < int(o.times.size()) ? o.times[i + 1] - o.times[i] : .03; return u <= 0 ? 0. : mix(.35, .75, t / (80 * S)) * (1 - std::exp(-u / .0004)) * std::exp(-u / std::min(.16, gap * 2.2)); };
  St y = norm(throat(smp(80), [](double) { return 10.; }, [](double) { return hz("F1"); }, env, [](double t) { return blend(vowel('u', .2), vowel('O', .2), clamp(t / (80 * S), 0, 1)); }, o, 2404)); for (int i = 0; i < y.n(); i++) { const float g = float(db(-13 + 9 * std::pow(double(i) / y.n(), 1.2))); y.l[i] *= g; y.r[i] *= g; } fadeEnd(y, 2); return y; }
St cordsTone(double from, double up, uint64_t seed) {                  // 29.0 to 30.5: from F1 to G flat, while the mouth opens. up: a second throat a semitone above, from 29.2 on; they grind
  auto tone = [=](double t) { return up * hz("F1") * std::pow(16 / 15., smooth(0, 1, (t / S + from - 80) / 24)); }; Cords o; o.size = .2; o.chest = up > 1 ? .6 : 1; const double T = (104 - from) * S;
  St y = throat(smp(104 - from), tone, tone, [=](double t) { return up > 1 ? std::pow(t / T, 1.6) : mix(.45, 1, std::pow(t / T, 1.3)); }, [=](double t) { const double u = clamp((t / S + from - 80) / 24, 0, 1); return u < .5 ? blend(vowel('O', .2), vowel('a', .2), u * 2) : blend(vowel('a', .2), vowel('A', .2), u * 2 - 1); }, o, seed); fadeEnd(y, 2); return y; }

// ---- 24.0-26.0, light + light = darkness: a note of iron under a bow, and the same note a hair beside it, one at each ear. Where they meet they are twice as loud, and then they cancel to nothing: loud on 24.1, 24.3, 25.1, 25.3, nothing on every other beat
St lanes() {
  const int n = int(smp(32)); St a = bowed({{hz("F3"), 1}, {hz("C4"), .5}}, 32 * S, [](double t) { return smooth(0, 2 * S, t) * mix(.8, 1.2, t / (32 * S)); }, 2600), y(n); const int N = pow2(n + SR / 4); auto& F = Fft::of(N);
  for (int c = 0; c < 2; c++) {                                        // the second voice is the first one, turned: every partial of it stands the same few hertz higher
    std::vector<cd> z(N); for (int i = 0; i < n; i++) z[i] = a[c][i]; F(z); for (int k = 1; k < N; k++) z[k] *= k < N / 2 ? 2. : 0.; F(z, true);
    for (int i = 0; i < n; i++) { const double s = double(i) / S16, near = smooth(0, 12, s), v = std::real(z[i] * std::polar(1., PI + TAU * s / 8)); y[c][i] += float(a[c][i]); (c ? y.l : y.r)[i] += float(near * v); } }
  return norm(y); }
// ---- 26.0-28.0, three panes: each of the three weights brings one voice more, red, green, blue, low, middle, high. On 27.2 the low one has sunk with the ground, and they are F, C, G flat: the chord the piece ends on
struct Pane { double at; const char* note; double pan, dB; };
const Pane PANES[] = {{32, "Gb2", .5, 0}, {40, "C4", 0, 0}, {48, "Gb4", -.5, 0}};
St pane(int k) {
  const Pane& q = PANES[k]; const double len = 64 - q.at; const int n = int(smp(len)); St y = bowed({{hz(q.note), 1}, {hz(q.note) * 2, k ? .3 : .7}}, len * S, [=](double t) { return (1 - std::exp(-t / .05)) * (.7 + .5 * std::exp(-t / .25) + .5 * std::pow(t / (len * S), 2)); }, 2610 + k);
  if (!k) y = warp(y, [](double t) { const double a = 20.5 * S, g = 3 * S; double x = clamp((t - a) / g, 0, 1); return t - (1 - 15 / 16.) * (g * (x * x * x - .5 * x * x * x * x) + std::max(0., t - a - g)); });      // G flat sinks into F, as the ground does
  y.l.resize(n); y.r.resize(n); shut(y, len - SHUT); return norm(y); }
}

void sec_24(Part& p) {
  const int n = p.n(); const std::vector<double> D = doors(); p.level(24, 0, 0); p.level(28, 0, 1.5); p.level(30, 0, 2.5); p.level(31, 0, 0);
  for (int k = 0; k < 6; k++) { const Fall& f = FALLS[k]; p.put("worlds", 24, f.at, 0, [=] { return weight(k); }); p.kick(24, f.at, .85 + .02 * k, hz(f.ground)); p.event("strike", 24, f.at, .7 + .05 * k, hz(f.ground) * 4, f.next - f.at); const double in = k < 5 ? (f.next - f.at) / 4 : 2; p.put("rush", 24, f.next - in, -13 + k * .5, [=] { return rush(in, 280 + k); }); }
  p.kick(28, 0, 1, hz("F1")); ground(p, 24, "0+15.6F1:.8 16+15.6F1>Gb1:.8 32+7.6Gb1:.85 40+7.6Gb1:.85 48+7.6Gb1>F1:.9 56+7.6F1:.9 64+16F1:.75 80+16F1:.6");
  for (size_t k = 0; k < D.size(); k++) { static const int AKSAK[] = {0, 2, 4, 6, 9, 11, 13}; bool strong = k < 12; for (int a : AKSAK) strong = strong || std::fmod(D[k], 16) == a; const double len = (k + 1 < D.size() ? D[k + 1] : 104) - D[k], u = k / 19.;
    p.event("snare", 24, D[k], .55 + .45 * u, 174.6, std::min(len, 2.)); p.put("doors", 24, D[k], -1.5 - 5 * (1 - u) - (strong ? 0 : 3), [=] { return door(int(k), len); }, (k & 1 ? .3 : -.3) * (1 - u)); }
  p.put("cords", 24, 0, 0, cordsAlone); p.put("cords", 24, 80, -3, [] { return cordsTone(80, 1, 2480); }); p.put("cords", 24, 88, -5, [] { return cordsTone(88, 16 / 15., 2488); });
  // it is awake: twice it roars behind the walls, nearer the second time. And iron under a bow, a tritone, that grows until everything stops
  for (int k : {0, 1}) p.put("far", 24, k ? 41 : 20, k ? -9 : -11, [=] { Syl y; y.len = k ? 5 : 7; y.f = hz(k ? "Gb2" : "F2"); y.rate = .5; y.v0 = 'O'; y.v1 = 'a'; y.p = .5; const double end = k ? 6.7 : 11.7; St g = roar(y, 90 + k, {}, .8, .3), h = wet(g, hall("drop_far", 4, 3), 90, int(smp(end))); for (int i = 0; i < 2; i++) run(h, Lr4(k ? 900 : 420, false)); shut(h, end, 20); return norm(h); });
  p.put("bow", 26, 0, -17, [] { return bowed({{hz("Gb3"), 1}, {hz("C4"), .8}, {hz("E4"), .35}}, 72 * S, [](double t) { const double u = t / (72 * S); return std::pow(u, 1.6) * (.6 + .4 * std::sin(PI * std::fmod(t / (8 * S), 1.))); }, 260); });
  p.put("lanes", 24, 0, 0, [] { return loud(lanes(), -25); }); for (int k = 0; k < 3; k++) p.put("panes", 24, PANES[k].at, PANES[k].dB, [=] { return loud(pane(k), -24); }, PANES[k].pan);
  p.play();

  // ---- whatever sounds between the landings bows before them; from 28.0 on the ground goes
  { V g(n, 1.f); const V one = g; for (auto& f : FALLS) dip(g, f.at * S, .33, .070, .110, .045); for (double d : D) dip(g, d * S, d < 80 ? .41 : d < 96 ? .58 : .75, .070, .110, .045); treat(p, "cords", "beast", {Bq::bell(240, .75, -5), Bq::bell(540, .9, -2), Bq::shelf(3500, -2, true)}, 0, false, g, one); for (const char* q : {"bow", "far", "lanes", "panes"}) mul(p.bus(q), g); }
  const long stop = smp(104), cut = smp(112);
  for (const char* q : {"sub", "kick", "doors", "beast", "bow"}) for (int c = 0; c < 2; c++) { V& x = p.bus(q)[c]; Svf a, b; for (long i = smp(64); i < stop; i++) { if (i % 32 == 0) { const double h = glide(24, 130, std::pow(double(i - smp(64)) / smp(40), 1.5)); a.set(h, .54); b.set(h, 1.31); } a(x[i]); b(a.hp); x[i] = float(b.hp); } }
  // ---- 30.5: how large the hall really is, and what is coming, backwards
  { St src(n); for (const char* q : {"doors", "beast", "bow"}) add(src, p.bus(q), 0); const long a = smp(88); St t(stop - a); for (long i = 0; i < t.n(); i++) { t.l[i] = src.l[a + i]; t.r[i] = src.r[a + i]; } St w = wet(t, hall("drop_far", 6.5, 4), 120, int(cut - a)); run(w, Bq::lp(1900, .6)); w = loud(w, -21, stop - a, cut - a); for (long i = 0; i < stop - a; i++) w.l[i] = w.r[i] = 0; add(p.bus("echo"), w, a); }
  { Syl y; y.len = 8; y.f = hz("F2"); y.rate = .5; y.in = y.rise = true; y.v0 = 'u'; y.v1 = 'O'; St r = roar(y, 3105, {}, .6); run(r, Bq::hp(90, .7)); run(r, Bq::lp(1500, .6)); r.l.resize(cut - stop); r.r.resize(cut - stop); add(p.bus("drawn"), loud(r, -19), stop); }
  for (const char* q : {"worlds", "rush", "doors", "beast", "bow", "far", "kick", "sub"}) { St& s = p.bus(q); for (long i = stop; i < n; i++) s.l[i] = s.r[i] = 0; for (long i = 0; i < 96; i++) { s.l[stop - 1 - i] *= float(i / 96.); s.r[stop - 1 - i] *= float(i / 96.); } }

  // ---- 31.1: the lamp lets go and falls for three beats, its image comes up to meet it. A thin breath of air for each: one sinks, one climbs, as far apart as the two lights are; 67 ms before they touch there is nothing
  { const long a = smp(118), e = smp(128) - 3216; St x(e - a); Rng r1(5), r2(6); Svf f[4]; const double T = 12 * S; for (long i = 0; i < x.n(); i++) { const double t = 2 * S + double(i) / SR, u = t / T, h = 1 - u * u; if (i % 16 == 0) { const double c = hz("Gb5"); for (int k = 0; k < 2; k++) { f[k].set(c * std::pow(2., 2.3 * h), 14); f[k + 2].set(c * std::pow(2., -1.7 * h), 11); } }
      const double p1 = r1.b(), p2 = r2.b(), g = std::pow(u, 1.6) * smooth(0, .15, double(i) / x.n()); f[0](p1); f[1](p1); f[2](p2); f[3](p2); x.l[i] = float(g * (f[0].bp + .5 * f[2].bp)); x.r[i] = float(g * (.5 * f[1].bp + f[3].bp)); }
    fadeEnd(x, 1.5); add(p.bus("air"), loud(x, -41), a); }
  p.call(31, 4); p.zero(31, 0, 31, 4); p.zero(32, -3216. / S16, 32, 0); }
