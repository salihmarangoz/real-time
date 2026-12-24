// Bars 104-120: time runs as it does. Light needs three beats to the Moon, and that is the law of the end: whatever the Earth plays is heard once more up there, 1.28 seconds late, small, dark and wide. Nothing stops meanwhile: one pulse a beat goes on, and one can count
// 104.0 the last chord of the countdown rings on | 105.1 a blow on G flat, the size of a hand: the light sets out | 106.0 the Moon has it; the chord opens again up there, from 107 on it gathers
// The canon, three times the theme M, three beats each, and three beats of Moon after each: 108.0 as the drop says it, out in the storm, dry | 109.2 as pillars, in the real hall | 111.0 all six notes, 1, 2, 4 strokes to the beat, while the hall closes around them like a fist
// 112.2 one low tone where the drop lands: G flat, the note on which the theme has stopped, one before its F. It stays as the ground, softer and softer
// 115.1 REAL, the blow of 105.1 grown up. One, two, three, and where five times a small echo came | 116.0 TIME: the F the canon owes, the last chord, everything at once. One voice still hangs on G flat; it comes home on 117.0. Nothing from 119.0 on
#include "beast.h"

namespace {
constexpr double WAY = 12;                                            // sixteenths to the Moon

// Lightning next to us. The channel is crooked down to half a metre and has branches; every piece of it sends one short N-shaped wave, and they arrive in the order of their distance, told four times too fast: the near ones tear, the far ones roll.
// A flash is several strokes down the same channel (when, in seconds, and how strong); each of them flickers after 41 and 79 ms, as in the picture
St bolt(double seconds, uint64_t seed, const std::vector<std::pair<double, double>>& strokes) {
  const int n = int(seconds * SR); St y(n); Rng r(seed); struct Piece { double t, a, T, pan, fc; }; std::vector<Piece> q; double t0 = 1e9; const double near = 10;
  for (int b = 0; b < 6; b++) { double h = b ? r.in(90, 630) : 0, x = near + (b ? r.b() * h * .3 : 0), z = b ? r.b() * h * .3 : 0, dx = 0, dz = 0; const double top = b ? h + r.in(90, 270) : 900, lean = b ? .2 * r.b() : 0;
    while (h < top) { const double L = r.in(.3, 1.5); dx = .6 * dx + .55 * r.b() + lean; dz = .6 * dz + .55 * r.b(); const double dh = std::sqrt(std::max(.08, 1 - dx * dx - dz * dz)); x += L * dx; z += L * dz; h += L * dh * .8; const double R = std::sqrt(x * x + z * z + h * h), c = std::abs(x * dx + z * dz + h * dh) / R / std::sqrt(dx * dx + dz * dz + dh * dh);
      q.push_back({R / 343 / 4, (b ? .5 : 1) * L * (1 - .85 * c) * near / R * std::exp(4 * (r.u() - 1)), r.in(.00008, .0008) * (1 + R / 200), clamp(z / R * 1.6, -1, 1), 14000 / (1 + R / 120)}); t0 = std::min(t0, q.back().t); } }
  for (auto [at0, v] : strokes) for (auto [late, g] : {std::pair{0., 1.}, {.041, .5}, {.079, .35}}) for (auto& e : q) { One lp[2]; for (auto& f : lp) f.set(e.fc); const double at = (e.t - t0 + at0 + late) * SR; const long a = long(std::ceil(at)), b = std::min<long>(n, a + long((e.T + .0006) * SR) + 2);
    for (long i = a; i < b; i++) { const double u = (i - at) / (e.T * SR), w = lp[1](lp[0](u < 1 ? 1 - 2 * u : 0)) * e.a * g * v; y.l[i] += float(w * (1 - .7 * e.pan)); y.r[i] += float(w * (1 + .7 * e.pan)); } }
  run(y, Bq::hp(60, .7)); y = norm(y); Env e(1, 60); for (int i = 0; i < n; i++) { const float g = float(std::pow((std::sqrt(e(.5 * (y.l[i] * y.l[i] + y.r[i] * y.r[i]))) + 2e-3) / .3, -.5)); y.l[i] *= g; y.r[i] *= g; } y = norm(y); for (int c = 0; c < 2; c++) at8(y[c], [](double v) { return std::tanh(3 * v); });
  St d = openAir(y); add(y, d, 0, .6); return norm(y); }

// ---- men. A mouth is five formants; ROUND is an o, the only one they need
struct Lips { double f[5], b[5], a[5]; };
const Lips ROUND = {{520, 880, 2350, 3300, 4400}, {90, 110, 190, 260, 350}, {0, -5, -16, -20, -28}};
struct Men { double T; std::function<double(double, int)> pitch; Fn loud; double size = .92, hoarse = .8, bright = 3; int count = 24; uint64_t seed = 1; Lips mouth = ROUND; };   // seconds; Hz at a time for man no. i; 0..1
V man(const Men& m, int no) {
  const int n = int(m.T * SR); V x(n), br(n); Rng r(m.seed * 100 + no); const double cents = r.in(-22, 22), late = no ? r.in(0, .010) : 0, vib = r.in(5, 5.4), size = m.size * (1 + r.in(-.05, .06)); double t = late, z = 0; bool odd = false;
  while (t < m.T) { z = .8 * z + .6 * r.g(); const double c = cents - 260 * std::exp(-t / .03) + 25 * std::sin(TAU * vib * t) * smooth(.2, .5, t), f = m.pitch(t - late, no) * std::pow(2., c / 1200) * (1 + m.hoarse * .010 * z), e = m.loud(t - late), g = e * (odd ? 1 - .35 * m.hoarse : 1) * (1 + .06 * r.g()), at = (t + (odd ? .04 * m.hoarse / f : 0)) * SR; const Lips& v = m.mouth;
    if (g > 1e-3) for (int i = 0; i < 5; i++) ring(x.data(), n, at, {v.f[i] * size * (1 + .01 * r.b()), 1 / (PI * v.b[i] * (.6 + .6 * size)), db(v.a[i] + (i > 1 ? m.bright : 0) - (i ? 9 * (1 - e) : 0)), 0, i > 1 ? 1e-4 : 3e-4}, g);
    for (long j = std::max(0l, long(at)); j < std::min<long>(n, long(at + SR / f)); j++) br[j] += float(r.b() * .5 * m.hoarse * g * db(.5 * v.a[1]) * (.3 + .7 * std::exp(-(j - at) / (.0016 * SR)))); t += 1 / f; odd = !odd; }
  Svf p[3]; p[0].set(1200 * size, 2); p[1].set(2700 * size, 2); p[2].set(4300, 1); for (int i = 0; i < n; i++) { for (auto& q : p) q(br[i]); x[i] += float(.8 * p[0].bp + .7 * p[1].bp + .3 * p[2].bp); }
  return norm(x); }
St chorus(const Men& m) { std::vector<V> v(m.count); par(m.count, [&](int i) { v[i] = man(m, i); }); St y(int(m.T * SR)); Rng r(m.seed + 5); for (int i = 0; i < m.count; i++) add(y, St(v[i]), i ? long(r.u() * .006 * SR) : 0, 1 / std::sqrt(double(m.count)), i ? r.in(-.9, .9) : 0); run(y, Bq::hp(60, .7)); for (int c = 0; c < 2; c++) at8(y[c], [](double a) { return std::tanh(1.4 * a); }); run(y, Bq::hp(60, .7)); return norm(y); }   // pulses from a throat all point the same way: without the high-passes they are a direct voltage, and every cut a click

// The iron gate, thrown-up water and a crack, in a room that is thrown open: the frame of 32.0
St wall(int m, uint64_t seed) { St hit(m); add(hit, norm(strike(gate(), 2.2, seed, 1)), 0, .9); add(hit, norm(drops(1.4, 4000, .5, 9, 2.5, .35, seed + 1)), 0, 1.1); add(hit, St(snare(1, seed + 2)), 0, .7);
  St rm = norm(room(hit, [](double t) { return .05 + 1.5 * std::pow(clamp(t / 1.7, 0, 1), .8); }, 2.6, [](double t) { return glide(9000, 900, clamp(t / 2, 0, 1)); }, 9)), o(m); add(o, hit, 0, .6); add(o, rm, 0, .55); run(o, Bq::hp(130, .7));
  { Env e(8, 60); e.z = .1; for (int i = 0; i < m; i++) { const double q = std::sqrt(e(.5 * (o.l[i] * o.l[i] + o.r[i] * o.r[i]))) + 1e-3; const float g = float(std::pow(q / .3, -.75)); o.l[i] *= g; o.r[i] *= g; } }
  for (int c = 0; c < 2; c++) at8(o[c], [](double v) { return std::tanh(1.6 * v); }); fadeEnd(o, 2); return norm(o); }

// ================================================================ the canon, in a part of its own, because the Moon has to hear all of it. Bars 112 to 116 of the first track, to the sample; here it begins on 108.0
void canon(Part& p) {
  p.level(112, 0, 4.4); p.level(115, 0, 6.5);
  auto trim = [&](int bar, double s, double len, std::vector<std::pair<const char*, double>> g) { for (auto [bus, dB] : g) p.fade(bus, bar, s, s + len, dB, dB); };   // the balance of one phrase
  // ---- the theme as the drop says it, dry: there are no walls. The sky has its rhythm too: the first flash is three strokes, one for each of the first three words, and while nobody speaks one hears it roll away. (No rain: its thousand clicks sound like clipping and take the weight off)
  p.drums(112, "9.7...7....9", ""); p.snare(112, 8, 1, 0);
  p.say(112, "0+1gaO9! 1+1duo7! 2+3gaA9 6+2gaO9 9+2duo7! 11+1gaA9", false, [](double s) { return hz(s < 6 ? "F2" : s < 9 ? "C3" : "Db3"); });
  p.strikeIron(112, 0, 4, {"F3", "C4", "F4"}, .9); p.strikeIron(112, 6, 3, {"C3", "C4"}, .7); p.strikeIron(112, 9, 3, {"Db3", "Db4"}, .8);
  for (auto [s, v] : std::vector<std::pair<double, double>>{{0, 1}, {1, .55}, {2, .9}, {6, .7}, {8, .5}, {11, .9}}) p.event("strike", 112, s, v, hz("F2"), 2);
  p.put("thunder", 112, 0, -1, [] { return bolt(12 * S, 5, {{0, 1}, {S, .55}, {2 * S, .9}}); }); p.put("thunder", 112, 6, -4, [] { return bolt(5 * S, 3, {{0, 1}, {2 * S, .6}}); }); p.put("thunder", 112, 11, -2, [] { return bolt(1 * S, 4, {{0, 1}}); });
  trim(112, 0, 12, {{"growl", 5}, {"kick", 1.5}, {"sub", 1.5}, {"snare", -3}, {"iron", -2}});

  // ---- the frame of 32.0 again: the wall, the hole, two blows. The hall is the real one now, the only one, and nobody shuts it
  p.kick(113, 8, 1, hz("F1")); p.kick(113, 14, .78, hz("C2")); p.snare(114, 0, 1, 0);
  { Syl y; y.s = 8; y.len = 4; y.f = hz("F2"); y.v0 = 'a'; y.v1 = 'O'; y.p = .04; p.say(113, y); } p.say(113, "14+2gaO9 16+4gaO9|", false, [](double s) { return hz(s < 16 ? "C3" : "Db3"); });
  p.strikeIron(113, 14, 2, {"C3", "C4"}, .7); p.strikeIron(113, 16, 4, {"Db3", "Db4"}, .8);
  p.put("impact", 113, 8, -8, [] { return wall(4 * S16, 1); }); p.event("strike", 113, 8, 1, hz("F2"), 4);
  trim(113, 8, 12, {{"growl", 3}, {"kick", 2}, {"sub", 2}, {"snare", -3}});

  // ---- the whole theme in three beats: the beast, the iron and twenty men on the same notes, every note in a smaller room
  { static const double at[] = {0, 4, 6, 8, 9, 10, 11}; static const char* no[] = {"F1", "C2", "Db2", "A1", "Bb1", "Gb1", "Gb1"}; for (int k = 0; k < 7; k++) p.kick(115, at[k], 1, hz(no[k])); }
  p.say(115, "0+3.5gaO9h 4+1.8gaA9p 6+1.8gOa9k 8+1gaA9c 9+1gaA9 10+1gaA9 11+1gOA9", false, [](double s) { return hz(s < 4 ? "F2" : s < 6 ? "C3" : s < 8 ? "Db3" : s < 9 ? "A2" : s < 10 ? "Bb2" : "Gb2"); });
  p.strikeIron(115, 0, 4, {"F3", "C4", "F4"}); p.strikeIron(115, 4, 2, {"C3", "C4"}); p.strikeIron(115, 6, 2, {"Db3", "Db4"}); p.strikeIron(115, 8, 1, {"A3", "A4"}); p.strikeIron(115, 9, 1, {"Bb3", "Bb4"}); p.strikeIron(115, 10, 2, {"Gb3", "Gb4"});
  for (auto [s, v] : std::vector<std::pair<int, double>>{{4, 1}, {8, 1}, {10, .8}, {11, 1}}) { p.put("snare", 115, s, -1.5, [=] { V y = snare(v, 1150 + s); run(y, Bq::hp(420, .8)); return St(y); }); p.event("snare", 115, s, v, 174.6, 1); }   // its body is an F and would cover the tune
  p.put("impact", 115, 0, -6, [] { return wall(3 * S16, 5); }); p.put("thunder", 115, 0, -5, [] { return bolt(12 * S, 6, {{0, 1}, {4 * S, .7}, {8 * S, .7}, {10 * S, .8}}); }); p.event("strike", 115, 0, 1, hz("F2"), 4);
  p.put("choir", 115, 0, -3.5, [] { static const double at[] = {0, 4, 6, 8, 9, 10, 11, 99}; static const char* no[] = {"F2", "C3", "Db3", "A2", "Bb2", "Gb3", "Gb3"}; auto k = [](double t) { int i = 0; while (t / S >= at[i + 1]) i++; return i; };
    Men m; m.T = 12 * S; m.seed = 115; m.count = 20; m.bright = 5; m.size = .8; m.pitch = [=](double t, int) { const int i = k(std::max(t, 0.)); return i ? glide(hz(no[i - 1]), hz(no[i]), smooth(0, .22, t / S - at[i])) : hz(no[i]); };
    m.loud = [=](double t) { t = std::max(t, 0.); const int i = k(t); const double left = at[i + 1] - t / S; return (.62 + .38 * std::exp(-(t / S - at[i]) / .5)) * (i < 3 ? smooth(.05, .45, left) : smooth(0, .12, left) * .3 + .7); }; return chorus(m); });
  for (auto [s, l, note] : std::vector<std::tuple<int, int, const char*>>{{0, 4, "F2"}, {4, 2, "C3"}, {6, 2, "Db3"}, {8, 1, "A2"}, {9, 1, "Bb2"}, {10, 2, "Gb3"}}) p.event("choir", 115, s, 1, hz(note), l);
  p.narrow(115, 8, 115, 12, .1, 4. * S16); trim(115, 0, 12, {{"growl", 3.5}, {"kick", -1.5}, {"sub", 1.5}, {"snare", -4}, {"iron", -2}, {"rooms", -1}});
  p.play();

  // the hall of the pillars, as it is
  { const int m = 12 * S16; St d(m); const long a = p.at(113, 8); for (const char* q : {"growl", "iron", "snare", "impact"}) add(d, p.bus(q), -a, q[0] == 's' ? 1 : .7); St w = wet(d, hall("drop_close", 6.5, 3), 170, m); run(w, Bq::shelf(1200, -5, true)); run(w, Bq::bell(520, .7, -5)); run(w, Bq::bell(230, .9, -3)); fadeEnd(w, 2); add(p.bus("space"), norm(w), a, db(4)); }
  // the hall of the last phrase closes: whatever sounds in it is pressed together, higher and higher, until it is a point
  { const int m = 12 * S16; St d(m); const long a = p.at(115, 0); for (const char* q : {"growl", "iron", "snare", "impact", "choir"}) add(d, p.bus(q), -a, q[0] == 's' ? 1 : .6);
    St w = room(d, [](double t) { return 1.4 * std::pow(.1, std::pow(clamp(t / (12 * S), 0, 1), 1.2)); }, 3, [](double t) { return glide(3000, 9000, clamp(t / (12 * S), 0, 1)); }, 115); fadeEnd(w, 2); add(p.bus("space"), norm(w), a, db(-2)); }
  // each phrase ends on the grid, dead. The lows stop 20 ms earlier, or the master's high-pass would still swing on the cut
  for (auto [b, s] : std::vector<std::pair<int, double>>{{112, 12}, {114, 4}, {115, 12}}) { p.hole(b, s - .32, 3, "kick sub", 12); p.hole(b, s - 96. / S16, 3, "", 2); } }

// ================================================================ what the Moon hears: the sides exchanged, no edge and no bottom, every blow a small cloud, and around it a space in which nothing stands
St fromMoon(const St& x, double cut) {
  St y(x.n()); add(y.l, x.r, 0); add(y.r, x.l, 0); run(y, Bq::hp(85, .7)); run(y, Lr4(cut, false)); St z = y;
  static const double MS[2][4] = {{3.1, 7.3, 12.7, 19.1}, {4.3, 6.1, 14.9, 17.3}}; for (int c = 0; c < 2; c++) for (double ms : MS[c]) { const int D = int(ms * SR / 1000); V d(z.n()); for (int i = 0; i < z.n(); i++) { const float a = z[c][i], o = -.6f * a + (i >= D ? d[i - D] : 0); d[i] = a + .6f * o; z[c][i] = o; } }   // allpasses: they smear a blow and leave its colour
  St w = deepSpace(z, 6); run(w, Bq::hp(140, .7)); St o(x.n()); add(o, y, 0, .45); add(o, z, 0, .7); add(o, w, 0, .22); return o; }

// The pulse: one soft low stroke, a hand on felt. Its overtones are there for small speakers
St pulse(double f, uint64_t seed) {
  V x(int(.7 * SR)); double ph = 0; for (size_t i = 0; i < x.size(); i++) { const double t = double(i) / SR; ph += TAU * f * (1 + .5 * std::exp(-t / .012)) / SR; x[i] = float((1 - std::exp(-t / .004)) * (std::sin(ph) * std::exp(-t / .13) + .6 * std::sin(2 * ph + .4) * std::exp(-t / .09) + .35 * std::sin(3 * ph + 1) * std::exp(-t / .06) + .2 * std::sin(4 * ph) * std::exp(-t / .045))); }
  at8(x, [](double v) { return std::tanh(1.3 * v); }); V k = knock(1, seed, .05); run(k, Lr4(600, false)); add(x, k, 0, .25); fadeEnd(x, 80); return St(norm(x)); }

// The blow that sends the light: flat on stone and iron, over before it rings. size 1: a hand, more: a door
St blow(const char* note, double size, uint64_t seed) {
  const double f = hz(note), T = .16 + .12 * size; St y(int((T + .25) * SR)); V x(y.n()); double ph = 0; for (int i = 0; i < y.n(); i++) { const double t = double(i) / SR; ph += TAU * f * (1 + 1.1 * std::exp(-t / .011)) / SR; x[i] = float((1 - std::exp(-t / .0008)) * (.8 * std::sin(ph / 2) * std::exp(-t / (.11 * size)) + std::sin(ph) * std::exp(-t / (.08 * size)) + .4 * std::sin(2 * ph + .7) * std::exp(-t / .05))); }
  at8(x, [](double v) { return std::tanh(2 * v); }); add(y, St(x), 0); auto m = slab(); for (auto& k : m) { k.f /= size; k.tau *= size; } add(y, norm(strike(m, .3 * size, seed, .3)), 0, .7); add(y, iron({2 * f, 3 * f, 4 * f}, T, .8, seed), 0, .3); run(y, Bq::lp(2600, .6)); fadeEnd(y, 60); return norm(y); }
}

void sec_104(Part& p) {
  const int n = p.n(); p.level(104, 0, 0);

  // ---- 104.0 what is still in the air: the last chord of the countdown, F C G flat, men and iron, was cut off and rings on in a room without walls. On 106.0 the light opens it once more, and on 106.3.2 one voice climbs from C to D flat
  p.put("glow", 104, 0, 0, [=] { const int m = 63 * S16; const double late = 11; St s(m + int(late * S16)); auto at = [=](double b) { return long((late + b) * S16); };
    auto men = [](std::vector<const char*> q, char v, double len, uint64_t seed) { St x(int(len * S16)); for (size_t k = 0; k < q.size(); k++) add(x, choir({{0, len, q[k], 1, v, v}}, len * S, 10, seed + k, .3), 0, .5); return x; };
    add(s, men({"C3", "F3", "Gb3", "C4", "Gb4"}, 'a', 8, 100), 0); add(s, iron({hz("F2"), hz("C3"), hz("Gb3"), hz("C4")}, 8 * S, 1, 104), 0, .7);
    add(s, men({"C3", "F3", "Gb3", "C4", "Gb4"}, 'O', 8, 150), at(32), .6); add(s, iron({hz("F2"), hz("C3"), hz("Gb3"), hz("C4")}, 8 * S, 1, 106), at(32), .3);
    add(s, men({"F2", "F3", "Gb3", "Db4"}, 'O', 6, 200), at(46), .5); add(s, iron({hz("F2"), hz("Gb3"), hz("Db4")}, 6 * S, 1, 105), at(46), .25);
    St w = deepSpace(s, 9), y(m); add(y, w, -at(0)); width(y, [](int) { return .75; }); y = loud(y, -30, 0, 16 * S16); for (int i = 0; i < 480; i++) { y.l[i] *= float(i / 480.); y.r[i] *= float(i / 480.); } fadeEnd(y, 40); return y; });
  p.event("pad", 104, 0, .3, hz("F2"), 32); p.event("pad", 106, 0, .3, hz("F2"), 14); p.event("pad", 106, 14, .3, hz("Db4"), 18);

  // ---- the Earth: a blow, the canon, one low tone, a blow
  p.put("earth", 105, 4, -11, [] { return blow("Gb2", 1, 105); }); p.event("strike", 105, 4, 1, hz("Gb2"), 2); p.event("answer", 106, 0, .4, hz("Gb2"), 2);
  Part q(112, 116, 0); canon(q); add(p.bus("earth"), q.mix(nullptr, 0, q.n()), p.at(108)); std::copy(q.light.begin(), q.light.end(), p.light.begin() + p.at(108)); for (Event e : q.events) { e.t -= 4. * BAR / SR; p.events.push_back(e); }
  p.put("earth", 112, 8, -17, [] { const double f = hz("Gb2"); const int m = 12 * S16; V x(m); double ph = 0; for (int i = 0; i < m; i++) { const double t = double(i) / SR; ph += TAU * f / SR; x[i] = float((1 - std::exp(-t / .018)) * (.7 * std::sin(ph / 2) * std::exp(-t / .5) + std::sin(ph) * std::exp(-t / .55) + .3 * std::sin(1.5 * ph) * std::exp(-t / .4) + .35 * std::sin(2 * ph) * std::exp(-t / .35))); }
    St y(x), w = wet(y, hall("drop_far", 6.5, 3), 60, m); add(y, norm(w), 0, .5); fadeEnd(y, 30); return norm(y); }); p.event("strike", 112, 8, .6, hz("Gb2"), 8);
  p.put("earth", 115, 4, -5, [] { return blow("Gb2", 1.8, 115); }); p.event("real", 115, 4, 1, hz("Gb2"), 4); p.event("strike", 115, 4, 1, hz("Gb2"), 4);

  // ---- the storm down there, seen from the Moon: a handful of far blows that come closer together. Under them, from 107.1 on, the beast draws breath on G flat, for the F of 108.0
  for (auto [s, v] : std::vector<std::pair<double, double>>{{8, .35}, {16, .45}, {22, .55}, {25, .7}, {27, .85}, {29, 1}}) { p.put("storm", 106, s, -17 + todb(v), [=] { return norm(stone(2.6, .25, uint64_t(1060 + s))); }, s == 16 || s == 25 ? .5 : -.4); p.event("thud", 106, s, v, hz("F2"), 1); }
  { Syl y; y.s = 4; y.len = 10.6; y.f = hz("Gb2"); y.rate = .5; y.c = '-'; y.v0 = 'u'; y.v1 = 'a'; y.vel = .85; y.rise = true; p.say(107, y); } p.fade("growl", 107, 0, 16, -4, -4); p.fade("sub", 107, 0, 16, 0, 0);

  // ---- one pulse a beat, from the moment the light sets out until it arrives. Down here the canon has drums of its own
  for (int k = 5; k < 48; k++) { const int bar = 104 + k / 4, s = k % 4 * 4; const double b = bar * 4 + k % 4; if ((b >= 432 && b < 435) || (b >= 438 && b < 441) || (b >= 444 && b < 447)) continue;
    const double v = b < 432 ? -16 : b < 450 ? -13 : b < 461 ? mix(-15, -23, (b - 450) / 11) : -15; const char* f = b < 429 ? "Gb1" : b < 450 ? "F1" : "Gb1"; p.put("pulse", bar, s, v, [=] { return pulse(hz(f), uint64_t(b)); }); p.event("pulse", bar, s, db(v), hz(f), 2); }

  // ---- the ground from 112.2 on: G flat, iron under a bow
  p.put("ground", 112, 4, 0, [] { St y = bowed({{hz("Gb1"), 1}, {hz("Gb2"), .8}, {hz("Db3"), .35}, {hz("Gb3"), .3}}, 50 * S, [](double t) { return smooth(0, 6 * S, t) * std::exp(-std::max(0., t - 8 * S) / 2.2) * (1 - smooth(46 * S, 50 * S, t)); }, 112); return loud(y, -30, 0, 24 * S16); });

  // ---- 116.0 every layer once: the wall, the iron, the beast, the men and the lowest F, and then only the space goes on
  p.kick(116, 0, 1, hz("F1")); p.put("snare", 116, 0, -5, [] { return St(snare(1, 120)); }); for (const char* e : {"answer", "strike", "snare", "wob"}) p.event(e, 116, 0, 1, hz("F2"), 6); p.event("time", 116, 0, 1, hz("F2"), 12);
  p.put("floor", 116, 0, -8, [] { V x(48 * S16); double ph = 0; for (size_t i = 0; i < x.size(); i++) { const double t = double(i) / SR; ph += TAU * hz("F1") / SR; const double e = (1 - std::exp(-t / .03)) * std::exp(-t / 1.1); x[i] = float(std::tanh(1.8 * std::sin(ph) * e) + e * (.25 * std::sin(2 * ph + 1) + .15 * std::sin(3 * ph + 2))); } fadeEnd(x, 600); return St(x); });
  p.put("last", 116, 0, -8, [] { return wall(6 * S16, 8); }); p.put("last", 116, 0, -11, [] { return iron({hz("F3"), hz("C4"), hz("F4")}, 16 * S, 1, 120); });
  p.put("last", 116, 0, -8, [] { Syl y; y.len = 7; y.f = hz("F2"); y.v0 = 'a'; y.v1 = 'O'; y.p = .3; return growl(y, 12000); });
  p.put("men", 116, 0, -13, [] { static const char* no[] = {"F2", "C3", "F3", "C4", "Gb4", "F3", "C4", "F2"}; Men m; m.T = 34 * S; m.seed = 116; m.count = 24; m.size = .84; m.hoarse = .4; m.bright = 2; m.pitch = [](double t, int i) { const double f = hz(no[i % 8]); return i % 8 == 4 ? glide(f, hz("F4"), smooth(16, 18.5, t / S)) : f; };
    m.loud = [](double t) { const double s = std::max(0., t / S); return mix(.8, 1, std::exp(-s / 1.5)) * (1 - .55 * smooth(4, 20, s)) * (1 - smooth(20, 33, s)); }; return chorus(m); });
  p.play();
  { St x(n); for (const char* q : {"last", "men", "snare"}) add(x, p.bus(q), 0); for (long i = 0; i < p.at(116); i++) x.l[i] = x.r[i] = 0; St w = deepSpace(x, 9); run(w, Bq::hp(90, .7)); add(p.bus("beyond"), w, 0, .3); }

  // ---- and all of it once more, from the Moon
  { St x = p.bus("earth"); for (long i = p.at(115, 0); i < n; i++) x.l[i] = x.r[i] = 0; add(x, p.bus("storm"), -long(WAY * S16), .5); add(p.bus("moon"), fromMoon(x, 800), long(WAY * S16), db(-13)); }
  { St x = fromMoon(p.bus("storm"), 900); scale(p.bus("storm"), 0); add(p.bus("storm"), x, 0, 1); }
  for (auto [b, s] : std::vector<std::pair<int, double>>{{109, 7}, {110, 15}}) p.hole(b, s, 1, "moon pulse", 40);      // the Earth cuts in out of a breath of nothing
  p.hole(107, 14.6, 1.4, "", 30); p.hole(115, 14, 2, "", 60);
  for (const char* q : {"last", "men", "beyond", "floor"}) p.fade(q, 118, 0, 16, 0, -30); p.hole(119, 0, 16, "", 1); p.zero(119, 0, 120, 0);
}
