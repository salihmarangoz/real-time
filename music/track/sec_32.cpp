// Bars 32-48, the drop. Few blows, long floors, and one thing that breathes under them.
//   Even bars: Y, F. A blow, nothing (the floor alone stays), a few words. Odd bars: X, G flat, three beats that sink into the next downbeat, every time in another way:
//   33 a groan | 35 the same, until the tape catches | 37 the ground falls away and never arrives | 39 the tape goes back and forth | 41 something runs towards us, and is here | 43 it circles
//   44-47 three lasers: every colour is a voice of the drop, and light on its way is that voice backwards | 47.0 all three, white | 47.2 white backwards
//   The tune is M2 all the way, F C Db Gb | F Gb: no major third in it, and the flat second leads into every downbeat.
#include "beast.h"

namespace {
struct Bar { const char *kick, *snare, *ghost, *chain, *words, *floor; };   // words: README.md, "The bass speaks"; floor: ground()
const Bar DROP[14] = {
  {"9......7...8....", "........9.......", "..............1.", "", "11+5gOu8h", "0+5.6F1:1.45 7+4F1:.8 11+5Gb1"},                                      // 32 the wall; nothing; one word
  {"9...8...........", "........9.......", "", "", "0+3gaO9", "0+3.6F1 4+12Gb1>F1"},                                                               // 33 the groan
  {"9.....7....8....", "........9.......", "...............1", ".............6..", "0+4gaO9|h 6+2gOa8 11+5gOu8h", "0+5.6F1:.85 6+5F1:.8 11+5Gb1"},      // 34
  {"9...8.......9...", "........9.......", "", ".......7........", "0+3gaO9 12+4gaA9|h", "0+3.6F1 4+8Gb1 12+4Gb1"},                               // 35 the tape catches
  {"9...............", "........9.......", "", "", "", ""},                                                                                         // 36 the ground falls away
  {"9...............", "........9..4.5.7", "", "", "", ""},                                                                                         // 37 and goes on falling
  {"9.........9.....", "........9.......", "", "7.....5.......5.", "", "0+6F1 6+7F1:.8 13+3Gb1"},                                                   // 38 far away, upside down
  {"9...9........7..", "........9.......", "", "", "0+6gaO9| 6+3-uO7 9+4-Oa8 13+3gaA9", "0+4F1 4+12Gb1"},                                          // 39 there and back on the tape
  {"9.....7....8....", "........9.......", "...1......1.....", "...6...5......6.", "0+2gaO9!h 2+2duo6 6+3gaO9*h 9+2duo7c 11+5gOu9h", "0+5.6F1:.75 6+5F1:.8 11+5Gb1:.85"},
  {"9...8...........", "........9.......", "", "..5.............", "0+2gaO9! 2+2duo6 4+3-uo8*h", "0+3.8F1:.85 4+8Gb1:.78"},                                // 41 it runs towards us
  {"9.....8.........", "........9.......", "", "", "", "0+4F1:.85 6+2Gb1:.85 8+8F1:.75"},                                                                   // 42 it circles
  {"9...8.......9...", "........9.......", "", "", "12+4gaA9|*h", "0+4F1 4+8Gb1:.85 12+4Gb1"},
  {"9.....6.8..8....", "........9.......", "", "...5......5.....", "", "0+5F1:.62 6+2F1:.7 8+5F1:.9 13+3Gb1:.8"},                                         // 44 red strikes on 44.2
  {"9.......9.......", "........9.......", "", "", "", "0+8F1:.85 8+7Gb1:.85"}};                                                                           // 45 green on 45.0, blue on 45.2
double tune(int bar, double s) { return hz(bar % 2 ? s < (bar == 45 ? 8 : 4) ? "F2" : "Gb2" : s < 6 ? "F2" : s < 9 ? "C3" : s < 11 ? "Db3" : "Gb2"); }
const char* const ALL = "beast walls steel space impact hall kick snare smash ghosts chains debris bed voice stones deep white";   // every bus but the floor
using At = std::tuple<int, double, double>;                            // bar, sixteenth, length

St step(double near, uint64_t seed) {                                  // a foot of something huge comes down on the flooded floor
  St y = stone(2.1, .25 + .7 * near, seed), o(int(.5 * SR)); add(o, y, 0, .8); Low l = lows(int(.4 * SR), {{0, .75 + .25 * near, 47}}, [](double) { return 47.; }, [](double) { return 0.; }); add(o, St(l.kick), 0, .8); add(o, norm(drops(.3, 700, .8, 7, 2.4, .05, seed + 3)), 300, .18 + .3 * near);
  run(o, Bq::lp(700 + 7000 * near * near, .6)); St r = convolve(o, walls('h', 0, 0), o.n()); run(r, Bq::hp(180, .7)); add(o, norm(r), 0, .55 * (1 - .6 * near)); fadeEnd(o, 40); return norm(o); }
St wall() {                                                            // 32.0: the door falls, four thousand drops, and the shrunken room bursts open around them. One beat, held at one level, then cut
  const int m = 4 * S16; St hit(m); add(hit, norm(strike(gate(), 2.2, 1, 1)), 0, .9); add(hit, slam(1.2, 3, .8), 0, .8); add(hit, norm(drops(1.4, 4000, .5, 9, 2.5, .35, 2)), 0, .9); add(hit, St(snare(1, 32)), 0, .7); { St r = rain(.5, 5); for (int i = 0; i < r.n(); i++) { const float g = float(std::exp(-i / (.16 * SR))); r.l[i] *= g; r.r[i] *= g; } add(hit, r, 0, .6); }
  St o(m); add(o, hit, 0, .6); add(o, norm(room(hit, [](double t) { return .05 + 1.5 * std::pow(clamp(t / 1.7, 0, 1), .8); }, 2.6, [](double t) { return glide(9000, 900, clamp(t / 2, 0, 1)); }, 9)), 0, .55); run(o, Bq::hp(130, .7));
  { Env e(8, 60); e.z = .1; for (int i = 0; i < m; i++) { const double q = std::sqrt(e(.5 * (o.l[i] * o.l[i] + o.r[i] * o.r[i]))) + 1e-3; const float g = float(std::pow(q / .3, -.75)); o.l[i] *= g; o.r[i] *= g; } } o = press(o, 1.6); fadeEnd(o, 2); return norm(o); }
St arrival() {                                                         // 41.3: everything that ran towards us is here at once
  St o(S16); add(o, norm(strike(gate(), 1, 41, 1)), 0, .8); add(o, slam(.6, 44, .8), 0, .8); add(o, norm(drops(.5, 2500, .4, 7, 2.4, .08, 41)), 0, .6); add(o, St(snare(1, 41)), 0, 1); for (int k = 0; k < 14; k++) add(o, stone(1.3 + .1 * k, 1, 320 + k), k * 14, .35, (k & 1 ? .8 : -.8) * k / 14.); run(o, Bq::hp(60, .7)); fadeEnd(o, 1); return norm(o); }
// 44-47: three lasers, three voices of the drop. 0 red: the beast, F. 1 green: struck iron, C. 2 blue: the beast's mouth wide open, an octave higher and with its second throat, G flat. Together they are the chord the piece ends on
Syl ray(int k, double s, double len, double p = .22) { Syl y; y.s = s; y.len = len; y.f = hz(k ? "Gb3" : "F2"); y.v0 = k ? 'A' : 'a'; y.v1 = k ? 'a' : 'O'; y.p = p; y.shade = k ? .5 : 0; return y; }
Cords mouth(int k) { Cords c; if (k) { c.size = .34; c.tone = .1; c.fifth = .5; } return c; }
St colour(int k, double len, double p, uint64_t seed) { return k == 1 ? iron({hz("C3"), hz("C4")}, len * S, 1, seed) : norm(roar(ray(k, 0, len, p), seed, mouth(k), .9, 0)); }
St coming(int k, double len, double side, uint64_t seed) {             // light on its way: the voice backwards, out of the depth of the hall, from its side to the middle, and gone a moment before it strikes
  const int m = int(len * S16), e = m - int(.35 * S16), skip = 700; St x = colour(k, len, 1.2, seed); x.l.resize(m + skip); x.r.resize(m + skip); St h = wet(x, hall("drop_close", 3, 1.5), 150, m + skip), y(m); const double g = rms(x.l) / std::max(1e-6, rms(h.l));
  for (int i = 0; i < e; i++) { const int j = e - 1 - i + skip; const double u = double(i) / e, near = u * u, a = std::min(1., (e - i) / 96.) * smooth(0, .1, u), pan = side * (1 - u); for (int c = 0; c < 2; c++) y[c][i] = float(a * (near * x[c][j] + .8 * g * (1 - .7 * near) * h[c][j]) * (c ? std::sin((pan + 1) * PI / 4) : std::cos((pan + 1) * PI / 4)) * 1.414); } return norm(y); }
St hit(int k) {                                                        // what it strikes: 0 1 2 water, vault, column; 3 all of them
  St o(4 * S16); add(o, stone(k == 0 ? 2.4 : k == 1 ? 1.6 : 1.9, .7, 440 + k), 0, .9); add(o, norm(strike(gate(), .8, 444 + k, k == 3 ? 1 : .5)), 0, k == 3 ? .9 : .5); if (k != 1) add(o, slam(.8, 448 + k), 0, .6); add(o, norm(wet(o, walls('h', 0, 0), 160, o.n())), 0, .6); fadeEnd(o, 3); return norm(o); }
St white(double seconds) {                                             // 47.0, all three in one point, as the far walls send it back
  const int n = int(seconds * SR); St d(n); for (int k = 0; k < 3; k++) add(d, colour(k, 4, .8, 4700 + k), 0, k == 2 ? .4 : .6); add(d, hit(3), 0, 1); d = norm(wet(d, hall("drop_far", 6.5, 9), 110, n)); fadeEnd(d, 3); return d; }
}

void sec_32(Part& p) {
  const int n = p.n(); const Cords C; p.level(32, 0, 5); p.level(32, 4, 3.3); p.level(36, 0, 2); p.level(38, 0, 3); p.level(40, 0, 3.3); p.level(45, 0, 2.4); p.level(45, 8, 1.6); p.level(46, 0, 2.5); p.level(47, 0, 3); p.level(48, 0, 1);   // 32.0 is the hardest and the deepest moment of the film: everything after it stays 1 dB below, in loudness and below 120 Hz
  auto vel = [](const char* l, int s) { return s < int(strlen(l)) && l[s] != '.' ? (l[s] - '0') / 9. : 0.; };
  for (int b = 32; b < 46; b++) { const Bar& q = DROP[b - 32]; for (int s = 0; s < 16; s++) { const uint64_t id = b * 16 + s;
      if (double v = vel(q.kick, s)) p.kick(b, s, v, hz(b % 2 ? s < 4 ? "F1" : "Gb1" : s < 11 ? "F1" : "Gb1")); if (double v = vel(q.chain, s)) { p.put("chains", b, s, -4, [=] { return chain(v, id); }, id % 2 ? .4 : -.4); p.event("hat", b, s, v, 1400, 1); }
      if (double v = vel(q.snare, s)) { p.snare(b, s, v, b == 38 ? 7.8 : b % 2 ? 4 : 3); if (v == 1) p.put("debris", b, s, -19, [=] { return grit(.34, .11, id); }); } }
    p.drums(b, "", "", q.ghost); for (const Syl& y : lyrics(q.words, [=](double s) { return tune(b, s); })) speak(p, b, y, C); ground(p, b, q.floor); if (b % 2) p.event("call", b, 4, .8, hz("Gb5"), 12); else p.event("answer", b, 0, .8, hz("F2"), 4); }

  // ---- 32.0. After one beat only the floor is left
  { Syl y; y.len = 4; y.f = hz("F2"); y.v0 = 'a'; y.v1 = 'O'; y.p = .04; y.room = 'h'; speak(p, 32, y, C, .7, .1); } p.put("impact", 32, 0, -3, wall);
  // ---- X: the groan, and the gate that turns with it; on Y it falls shut. The mix closes to the middle and opens again on the downbeat
  for (int b : {33, 35}) { Groan g; if (b == 35) { g.len = 8; g.slow = .6; g.mouth = "uOaA"; g.stop = .1; g.to = "Gb2"; } groan(p, b, g); p.put("creak", b, 4, -11, [=] { const double T = g.len * S; return creak(T - g.stop * S, [=](double t) { return 23 * glide(1, g.slow, std::pow(clamp((t / T - .5) / .5, 0, 1), 1.4)); }, [=](double t) { return std::pow(t / T, 1.5); }, 330 + b); }); }
  for (int b : {34, 36, 40, 42, 44}) p.put("impact", b, 0, -8, [=] { return slam(.9, 340 + b); }); for (int b : {33, 35, 39, 41}) p.narrow(b, 4, b + 1, 0);
  // ---- the iron under it: the same notes, in octaves; on X a tritone comes in behind the beat
  auto I = [&](int b, double s, double len, std::vector<const char*> f, double v) { p.strikeIron(b, s, len, f, .8 * v); };
  for (int b : {34, 38, 40, 42, 44}) I(b, 0, b == 38 || b == 44 ? 6 : 4, {"F2", "F3", "F4"}, 1); for (int b : {32, 34, 38, 40}) { I(b, 6, 3, {"C3", "C4"}, .75); I(b, 9, 2, {"Db3", "Db4"}, .8); I(b, 11, 5, {"Gb2", "Gb3"}, .8); }
  for (int b : {33, 35, 39, 41, 43}) { const bool cut = b == 35 || b == 41 || b == 43; I(b, 0, 4, {"F2", "F3"}, .85); I(b, 4, cut ? 8 : 12, {"Gb2", "Gb3", "Gb4"}, 1); I(b, 6, b == 41 ? 6 : 10, {"C4"}, .45); if (b == 35 || b == 43) I(b, 12, 4, {"Gb2", "Gb3", "Gb4"}, .9); }

  // ---- 36-37: the ground falls away and never arrives, one octave a bar. A tritone of bowed iron stands still above it, so that one hears how fast we sink; at the end stones come after us. 38.0 lands on the note it began with
  { auto env = [](double t) { const double s = t / S; return s >= 31.4 ? 0. : (1 - std::exp(-t / .0004)) * mix(1, .62, smooth(0, .8, std::fmod(s, 8) / 8)) * (s < 24 ? 1 : mix(1, .8, (s - 24) / 8)); }; auto mouth = [=](double t) { return blend(vowel('a', C.size), vowel('u', C.size), smooth(0, 1, std::fmod(t / S, 8) / 8)); };
    p.put("growl", 36, 0, 1, [=] { return endless(32, 16, env, mouth, steady(), 3600); }); p.put("rooms", 36, 0, 3, [=] { return walled(endless(32, 16, env, mouth, steady(), 3600), 'h', hz("F2"), 36); }); light(p, 36, 0, 32, env); for (int k = 0; k < 4; k++) p.event("wob", 36 + k / 2, k % 2 * 8, 1 - .05 * k, hz("F2"), 8);
    p.put("sub", 36, 0, -10.8, [] { St y = endlessFloor(31.4, 16); for (double k : {0., 16.}) for (long i = std::lround(k * S16), e = i + 7000; i < e; i++) { const float g = float(smooth(.070, .135, double(i) / SR - k * S)); y.l[i] *= g; y.r[i] *= g; } fadeEnd(y, 8); return y; });   // it comes in behind the kick, like the kit's
    p.put("deep", 36, 0, -15, [] { return bowed({{hz("Gb3"), 1}, {hz("C4"), .8}, {hz("F4") * 1.003, .5}}, 31.4 * S, [](double t) { return std::pow(t / (32 * S), .8) * (.55 + .45 * std::pow(std::sin(PI * std::fmod(t / (8 * S), 1.)), .5)); }, 360); });
    for (int k = 0; k < 9; k++) p.put("stones", 37, 11 + 5 * (1 - std::pow(.80, k)) / (1 - std::pow(.80, 9)), -13 + k * .8, [=] { return stone(2.2 - .1 * k, .5, 3700 + k); }, k & 1 ? .5 : -.5); }
  // ---- 38: the snare on 38.2 breaks the mirror, and everything sways for half a bar
  p.bend(38, 8.2, 7.8, [](double x) { const double u = (x - 8.2) / 7.8; return x + .085 * smooth(0, .12, u) * std::pow(1 - u, 1.4) * std::sin(TAU * (3.1 * u - .9 * u * u)); });
  // ---- 40.0-41.3: feet. A step on every 8th, one bay nearer each time, as fast as the light of the lamps. On 41.3 it is here. Then nothing
  for (int k = 0; k < 14; k++) { const double near = 1 / (1 + (14 - k) / 4.), s = k % 8 * 2; const int b = 40 + k / 8; p.put("stones", b, s, -20 + 17 * near, [=] { return step(near, 300 + k); }, (k & 1 ? .45 : -.45) * (1 - near)); p.event("thud", b, s, near, hz("F2"), 1); }
  p.put("impact", 41, 12, -1, arrival); p.kick(41, 12, 1, hz("F1")); p.zero(41, 13.1, 42, 0);
  // ---- 42-43: it circles us, nearest on every half bar, once from the left, once from the right. Between two rounds, on 42.1, nothing
  for (auto [b, s, len, near, side] : std::vector<std::tuple<int, double, double, double, double>>{{42, 0, 4, 0, -1}, {42, 6, 7, 8, 1}, {42, 13, 7, 16, -1}, {43, 4, 8, 8, 1}}) {   // from s on, nearest at sixteenth `near`
    p.put("growl", b, s, 2.5, [=] { Syl y; y.len = len + 2; y.f = hz("Gb2") * 30 / 31; y.rate = .5; y.v0 = 'a'; y.v1 = 'O'; y.p = .02; St g = passing(roar(y, uint64_t(b * 100 + s), C, .7, 0), (near - s) * S, 1.5, side); g.l.resize(std::lround(len * S16)); g.r.resize(g.l.size()); if (s != near) for (int i = 0; i < 480; i++) { g.l[i] *= i / 480.f; g.r[i] *= i / 480.f; } fadeEnd(g, 6); return g; });
    p.event("wob", b, near, 1, hz("F2"), 4); light(p, b, s, len, [=](double t) { const double d = (t / S - (near - s)) / 2.2; return 1 / std::sqrt(1 + d * d); }); }
  // ---- 44-45: three shots over the groove. Each is on its way for one or two beats, strikes, and runs out in the hall: red on 44.2, green on 45.0, blue on 45.2
  auto shoot = [&](int b, double s, int k, double len, double v, char room) { if (k == 1) { I(b, s, len, {"C3", "C4"}, v); p.event("wob", b, s, v, hz("C4"), len); } else { Syl y = ray(k, s, len); y.vel = v; y.room = room; speak(p, b, y, mouth(k)); } };
  auto fly = [&](int b, double s, int k, double len, double dB) { p.put(k == 1 ? "iron" : "growl", b, s - len, dB, [=] { return coming(k, len, k == 0 ? -.9 : k == 1 ? .9 : 0, uint64_t(b * 100 + s + k)); }); light(p, b, s - len, len, [=](double t) { return .5 * std::pow(t / (len * S), 2); }); };
  p.event("wob", 44, 0, .7, hz("F2"), 6); fly(44, 8, 0, 8, -3); shoot(44, 8, 0, 5, 1, 'h'); fly(45, 0, 1, 6, -5); shoot(45, 0, 1, 6, 1, 'h'); fly(45, 8, 2, 5, -5); shoot(45, 8, 2, 5, 1, 'h');
  p.put("impact", 44, 8, -8, [] { return hit(0); }); p.put("impact", 45, 0, -8, [] { return hit(1); }); p.put("impact", 45, 8, -8, [] { return hit(2); }); for (int k = 0; k < 3; k++) fly(46, 0, k, 4, -9);
  // ---- 46: they strike in turn, red green blue red green blue red, and their rhythm is the one under the whole piece
  { static const double AT[] = {0, 2, 4, 6, 9, 11, 13, 15}; for (int i = 0; i < 7; i++) { const int k = i % 3; const double len = AT[i + 1] - AT[i] - .3, v = .8 + .2 * i / 6; shoot(46, AT[i], k, len, v, "ckphkhh"[i]); p.put("impact", 46, AT[i], -14 + i, [=] { return hit(k); });
      if (k == 2) p.snare(46, AT[i], 1, len); else p.kick(46, AT[i], k ? .7 : 1, hz("F1")); if (i == 5) p.events.back().track = "kick"; } }   // the picture counts the snares: one a bar
  ground(p, 46, "0+8F1:.78 8+7F1:.82");
  // ---- 47.0: all three in one point. 47.2 the light runs back
  p.kick(47, 0, 1, hz("F1")); ground(p, 47, "0+7F1:.8"); { Syl y = ray(0, 0, 7, .5); y.room = 'h'; speak(p, 47, y, mouth(0)); y = ray(2, 0, 7, .7); y.vel = .8; speak(p, 47, y, mouth(2)); } I(47, 0, 8, {"F3", "C4", "Gb4"}, 1); p.put("impact", 47, 0, -5, [] { return hit(3); });
  p.put("white", 47, 0, -6, [] { St d(8 * S16); for (int k = 0; k < 3; k++) add(d, colour(k, 7, .8, 4700 + k), 0, .6); add(d, hit(3), 0, 1); d = wet(d, hall("drop_close", 4.5, 4), 110, d.n()); return norm(d); }); p.event("wob", 47, 8, 1, hz("F2"), 8); light(p, 47, 8, 8, [](double t) { return std::pow(t / (8 * S), 2); });
  // ---- 48.0, lights out: the door of the hall falls shut far away; what the far walls still send back of the white light; and its front passes the columns, one row after the other
  p.put("end", 48, 0, -5, [] { St d(SR * 7); add(d, boom(3.4, 48, .3), 0, .8); add(d, norm(strike(gate(), 2.5, 48, .25)), 0, .35); add(d, norm(wet(d, hall("drop_far", 6.5, 7), 60, d.n())), 0, .55); fadeEnd(d, 1500); return norm(d); });
  p.put("end", 48, 0, -11.5, [] { St w = white(4.6), o(int(3.7 * SR)); add(o, w, -long(.9 * SR)); One a[2], b[2]; for (int i = 0; i < o.n(); i++) { const double t = double(i) / SR; for (int c = 0; c < 2; c++) { if (i % 16 == 0) { a[c].set(glide(3000, 500, t / 3.7)); b[c].set(glide(3000, 500, t / 3.7)); } o[c][i] = float(b[c](a[c](o[c][i])) * smooth(0, .02, t)); } } fadeEnd(o, 1500); return norm(o); });
  for (int k = 0; k < 12; k++) { const double far = k / 12.; p.put("end", 48, 2 + 2 * k, -17 - 1.7 * k, [=] { St y = stone(1.6, .7 - .5 * far, 900 + k), w = convolve(y, walls('h', 0, 0), int(.35 * SR)); y.l.resize(w.n()); y.r.resize(w.n()); run(w, Bq::hp(200, .7)); run(w, Bq::lp(3000 - 1800 * far, .6)); run(y, Bq::lp(5000 - 3600 * far, .6)); St o(w.n()); add(o, norm(y), 0, 1 - .6 * far); add(o, norm(w), 0, .3 + .5 * far); fadeEnd(o, 100); return norm(o); }, (k & 1 ? .75 : -.75) * (1 - far)); p.event("thud", 48, 2 + 2 * k, .8 * (1 - far), hz("F2"), 1); }

  // ---- true holes. The floor stays a little longer than everything else, then it is gone too, just before the next blow
  for (auto [b, s, l] : std::vector<At>{{32, 4, 3}, {34, 4, 2}, {40, 4, 2}, {41, 13, 3}, {42, 4, 2}, {45, 15, 1}, {46, 15, 1}}) p.hole(b, s, l, ALL); for (auto [b, s, l] : std::vector<At>{{32, 6.4, .6}, {34, 5.4, .6}, {40, 5.4, .6}, {41, 13, 3}, {42, 4, 2}}) p.hole(b, s, l, "sub");
  p.play();

  // ---- the beast, its walls and the iron with equalisers of their own
  { const V g = p.duck('g'), low = p.duck('l'); treat(p, "growl", "beast", {Bq::bell(240, .75, -5), Bq::bell(540, .9, -2), Bq::shelf(1200, 1, true), Bq::shelf(3500, 1, true), Bq::shelf(6500, -6, true)}, 2, true, g, low); treat(p, "rooms", "walls", {Bq::bell(240, .75, -6), Bq::bell(540, .9, -3), Bq::shelf(1200, 1, true), Bq::shelf(6500, -9, true)}, 0, false, g, low);
    treat(p, "iron", "steel", {Bq::bell(270, .8, -4), Bq::shelf(1800, 1, true)}, 1, false, g, low); treat(p, "creak", "steel", {Bq::bell(270, .8, -3)}, 1, false, g, low); }
  scale(p.bus("hall"), db(-3)); run(p.bus("hall"), Bq::shelf(4000, -2, true)); scale(p.bus("snare"), db(-1));
  // the hall's own colour: F, G flat and C, one on top of the other
  { St y = cloud(double(p.at(46) - p.at(32, 7)) / SR, [](double f, double) { double m = 0; for (auto [k, a] : std::vector<std::pair<const char*, double>>{{"F2", .7}, {"Gb2", .4}, {"C3", .7}, {"F3", .8}, {"Gb3", .8}, {"C4", .6}, {"Gb4", .25}}) { const double d = std::log2(f / hz(k)) * 100; if (std::abs(d) < 5) m += a * std::exp(-d * d / 2) / std::sqrt(hz(k)); } return m; }, 77); add(p.bus("bed"), norm(y), p.at(32, 7), db(-17)); }
  // from 40 on, with the moonlight, rain on iron, quiet: the only thing that never stops, so a hole is black when it does. It breathes with the drums
  { const long a = p.at(40), e = p.at(46); St w = rain(double(e - a) / SR, 88); One z; z.set(300); for (long i = a; i < e; i++) { const int b = 32 + int(i / BAR); const double s = double(i % BAR) / S16; const bool hole = ((b == 40 || b == 42) && s >= 4 && s < 6) || (b == 41 && s >= 12.8) || (b == 45 && s >= 15); const float k = float(z(hole ? 0 : db(.3 * (std::min(b, 43) - 40)) * mix(1, .35, std::pow(std::fmod(s, 1), .7)))); w.l[i - a] *= k; w.r[i - a] *= k; }
    add(p.bus("rain"), w, a, db(-14)); }
  // 40-44, the hall by moonlight: the voice of bar 48 is already there, far away
  { std::vector<Note> m; for (int b : {40, 42}) for (auto [s, len, q, v] : std::vector<std::tuple<double, double, const char*, double>>{{0, 6, "F3", .95}, {6, 3, "C3", .75}, {9, 4, "Db3", .85}, {13, 3, "Gb2", .75}, {16, 4, "F2", .9}, {20, 12, "Gb3", 1}}) { m.push_back({((b - 40) * 16 + s) * S, len * S, hz(q), v, .15}); p.event("voice", b, s, v * .5, hz(q), len); }
    const int len = 4 * BAR; St v = voice(m, double(len) / SR, 31), w = convolve(v, cistern(4, .42, 17, 1)); for (int k = 0; k < 2; k++) run(w, Bq::hp(240, .7)); run(v, Bq::hp(240, .7)); w.l.resize(len); w.r.resize(len); w = norm(w); add(w, v, 0, .25); width(w, [](int) { return 1.5; }); fadeEnd(w, 10); add(p.bus("voice"), norm(w), p.at(40), db(-11.5)); }
  // 38, the beast at the far end of the hall, left and right exchanged
  { St f(n); for (const Syl& y : lyrics("0+4gaO9| 6+3gaO8 9+2duo6 11+2gaO8 13+3gaA9", [](double s) { return tune(38, s); })) { add(f, roar(y, 3800 + uint64_t(y.s), C), p.at(38, y.s)); p.event("wob", 38, y.s, y.vel, y.f, y.len); light(p, 38, y.s, y.len, [=](double t) { return y.vel * y.env(t); }); }
    f = convolve(f, cistern(3, .30, 12, -2)); run(f, Bq::hp(150, .7)); run(f, Bq::lp(1900, .6)); f = norm(f); for (long i = p.at(39) - 200; i < n; i++) f.l[i] = f.r[i] = i < p.at(39) ? f.l[i] * float((p.at(39) - i) / 200.) : 0; std::swap(f.l, f.r); add(p.bus("space"), f, 0, db(-1)); }
  // late light: what the beast said three beats ago comes back from the other side, wherever nothing louder is in the way
  { St s(n), &g = p.bus("beast"); const long d = 12 * S16; for (long i = p.at(32); i + d < p.at(45); i++) { const long j = i + d; if ((j >= p.at(36) && j < p.at(39)) || (j >= p.at(41, 12) && j < p.at(42))) continue; s.l[j] = g.r[i]; s.r[j] = g.l[i]; } eq(s, [](double f) { return hpGain(f, 320, 2) * lpGain(f, 2100, 2); }); s = convolve(s, cistern(.9, .09, 13));
    Env e(3, 70); for (int i = 0; i < n; i++) { const double m = std::abs(g.l[i]) + .6 * std::abs(p.bus("kick").l[i]) + std::abs(p.bus("snare").l[i]); const float k = float(i < p.at(45) ? 1 / (1 + std::pow(e(m) * 9, 2)) : 0); s.l[i] *= k; s.r[i] *= k; } add(p.bus("space"), s, 0, .2906225); }
  // 34-36: the near columns pass between us and everything, one a beat, from the left to the right; at 35.0 there is a gap
  for (const char* q : {"chains", "walls", "bed"}) { St& s = p.bus(q); for (int k = 0; k < 8; k++) if (k != 4) for (int c = 0; c < 2; c++) { const long m = p.at(34, k * 4 + 2 + (c ? .35 : -.35)), h = long(.75 * S16); for (long i = m - h; i < m + h; i++) s[c][i] *= float(1 - .72 * (.5 + .5 * std::cos(PI * double(i - m) / h))); } }
  // 47.2: the light runs back and sinks into the splash: everything 47.0 was, backwards, from the whole width of the hall into one point; under water its top goes first
  { St b(n); const long a = p.at(47), e = p.at(48), m = 8 * S16; for (const char* q : {"beast", "walls", "steel", "impact", "white"}) { const St& s = p.bus(q); for (int c = 0; c < 2; c++) for (long i = 0; i < m; i++) b[c][e - 1 - i] += s[c][a + i]; }
    One lp[2]; for (long i = e - m; i < e; i++) { const double u = double(i - e + m) / m, w = 1.4 * (1 - u), g = u * std::min(1., (e - i) / 48.), low = .5 * u * u * std::sin(TAU * hz("F1") * (i - e) / SR); for (int c = 0; c < 2; c++) { lp[c].set(glide(9000, 700, smooth(.5, 1, u))); b[c][i] = float(lp[c](b[c][i])); } const float M = .5f * (b.l[i] + b.r[i]), D = float(.5 * w * (b.l[i] - b.r[i])); b.l[i] = float(g * (M + D) + low); b.r[i] = float(g * (M - D) + low); }
    add(p.bus("back"), b, 0, db(-2)); }

  // ---- the tape (needle() in src/core/sync.cpp does the same to the light)
  for (int k = 0; k < 4; k++) p.scratch(35, 12 + k, 1, 12);
  { double x = 4, s = 4; for (auto [len, r] : std::vector<std::pair<double, double>>{{2, -1}, {3, 1}, {2, -2}, {2, 2}, {3, -1}}) { p.scratch(39, s, len, x, r); s += len; x += len * r; } }
  p.scratch(43, 12, 1, 12); p.scratch(43, 13, 1, 12); for (int k = 0; k < 4; k++) p.scratch(43, 14 + k * .5, .5, 12);
}
