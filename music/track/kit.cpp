// The instruments and the rooms. Part, tape and master are in mix.cpp.
#include "kit.h"

double knob(const char* name, double standard) { const char* e = getenv(name); return e ? atof(e) : standard; }

// ================================================================ pitch
double hz(const std::string& n) {
  static const std::map<std::string, double> r = {{"F", 1}, {"Gb", 16 / 15.}, {"A", 5 / 4.}, {"Bb", 4 / 3.}, {"C", 3 / 4.}, {"Db", 4 / 5.}, {"Eb", 8 / 9.}, {"E", 15 / 16.}};   // octaves count from C
  return 43.673 / 2 * r.at(n.substr(0, n.size() - 1)) * std::pow(2., n.back() - '0'); }
double midi(double f) { return 69 + 12 * std::log2(f / 440); }
const char* motif(int bar, double s) { const bool two = bar / 2 % 2;   // bars 34-35, 38-39 ... play M2
  if (bar % 2 == 0) return s < 6 ? "F2" : s < 9 ? "C3" : s < 13 ? "Db3" : two ? "Gb2" : "A2"; return s < 4 ? two ? "F2" : "Bb2" : "Gb2"; }

// ================================================================ the throat
Vowel vowel(char c, double size) {                                   // a man's mouth, stretched. How close the formants stand tells the ear how big an animal is
  static const std::map<char, Vowel> T = {
    {'u', {{300, 870, 2240, 3300, 4200, 5200, 6300}, {70, 90, 150, 200, 260, 330, 420}, {0, -8, -20, -26, -30, -34, -38}}},
    {'o', {{430, 800, 2500, 3400, 4300, 5300, 6400}, {75, 90, 150, 200, 260, 330, 420}, {0, -5, -17, -21, -25, -29, -33}}},
    {'O', {{570, 860, 2410, 3400, 4300, 5300, 6400}, {80, 100, 160, 210, 270, 340, 430}, {0, -3, -13, -16, -19, -23, -27}}},
    {'a', {{730, 1090, 2440, 3500, 4400, 5400, 6500}, {90, 110, 170, 220, 280, 350, 440}, {0, -3, -9, -11, -14, -17, -21}}},
    {'A', {{690, 1720, 2410, 3500, 4400, 5400, 6500}, {95, 130, 180, 230, 290, 360, 450}, {0, -4, -7, -9, -12, -15, -19}}},
    {'e', {{530, 1840, 2480, 3500, 4400, 5400, 6500}, {80, 125, 180, 225, 285, 355, 445}, {0, -7, -9, -12, -16, -20, -24}}},
    {'I', {{320, 1400, 2350, 3300, 4200, 5200, 6300}, {70, 120, 170, 210, 270, 340, 430}, {0, -9, -13, -17, -21, -25, -30}}}};
  Vowel v = T.at(c); for (int i = 0; i < NF; i++) { v.f[i] *= size; v.b[i] *= .45 + .55 * size; } return v; }
Vowel blend(const Vowel& p, const Vowel& q, double x) { Vowel v; for (int i = 0; i < NF; i++) { v.f[i] = glide(p.f[i], q.f[i], x); v.b[i] = mix(p.b[i], q.b[i], x); v.a[i] = mix(p.a[i], q.a[i], x); } return v; }
static Vowel consonant(char c, Vowel v, double size) {               // where the formants come from when the mouth opens
  auto set = [&](double a, double b, double d) { v.f[0] *= a; v.f[1] = b * size; v.f[2] = d * size; };
  if (c == 'b') set(.5, 560, 2200); if (c == 'd') set(.45, 1750, 2700); if (c == 'g') set(.5, 2050, 2250); return v; }

St throat(long n, const Fn& rate, const Fn& tone, const Fn& env, const Mouth& mouth, const Throat& o, uint64_t seed) {
  const long P = 576, N = n * OS + P; const double T = double(n) / SR, pre = P / SR8; V x[2] = {V(N), V(N)}, nz[2] = {V(N), V(N)};   // the chain starts 1.5 ms early, so a syllable is full from its first sample
  auto now = [&](double t) { return env(std::max(t, .003)); };
  // the chest: what a hollow stone adds to every pulse, always the same, so that all vowels come from one body
  static const double CH[11][3] = {{143, 9, -9}, {236, 8, -12}, {391, 6.5, -15}, {547, 5.5, -13}, {812, 4.5, -16}, {1180, 3.6, -15}, {1630, 3, -17}, {2390, 2.2, -16}, {3470, 1.7, -18}, {5200, 1.2, -20}, {7700, .8, -22}};
  static const double SH[NF] = {-3, -8, -12, -16, -20, -24, -28};    // what a closed mouth takes from each formant
  auto pulses = [&](int c, double up, double level, uint64_t sd) {
    Rng r(sd * 2 + c), w(sd); double t = o.times.empty() ? -.0002 : o.times[0], z = 0, z2 = 0;
    for (int k = 0; t < T; k++) {
      double e = now(t); z = .75 * z + .66 * w.g(); z2 = .85 * z2 + .53 * w.g(); bool odd = k & 1; Vowel v = mouth(std::max(t, 0.));
      double per, slow = 0;                                          // slow: 0 a growl .. 1 single drops
      if (o.times.empty()) per = 1 / (rate(std::max(t, 0.)) * up * (c ? 1.0038 : 1)) * (1 + clamp(o.chaos * z * (.3 + e), -.2, .2));
      else { per = k + 1 < int(o.times.size()) ? o.times[k + 1] - t : 1; slow = smooth(.014, .050, std::max(per, k ? t - o.times[k - 1] : 0.)); for (double& b : v.b) b *= mix(1, .22, slow * o.drop); }
      double at = (t + pre + (odd ? o.late * per * (1 - slow) : 0) + (1 - slow) * per * .0007 * r.g()) * SR8;
      double g = level * (odd ? mix(clamp(o.alt + o.chaos * 8 * z2, .2, 1), 1, slow) : 1) * (1 + (.03 + 3 * o.chaos) * w.g()) * (1 - o.flutter * (1 - slow) * (.5 - .5 * std::cos(TAU * 28.07 * t))), shut = 1 - std::sqrt(e);
      if (!k) g *= o.on == '-' ? 1.1 : 1.4; if (o.in) at = N - at;
      if (e > 1e-4) for (int i = 0; i < NF; i++) ring(x[c].data(), N, at, {v.f[i] * (1 + .002 * r.b()), 1 / (PI * v.b[i]), db(v.a[i] + SH[i] * shut), 0, i ? 1.2e-4 : 3e-4}, g, SR8);
      if (e > 1e-4) for (auto& m : CH) ring(x[c].data(), N, at, {m[0] * (1 + .003 * r.b()), m[1] / 1000, db(m[2]) * e * o.chest, .3 + .1 * r.b(), 1e-4}, g, SR8);
      long i0 = long(at), i1 = std::min(N, i0 + long(std::min(per, .05) * SR8)); double q = 1 / (.0014 * SR8), q2 = 1 / (.3 * std::min(per, .05) * SR8);
      for (long i = std::max(0l, i0); i < i1; i++) nz[c][i] += float(r.b() * g * (o.teeth * (.15 + .85 * e * e) * std::exp(-(i - i0) * q) + o.wind * e * std::exp(-(i - i0) * q2)));
      if (o.times.empty()) t += per; else { if (k + 1 >= int(o.times.size())) break; t = o.times[k + 1]; } } };
  std::vector<Vowel> path; const int step = 64; for (long i = 0; i <= N; i += step) path.push_back(mouth(std::max(0., i / SR8 - pre)));
  auto side = [&](int c) {
    pulses(c, 1, 1, seed); if (o.uni > 0) pulses(c, std::pow(2., o.det / 1200), o.uni, seed + 33); if (o.shade > 0) pulses(c, 16 / 15., o.shade, seed + 77);
    if (o.in) { std::reverse(x[c].begin(), x[c].end()); std::reverse(nz[c].begin(), nz[c].end()); }
    if (o.on == 'd' || o.on == 'g') { Rng r(seed + 5 + c); Svf s; s.set(o.on == 'd' ? 3300 : 1800, 1.6, SR8); for (long i = 0; i < std::min(N, long(.014 * SR8)); i++) { s(r.b()); nz[c][i] += float(s.bp * 2.2 * std::exp(-i / (.0035 * SR8))); } }
    // drive and fold make it dense, the mouth shapes it a second time, two notches wander through it, three bands are levelled
    Lr4 l1(300, false, SR8), h1(300, true, SR8), l2(2200, false, SR8), h2(2200, true, SR8), hpf(o.hp, true, SR8); Env e0(4, 40, SR8), e1(2, 26, SR8), e2(1, 18, SR8); Bq tilt = Bq::shelf(1500, 11, true, SR8); Svf bp[NF], n1, n2;
    double ph = 0, ga[NF] = {}; Rng q(seed); const double w0 = q.u(), sgn = q.u() < .5 ? -1 : 1;
    for (long i = 0; i < N; i++) {
      double t = std::max(0., i / SR8 - pre); ph += TAU * tone(t) / SR8; double e = now(t), low = o.low * (std::sin(ph) + .5 * std::sin(2 * ph));
      if (i % step == 0) {
        const Vowel& v = path[i / step]; static const double G[NF] = {0, 2.5, 0, -2, -4, -6, -8};
        for (int k = 0; k < NF; k++) { bp[k].set(v.f[k] * (1 + (c ? .006 : -.006) * (k > 1)), v.f[k] / v.b[k] / 1.5, SR8); ga[k] = db(G[k] + (k && k < 5 ? o.mid : 0) + .45 * v.a[k] * (k > 1) + .5 * SH[k] * (1 - std::sqrt(e))); }
        double u = t / .43 + w0 + c * .07; n1.set(560 * std::pow(2., 1.1 * std::sin(TAU * u * .5 * sgn)), 1.1, SR8); n2.set(1900 * std::pow(2., .9 * std::sin(TAU * u * .5 * -sgn + 2)), 1.3, SR8); }
      double a = (x[c][i] + .4 * nz[c][i]) * (1.1 + 1.3 * e) + low, b = std::tanh(1.25 * a), w = o.fold * std::sin(4 * b + .35) + (1 - o.fold) * b, d = tilt(w) + nz[c][i], s = .22 * d;
      for (int k = 0; k < NF; k++) { bp[k](d); s += bp[k].bp * bp[k].k * ga[k]; }
      n1(s); s += o.notch * (n1.lp + n1.hp - s); n2(s); s += o.notch * (n2.lp + n2.hp - s);
      double lo = l1(.75 * w + .35 * s), rest = h1(s), md = l2(rest), hi = h2(rest); auto lev = [&](double v, Env& q, double ref) { double m = std::sqrt(q(v * v)) + 1e-4; return v * std::min(std::pow(m / ref, -o.flat), 8.); };
      x[c][i] = float(hpf(lev(lo, e0, .34) + lev(md, e1, .26) + lev(hi, e2, .24))); } };
  par(2, side);
  Lr4 a0(380, false, SR8), b0(380, true, SR8), b1(380, true, SR8);   // below 380 Hz one throat in the middle; above it the right one runs 7 cents sharp, so every syllable starts narrow and opens
  for (long i = 0; i < N; i++) { double m = a0(x[0][i]), e = i < P ? 0 : env((i - P) / SR8); x[0][i] = float(std::tanh(1.1 * (m + b0(x[0][i]))) * e); x[1][i] = float(std::tanh(1.1 * (m + b1(x[1][i]))) * e); }
  for (auto& q : x) q.erase(q.begin(), q.begin() + P); St y; y.l = down8(x[0]); y.r = down8(x[1]); return y; }

double Syl::env(double t) const { double u = t * SR / S16 / len / gate; if (!word.empty()) return u >= 1 || t < 0 ? 0. : (1 - std::exp(-t / .0015)) * std::pow(1 - std::pow(u, 2.5), 1.2); return u >= 1 || t < 0 ? 0. : (1 - std::exp(-t / .0004)) * std::pow(rise ? u : 1 - u, rise ? 1.8 : p == 0 ? .28 : p); }

// "4+3gaO8h": position + length, then consonant, first and last vowel, strength 1-9, then any of: / half as many pulses, \ the pulses fall apart, ^ they double, < breathing in,
// > the envelope grows and is cut, | a plateau with a hard end, ! very short, * second throat, and the walls around it: c coffin, p well, k corridor, h hall (none: no room at all).
// "4+5=REAL9h": a word instead of the vowels
std::vector<Syl> lyrics(const std::string& line, const std::function<double(double)>& note) {
  std::vector<Syl> v; size_t i = 0; auto num = [&] { size_t n; double x = std::stod(line.substr(i), &n); i += n; return x; };
  while (true) {
    while (i < line.size() && line[i] == ' ') i++; if (i >= line.size()) break;
    Syl y; y.s = num(); i++; { size_t j = i; while (std::isdigit(line[j]) || line[j] == '.') j++; y.len = std::stod(line.substr(i, j - i)); i = j; }
    if (line[i] == '=') { y.word = line.substr(i + 1, 4); i += 5; y.c = '-'; } else { y.c = line[i]; y.v0 = line[i + 1]; y.v1 = line[i + 2]; i += 3; }
    y.vel = (line[i++] - '0') / 9.; y.talk = .35 + .5 * clamp((y.vel - .55) / .45, 0, 1); y.f = note(y.s); if (y.f > 120 && y.f < 150) y.rate = .5;   // C and D flat pulse an octave lower, or the growl becomes a voice
    for (; i < line.size() && line[i] != ' '; i++) switch (char c = line[i]) {
      case '/': y.rate = .5; break; case '\\': y.rate1 = .08; y.p = .4; break; case '^': y.rate = .5; y.rate1 = 2; break; case '<': y.in = true; break; case '|': y.p = .22; y.gate = .84; break;
      case '!': y.p = .6; y.gate = .7; break; case '*': y.shade = .5; break; case '>': y.rise = y.in = true; break; default: y.room = c; }
    v.push_back(y); }
  return v; }

// ---- the two words. A clearer throat: the same train of rings, fewer things on top, or nobody would understand it
struct Tongue { double f[6], b[6], a[6]; };                            // Hz, bandwidth Hz, dB, for a mouth of a man's size
static Tongue tongue(char c) {
  static const std::map<char, Tongue> T = {
    {'m', {{230, 700, 2300, 3300, 4600, 6400}, {70, 120, 200, 300, 400, 700}, {-5, -24, -40, -50, -56, -62}}}, {'a', {{770, 1250, 2550, 3500, 4700, 6700}, {150, 130, 200, 300, 400, 700}, {0, -2, -10, -14, -20, -22}}},
    {'i', {{280, 2300, 3050, 3800, 4900, 7000}, {60, 110, 200, 300, 400, 700}, {-1, -9, -9, -12, -18, -20}}}, {'l', {{400, 900, 2700, 3500, 4600, 6400}, {90, 110, 200, 300, 400, 700}, {-1, -8, -20, -27, -36, -42}}},
    {'r', {{330, 1060, 1560, 3100, 4500, 6400}, {70, 110, 120, 300, 400, 700}, {-2, -7, -8, -24, -32, -38}}}, {'x', {{520, 1450, 2500, 3500, 4600, 6500}, {120, 130, 200, 300, 400, 700}, {0, -4, -9, -14, -21, -24}}}};
  return T.at(c); }
static Tongue spoken(bool real, double t, double T, double size) {    // consonants keep their length when the word is stretched, vowels don't
  const double k = T / .43; const char* ph = real ? "rixl" : "aaim"; const double at[2][4] = {{0, .085, .27 * k, .36 * k}, {0, .13 * k, .24 * k, .33 * k}}; const double* a = at[real ? 0 : 1];
  int i = 0; while (i < 3 && t >= a[i + 1]) i++; Tongue v = tongue(ph[i]); if (i < 3) { Tongue q = tongue(ph[i + 1]); double x = (t - a[i]) / (a[i + 1] - a[i]); x = smooth(0, 1, real && i == 1 ? x * 1.6 - .6 : x); for (int j = 0; j < 6; j++) { v.f[j] = glide(v.f[j], q.f[j], x); v.b[j] = mix(v.b[j], q.b[j], x); v.a[j] = mix(v.a[j], q.a[j], x); } }
  for (double& f : v.f) f *= size; if (!real && t < .040) for (double& q : v.a) q -= 40; return v; }                                          // the T: no voice for 32 ms
static void level(St& s, double keep) {                              // six bands, each pulled towards one level: out = in ^ keep
  static const double XO[5] = {160, 420, 1100, 2800, 6500}, W[6] = {0, 0, -3.4, -.5, -1, -1.5}; const int n = s.n(); St rest = s; s = St(n);
  for (int j = 0; j < 6; j++) { St q = rest; if (j < 5) { run(q, Lr4(XO[j], false)); run(rest, Lr4(XO[j], true)); } double e = 0; const int h = std::min(n, 480); for (int i = 0; i < h; i++) e += (q.l[i] * q.l[i] + q.r[i] * q.r[i]) / (2. * h);
    Env f(3, 50); f.z = e; for (int i = 0; i < n; i++) { double g = db(W[j]) * std::min(12., std::pow(std::sqrt(f(.5 * (q.l[i] * q.l[i] + q.r[i] * q.r[i])) + 1e-12) / .2, keep - 1)); s.l[i] += float(q.l[i] * g); s.r[i] += float(q.r[i] * g); } } }
static St speak(const Syl& y, uint64_t seed) {
  const bool real = y.word == "REAL"; const long n = std::lround(y.len * S16), N = n * OS; const double T = double(n) / SR, size = knob("WSIZE", .74), w = 24 * std::log(2) / 2400; V core(N), x[2] = {V(N), V(N)}, sp[2] = {V(N), V(N)}; Rng g(seed), gs[2] = {Rng(seed * 3 + 1), Rng(seed * 3 + 2)};
  auto f0 = [&](double t) { return y.f * (1 + .5 * std::exp(-t / .010)) * (1 - .45 * smooth(.62, 1, t / T)); }; std::vector<double> when; if (y.drops.empty()) for (double t = 0; t < T; t += 1 / f0(t + .5 / f0(t))) when.push_back(t); else for (double q : y.drops) when.push_back(q * S16 / SR);
  auto gap = [&](double t) { size_t i = size_t(std::upper_bound(when.begin(), when.end(), t) - when.begin()); return i > 0 && i < when.size() ? when[i] - when[i - 1] : .2; };
  auto E = [&](double t) { return y.env(t); }; auto said = [&](double t) { Tongue v = spoken(real, t, y.drops.empty() ? T : std::min(T, .62), size); if (!y.drops.empty()) for (double& b : v.b) b *= mix(1, .16, smooth(.012, .062, gap(t))); return v; };   // slow pulses ring longer: each is a drop
  for (size_t k = 0; k < when.size(); k++) {
    double t = when[k], per = k + 1 < when.size() ? when[k + 1] - t : k ? t - when[k - 1] : .1, e = E(t + .001), rough = smooth(25, 60, 1 / per), odd = double(k & 1) * rough; Tongue v = said(t);
    double a = (1 - .45 * odd) * std::exp(k ? .03 * g.g() : 0), at = (t + (.12 * odd + (k ? .002 * rough * g.g() : 0)) * per) * SR8;
    for (int i = 0; i < 6; i++) if (v.a[i] > -70) { double tau = 1 / (PI * v.b[i]), q = a * db(v.a[i]);
      if (v.f[i] < 320) ring(core.data(), N, at, {v.f[i], tau, q, 0, 2e-4}, 1, SR8); else for (int c = 0; c < 2; c++) ring(x[c].data(), N, at * (c ? 1 - w : 1 + w) + 10 * gs[c].u(), {v.f[i] * (1 + .006 * gs[c].g()), tau, q * std::exp(.1 * gs[c].g()), 0, 2e-4}, 1, SR8); }
    for (int c = 0; c < 2; c++) ring(x[c].data(), N, at * (c ? 1 - w : 1 + w), {4200, 1 / 9000., .5 * a, 0, 3e-5}, 1, SR8);                                          // a click per pulse
    for (int m = int(6 * e * (1 + 5 * std::exp(-t / .012)) + g.u()); m > 0; m--) { double r = .00024 * std::pow(3.6, g.u()), p = g.b(), q = .05 * a * std::sqrt(r / .0005) * (.4 + g.u()), z = at - std::log(1 - g.u()) * .10 * std::min(per, .02) * SR8, tau = 1 / (.13 / r + .0072 * std::pow(r, -1.5));
      for (int c = 0; c < 2; c++) ring(sp[c].data(), N, z, {3.26 / r, tau, q * (c ? std::sin((p + 1) * PI / 4) : std::cos((p + 1) * PI / 4)), 0, 4e-5}, 1, SR8); } }                                          // spray
  { double ph = 0; for (long i = 0; i < N; i++) { double f = f0(i / SR8), a = y.drops.empty() ? .2 * smooth(30, 60, f) : 0; core[i] += float(a * (std::sin(ph) + .5 * std::sin(2 * ph))); ph += TAU * f / SR8; } }
  St o; for (int c = 0; c < 2; c++) {                                  // fold, the mouth once more, brighter, and teeth
    V& v = x[c]; Svf f[6]; double q[6] = {}, dr = 0; for (long i = 0; i < N; i++) { double t = i / SR8; if (i % 64 == 0) { Tongue p = said(t); dr = 2.29 * (.6 + .4 * E(t + .001)); for (int k = 0; k < 6; k++) { f[k].set(p.f[k] * (k ? 1 + (c ? 4 : -4) * w : 1), p.f[k] / p.b[k] * .8, SR8); q[k] = p.a[k] < -70 ? 0 : .8 * db(p.a[k] * .5 + 5 * std::max(0., std::log2(p.f[k] / 500))); } }
      double s = std::sin(dr * (v[i] + core[i]) + .35) - std::sin(.35), z = .2 * s; for (int k = 0; k < 6; k++) { f[k](s); z += q[k] * f[k].bp * f[k].k; } v[i] = float(std::tanh(1.3 * z) + sp[c][i]); }
    o[c] = down8(v); }
  run(o, Lr4(95, true)); level(o, .7);
  { St lo = o, hi = o, z = St(int(n)); run(lo, Lr4(280, false)); run(hi, Lr4(280, true)); for (int c = 0; c < 2; c++) for (int i = 0; i < n; i++) { double u = std::pow(clamp(double(i) / n, 0, 1), .6), d = .0009 * std::pow(.0022 / .0009, real ? u : 1 - u) * SR * (c ? 1.04 : .96), p = i - d; int k = int(std::floor(p)); double a = 0, b = 0; if (k > 0) { a = mix(hi[c][k], hi[c][k + 1], p - k); b = z[c][k] + (k + 1 < i ? (z[c][k + 1] - z[c][k]) * (p - k) : 0); } z[c][i] = float(hi[c][i] - .3 * (.6 * a + .4 * b)); }
    o = lo; add(o, z, 0); }                                            // its mirror image in the water: a comb that moves
  { double e = 1e-12, u = 1e-12; for (int i = 0; i < n; i++) { double q = E(double(i) / SR); q *= q; e += q * .5 * (o.l[i] * o.l[i] + o.r[i] * o.r[i]); u += q; } scale(o, db(-9) / std::sqrt(e / u)); }
  for (int i = 0; i < n; i++) { double t = double(i) / SR; float e = float(E(t) * (1 + .5 * std::exp(-t / .020)) * (y.drops.empty() ? 1 : mix(1, std::exp(-(t - (std::upper_bound(when.begin(), when.end(), t) == when.begin() ? 0 : *(std::upper_bound(when.begin(), when.end(), t) - 1))) / .11), smooth(.014, .050, gap(t))))); o.l[i] *= e; o.r[i] *= e; }
  for (int c = 0; c < 2; c++) { run(o[c], Bq::bell(290, 1.1, -3)); at8(o[c], [](double v) { v *= 1.5; double a = std::abs(v); return .62 * (a <= .35 ? v : std::copysign(.35 + .65 * std::tanh((a - .35) / .65), v)); }); }
  if (!real) { const long M = std::min(N, long(.06 * SR8)); Rng q(seed); V z[2] = {V(M), V(M)}; for (int k = 0; k < 260; k++) { double t = k < 90 ? .003 * q.u() : .003 - .014 * std::log(1 - q.u()), f = 2300 * std::pow(3.2, q.u()); ring(z[k & 1].data(), M, t * SR8, {f, 1 / 1500., .26 * q.g(), 0, 3e-5}, 1, SR8); }
    for (int c = 0; c < 2; c++) add(o[c], down8(z[c]), 0); }           // a burst, then breath
  scale(o, y.vel); fadeEnd(o, 2.5); return o; }

std::vector<double> melt(double f, double steady, double slow, const std::vector<double>& drops, double wind, double end) {
  const double S = double(S16) / SR, first = drops.empty() ? slow + 1 : drops[0], fEnd = 1 / ((first - slow) * S); std::vector<double> v; double t = 0;
  while (t < slow * S) { v.push_back(t); double u = clamp((t / S - steady) / (slow - steady), 0, 1); t += 1 / (f * (1 + .5 * std::exp(-t / .010)) * std::pow(fEnd / f, u * u * (3 - 2 * u))); }
  const double k = slow * S / t; for (double& q : v) q *= k / S; v.push_back(slow); for (double q : drops) v.push_back(q);   // stretched a little, so that the last one lands on `slow`
  if (wind > 0) { const double f0 = 1 / ((wind - (drops.empty() ? slow : drops.back())) * S), T = (end - wind) * S; for (t = 0; t < T - .002;) { v.push_back(wind + t / S); t += 1 / (f0 * std::pow(f / f0, std::pow(t / T, 1.25))); } }
  return v; }
St growl(const Syl& y, uint64_t seed) {
  if (!y.word.empty()) return speak(y, seed);
  long n = std::lround(y.len * S16); const double T = double(n) / SR; static const double PU = knob("PUNCH", 1.3), SINK = knob("SINK", .20);
  auto punch = [](double t) { return 1 + PU * std::exp(-t / .009); };
  auto fall = [&](double t) { double u = t / T; return y.rise ? .80 + .20 * smooth(0, .7, u) : 1 - SINK * smooth(.45, 1.05, u); };   // an animal's voice sinks and breaks as it runs out of air; the tones under it stay in tune
  Throat o; o.shade = y.shade; o.in = y.in; o.on = y.c; o.late = 0; if (y.rise) o.wind *= 3; for (double s : y.drops) o.times.push_back(s * S16 / SR); if (!y.drops.empty()) { o.flat = .4; o.uni = 0; }
  const Vowel v0 = vowel(y.v0), v1 = vowel(y.v1), vc = consonant(y.c, v0, o.size), mid = vowel('O');
  Mouth mouth = [&](double t) { Vowel v = blend(mid, blend(v0, v1, smooth(0, .85, t / T)), y.talk); return y.c == '-' ? v : blend(v, vc, .43 * std::exp(-t / .018)); };
  auto last = [&](double t) { return size_t(std::upper_bound(o.times.begin(), o.times.end(), t) - o.times.begin()); };
  Fn rate = [&](double t) { return y.f * punch(t) * fall(t) * (y.rate1 ? glide(y.rate, y.rate1, std::pow(t / T, 1.3)) : y.rate); }, low = [&](double t) { return y.f * punch(t); }, env = [&](double t) { return y.vel * y.env(t); };
  if (!o.times.empty()) env = [&](double t) { size_t i = last(t); double st = i ? t - o.times[i - 1] : 0, gap = i && i < o.times.size() ? o.times[i] - o.times[i - 1] : .2; return y.vel * y.env(t) * mix(1, std::exp(-st / .10) * (1 - std::exp(-st / .0006)), smooth(.014, .050, gap)); };
  St x = throat(n, rate, low, env, mouth, o, seed); fadeEnd(x, 2.5); return x; }

// ================================================================ voices
static Vowel sung(char c) { return [&] { Vowel v = vowel(c); for (double& f : v.f) f *= .86 / .3; return v; }(); }   // a deep man
St voice(const std::vector<Note>& notes, double seconds, uint64_t seed, char v0, char v1, double attack) {
  int n = int(seconds * SR); St y(n); Rng r(seed), nr(seed + 1); double t = notes[0].t, f = notes[0].f, drift = 0, vib = 0, e = 0, was = 0, cp = 0; V br(n), chest(n); int k = 0;
  while (t < seconds) {
    size_t j = 0; while (j + 1 < notes.size() && t >= notes[j + 1].t - .02) j++; const Note& q = notes[j]; double a = std::max(0., t - q.t), left = q.t + q.dur - t;
    bool last = j + 1 == notes.size() || notes[j + 1].t > q.t + q.dur + .05;   // every note swells and sinks, the last one only grows; between notes the breath goes on
    double want = q.vel * (left > 0 ? 1 - .62 * (1 - (last ? clamp(a / q.dur, 0, 1) : std::pow(std::sin(PI * clamp((a + .06) / (q.dur + .12), 0, 1)), .55))) : last ? .38 * std::exp(left / .45) : .38);
    was = e; e += (want - e) * (1 - std::exp(-1 / (f * (j ? .060 : attack)))); if (last && left < -4) break;
    drift += (r.g() * .6 - drift) * .02; vib += TAU * 5.1 * (1 + .04 * r.b()) / f; double cents = -23 * std::exp(-a / .035) + 9 * smooth(.5, 1.1, a) * std::sin(vib) + 4 * drift;
    double goal = q.f * std::pow(2., cents / 1200); f *= std::pow(goal / f, 1 - std::exp(-1 / (f * .024)));
    Vowel v = blend(sung(v0), sung(v1), e); static const double A[5] = {0, -6, -14.5, -16.5, -26}, BW[5] = {46, 70, 90, 110, 140};
    double g = e * (1 + (.02 + .10 * q.rough) * r.g()) * (k & 1 ? .92 - q.rough * smooth(.15, .7, a) : 1), at = (t + (.003 + .01 * q.rough) / f * r.g() + (k & 1 ? .08 * q.rough / f : 0)) * SR, dark = -10 * (1 - e);
    for (int i = 0; i < 5; i++) { double fi = v.f[i]; if (i == 1) fi = f * std::round(fi / f); Ring o{fi, 1 / (PI * BW[i]), db(A[i] + (i ? dark : 0)), 0, i > 1 ? 4e-4 : 1.4e-3}; ring(y.l.data(), n, at, o, g); o.ph = i > 1 ? .5 : 0; ring(y.r.data(), n, at, o, g); }
    long c0 = long(t * SR), c1 = std::min<long>(n, long((t + 1 / f) * SR));   // the fundamental, or the melody drowns in the vowel
    for (long i = c0; i < c1; i++) { double x = mix(was, e, double(i - c0) / std::max(1l, c1 - c0)); chest[i] = float(x * (.55 * std::sin(cp) + .16 * std::sin(2 * cp + .5) + .45 * q.rough * (f > 150) * smooth(.15, .7, a) * std::sin(cp / 2))); cp += TAU * f / SR; }
    long i0 = long(at); for (long i = std::max(0l, i0); i < std::min<long>(n, i0 + long(SR / f)); i++) br[i] += float(nr.b() * (g + .5 * std::abs(e - was) * 20) * (.35 + .65 * std::exp(-(i - i0) / (.002 * SR))));
    t += 1 / f; k++; }
  Svf p, b2; p.set(sung(v1).f[1], 3); b2.set(2300, 1.6); Bq lp = Bq::lp(6000, .7); for (int i = 0; i < n; i++) { double q = lp(br[i]); p(q); b2(q); float h = float(p.bp * .11 + b2.bp * .05 + chest[i]); y.l[i] += h; y.r[i] += h; } return norm(y); }

St choir(const std::vector<Sung>& m, double seconds, int men, uint64_t seed, double hoarse, double size) {   // every man for himself: a breath, a jump up into the note, an open mouth, the voice falls as the air runs out
  const double S = double(S16) / SR; const int n = int(seconds * SR); std::vector<St> all(men);
  par(men, [&](int j) {
    Rng r(seed * 131 + j * 7 + 1), q(seed * 17 + j + 90); const double cents = r.in(-35, 35), z = size * r.in(.93, 1.08), pan = j ? r.in(-.9, .9) : 0; V x(n), br(n), ts(n);
    for (auto& e : m) {
      const bool word = e.v0 == 'R' || e.v0 == 'T'; const double t0 = e.s * S + r.in(0, .035), T = e.len * S * r.in(.92, 1), h = word ? .004 : .045 * r.in(.7, 1.3), rate = r.in(4.6, 5.6), ph = r.u() * TAU, f0 = hz(e.note); double t = h, z1 = 0; bool odd = false;
      const Vowel va = word ? Vowel{} : vowel(e.v0, z), vb = word ? Vowel{} : vowel(e.v1, z);
      auto mouth = [&](double t) { Vowel v; if (!word) v = blend(va, vb, smooth(.1, .8, t / T)); else { Tongue w = spoken(e.v0 == 'R', t, std::min(T, .6), z); for (int i = 0; i < NF; i++) { const int k = std::min(i, 5); v.f[i] = w.f[k] * (i > 5 ? 1.2 : 1); v.b[i] = w.b[k]; v.a[i] = w.a[k]; } } v.f[0] *= 1.12; return v; };
      while (t < T) {
        const double u = t / T, c = cents - 330 * std::exp(-(t - h) / .028) - 350 * std::pow(u, 5) + 22 * smooth(.25, .6, t) * std::sin(TAU * rate * t + ph); z1 = .8 * z1 + .6 * q.g(); const double f = f0 * std::pow(2., c / 1200) * (1 + hoarse * .012 * z1); const Vowel v = mouth(t);
        const double g = e.vel * std::min(1., (t - h) / .012 + .2) * (1 - smooth(.72, 1, u)) * (1 - .35 * u) * (odd ? 1 - hoarse * .4 : 1) * (1 + .06 * q.g()), at = (t0 + t + (odd ? hoarse * .05 / f : 0)) * SR; static const double A[7] = {0, -4, -9, -10, -14, -22, -28};
        for (int i = 0; i < NF; i++) ring(x.data(), n, at, {v.f[i] * (1 + .01 * q.b()) * (i == 0 && !word ? ::mix(.8, 1, smooth(h, h + .05, t)) : 1), 1 / (PI * v.b[i] * 1.15), db((word ? v.a[i] + (i > 1 ? 5 : 0) : A[i]) - (i ? 5 * u : 0)), 0, i > 1 ? 1e-4 : 4e-4}, g);
        for (long k = std::max(0l, long(at)); k < std::min<long>(n, long(at + SR / f)); k++) br[k] += float(q.b() * .5 * hoarse * g * (.3 + .7 * std::exp(-(k - at) / (.0016 * SR)))); t += 1 / f; odd = !odd; }
      if (!word) for (long k = std::max(0l, long(t0 * SR)); k < std::min<long>(n, long((t0 + h * 1.6) * SR)); k++) { double u = (double(k) / SR - t0) / h; br[k] += float(q.b() * .8 * hoarse * e.vel * std::min(1., u * 2) * (u < 1 ? 1 : std::max(0., 1 - (u - 1) / .6))); }   // h
      if (e.v0 == 'T') for (long k = std::max(0l, long(t0 * SR)); k < std::min<long>(n, long((t0 + .07) * SR)); k++) { double u = double(k) / SR - t0; ts[k] += float(q.b() * 1.6 * e.vel * (std::exp(-u / .004) + .45 * std::exp(-u / .022))); } }
    Svf f1, f2, f3, f4; f1.set(1150 * z, 2.2); f2.set(2600 * z, 2.5); f3.set(4200, 1); f4.set(4600, .8); for (int i = 0; i < n; i++) { f1(br[i]); f2(br[i]); f3(br[i]); f4(ts[i]); x[i] += float(.9 * f1.bp + .7 * f2.bp + .35 * f3.bp + f4.bp); }
    run(x, Bq::hp(110, .7)); all[j] = St(n); add(all[j], St(norm(x)), 0, 1, pan); });
  St y(n); for (auto& q : all) add(y, q, 0, 1 / std::sqrt(double(men))); const long end = std::lround((m.back().s + m.back().len) * S16); for (int c = 0; c < 2; c++) { at8(y[c], [](double v) { return std::tanh(v); }); for (long i = std::max(0l, end - 240); i < n; i++) y[c][i] *= float(i < end ? (end - i) / 240. : 0); } return norm(y); }

St breath(double T, bool in, uint64_t seed) {
  St o(int(T * SR)); const int n = o.n();
  for (int c = 0; c < 2; c++) {
    Rng r(seed + c); Svf f[5], chest, air; double ph = 0, flut = 0, next = 0; static const double q[5] = {5, 7, 8, 8, 6}, g[5] = {1, .8, .62, .5, .34};
    for (int i = 0; i < n; i++) {
      double t = double(i) / SR, p = t / T, u = in ? p : std::pow(1 - p, 1.5);
      if (i % 32 == 0) { Vowel v = u < .55 ? blend(vowel('u', .8), vowel('o', .8), u / .55) : blend(vowel('o', .8), vowel('A', .85), smooth(.55, 1, u)); for (int j = 0; j < 5; j++) f[j].set(v.f[j], q[j]); chest.set(150 * std::pow(2.4, u), 3.5); air.set(2500 + 5000 * u, .7); }
      if (i % 700 == 0) next = r.b(); flut += .004 * (next - flut);
      ph += (in ? 19 * std::pow(3.4, u) : 7 * std::pow(6., u)) * (1 + .25 * flut) / SR; ph -= std::floor(ph);
      double w = r.g() * (.45 + .9 * std::exp(-5.5 * ph)), y = 0; for (int j = 0; j < 5; j++) { f[j](w); y += g[j] * f[j].bp * f[j].k; } chest(w); air(w); y += 1.1 * chest.bp * chest.k + .10 * u * air.hp;
      o[c][i] = float(std::tanh(1.3 * y * (1 + .5 * flut)) * (in ? std::pow(u, 1.7) * (1 - std::exp(-t / .05)) : u * smooth(0, .12, t))); } }
  for (int i = 0; i < n; i++) { float m = .5f * (o.l[i] + o.r[i]); o.l[i] = .62f * o.l[i] + .55f * m; o.r[i] = .62f * o.r[i] + .55f * m; } run(o, Bq::hp(110, .7)); return norm(o); }

// ================================================================ the low end
Low lows(int n, const std::vector<Hit>& kicks, const Fn& note, const Fn& amp) {
  size_t N = size_t(n) * OS; V k(N), s(N); double ph = 0, f = note(0); size_t j = 0; double tk = -1, vk = 0;
  for (size_t i = 0; i < N; i++) {
    double t = i / SR8; f += (note(t) - f) * (1 - std::exp(-1 / (.006 * SR8)));
    if (j < kicks.size() && t >= kicks[j].t) { tk = kicks[j].t; vk = kicks[j].vel; ph = 0; f = note(t); j++; }
    double q = t - tk, sw = tk < 0 ? 0 : (175 * std::exp(-q / .030) + 240 * std::exp(-q / .009) + 1900 * std::exp(-q / .0019)) * (.6 + .4 * vk), hold = .024 + .02 * vk, A = tk < 0 ? 0 : vk * (q < hold ? 1 : std::exp(-(q - hold) / (.040 + .040 * vk)));
    ph += TAU * (f + sw) / SR8; double o = std::sin(ph); k[i] = float(std::tanh((1.2 + 1.5 * vk) * A * o + .12 * A) - std::tanh(.12 * A));
    double nx = j < kicks.size() ? kicks[j].t - t : 9, g = (tk < 0 ? 1 : smooth(.070, .135, q)) * smooth(0, .006, nx);
    s[i] = float((std::tanh(1.5 * o) + .06 * std::sin(2 * ph)) * amp(t) * g); }
  Low y; y.kick = down8(k); y.sub = down8(s); return y; }
V knock(double vel, uint64_t seed, double click) {
  int n = SR / 5; V y(n); Rng r(seed);
  static const double M[10][3] = {{118, 24, -4}, {203, 19, -3}, {296, 15, -6}, {437, 11, -7}, {631, 8, -8}, {924, 6, -8}, {1370, 4.4, -9}, {1910, 3.2, -10}, {2740, 2.4, -11}, {4180, 1.6, -13}};
  for (auto& m : M) { double f = m[0] * (1 + .01 * r.b()), a = db(m[2] + 1.5 * r.b()); ring(y.data(), n, 0, {f, m[1] / 1000, a, r.b() * .4, 1.2e-4, .05, .01}, vel); }
  Svf c1, c2, c3; c1.set(3300, 2.2); c2.set(5600, 2); c3.set(1500, 1.4);   // three clicks in one: 1.5, 3.3 and 5.6 kHz
  for (int i = 0; i < 700; i++) { const double t = double(i) / SR, w = r.b(); c1(w * std::exp(-t / .0011)); c2(w * std::exp(-t / .0007)); c3(w * std::exp(-t / .0024)); y[i] += float(click * vel * (3.4 * c1.bp + 2.6 * c2.bp + 1.3 * c3.bp)); } return norm(y, vel); }
St boom(double seconds, uint64_t seed, double dark) {
  int n = int(seconds * SR); V x(size_t(n) * OS); double ph = 0; for (size_t i = 0; i < x.size(); i++) { double t = i / SR8; ph += TAU * (hz("F1") + 18.3 * std::exp(-t / .08) + 700 * std::exp(-t / .003)) / SR8; x[i] = float(std::tanh(1.8 * std::sin(ph) * std::exp(-t * 6.91 / 3.4))); }
  St y(down8(x)); add(y, norm(strike(gate(), std::min(2.5, seconds), seed, dark)), 0, .32); fadeEnd(y, std::min(800., seconds * 250)); return y; }

// ================================================================ drums and small things
V snare(double vel, uint64_t seed) {
  int n = int(.24 * SR); long N = long(n) * OS; V x(N), z(N); Rng r(seed);
  static const double B[3][3] = {{174.7, 44, 1}, {279, 30, .55}, {437, 21, .40}};
  for (auto& b : B) ring(x.data(), N, 0, {b[0] * (1 + .004 * r.b()), b[1] / 1000, b[2], 0, 1e-4, .6, .011}, .8, SR8);
  for (int i = 0; i < 30; i++) { double f = 520 * std::pow(12., (i + r.u()) / 30), a = .20 * r.in(.6, 1), p = r.u() * TAU, t0 = r.u() * .0008 * SR8; ring(x.data(), N, t0, {f, .022 * std::pow(520 / f, .45), a, p, 6e-5}, 1, SR8); }
  double q = 0, lump = 1; for (long i = 0; i < N; i++) { double t = i / SR8, e = .55 * std::exp(-t / .058); for (double c : {0., .0065, .0128}) if (t >= c) e += (c ? .7 : 1.5) * std::exp(-(t - c) / .0019); if (i % 700 == 0) lump = r.in(.55, 1.25); q += (r.b() - q) * .5; z[i] = float(q * e * 2.6 * (t < .02 ? 1 : lump)); }   // lump: rubble, not hiss
  Bq h1 = Bq::hp(950, .7, SR8), l1 = Bq::lp(15000, .6, SR8), pk = Bq::shelf(3000, 5, true, SR8); double g = 1.1 + 1.2 * vel;
  for (long i = 0; i < N; i++) x[i] = float(std::tanh(g * (x[i] + pk(l1(h1(z[i]))))));
  // the front: splinters and a hiss in three strokes, over before the body has begun to ring
  V fr(N); for (int k = 0; k < 90; k++) { static const double at[3] = {0, .0065, .0128}, ag[3] = {1, .45, .6}; const int h = k % 3; const double u = r.u(); ring(fr.data(), N, at[h] * SR8, {1500 * std::pow(5.5, u), .0004 + .0035 * r.u() * r.u() * (1.2 - u), .30 * ag[h] * (.3 + r.u()), r.u() * TAU, 2e-5}, 1, SR8); }
  Bq fh = Bq::hp(1700, .8, SR8), fb = Bq::bell(3600, .7, 5, SR8), fl = Bq::lp(14000, .7, SR8);
  for (long i = 0; i < std::min(N, long(.06 * SR8)); i++) { const double t = i / SR8; double e = 1.9 * std::exp(-t / .0022); for (double c : {.0065, .0128}) if (t >= c) e += .8 * std::exp(-(t - c) / .0022); x[i] += float(std::tanh(1.4 * (fr[i] + e * fl(fb(fh(r.b())))))); }
  V y = down8(x); for (int i = 0; i < n; i++) y[i] *= float(1 - smooth(.150, .19, double(i) / SR)); return norm(y, vel); }
St strike(const std::vector<Mode>& m, double seconds, uint64_t seed, double hard) {
  int n = int(seconds * SR); St y(n); Rng r(seed); for (auto& q : m) { double a = q.a / std::sqrt(1 + std::pow(q.f / (400 + 9000 * hard), 2)), p = r.u() * .5; Ring g{q.f, q.tau, a, p, 8e-5 + 4e-4 * (1 - hard)};
    ring(y.l.data(), n, 0, g, std::cos((q.pan + 1) * PI / 4) * 1.414); g.ph += q.pan * .8; ring(y.r.data(), n, 0, g, std::sin((q.pan + 1) * PI / 4) * 1.414); } return y; }
St drops(double seconds, int count, double r0, double r1, double pw, double decay, uint64_t seed, double spread) {
  int n = int(seconds * SR); St y(n); Rng r(seed); for (int i = 0; i < count; i++) {
    double a = std::pow(r0, 1 - pw), b = std::pow(r1, 1 - pw), mm = std::pow(a + (b - a) * r.u(), 1 / (1 - pw)), R = mm / 1000;
    double t = -decay * std::log(1 - r.u() * (1 - std::exp(-seconds / decay))), f = 3.26 / R, d = .13 / R + .0072 * std::pow(R, -1.5), g = std::pow(mm / r1, 1.5) * r.in(.4, 1), p = spread * r.b(), wd = r.in(-.0004, .0004) * spread;
    Ring q{f, 1 / d, g, 0, 1e-4, .015, .03}; ring(y.l.data(), n, t * SR, q, std::cos((p + 1) * PI / 4) * 1.414); ring(y.r.data(), n, (t + std::abs(wd)) * SR, q, std::sin((p + 1) * PI / 4) * 1.414); } return y; }
St hat(double tau, double vel, uint64_t seed) {                      // two dozen crowded modes, so no line stands out, a crackle of tiny drops, a breath of air
  int n = int(std::min(.5, tau * 7 + .02) * SR); St y(n); Rng r(seed), fix(99); double t0 = 1 + .03 * r.b();
  for (int i = 0; i < 26; i++) { double f = 4700 * std::pow(3.2, (i + .9 * fix.u()) / 26) * t0, pan = .8 * r.b(), d = tau * r.in(.35, .8) * std::pow(6000 / f, .3), a = .05 * r.in(.4, 1); Ring g{f, d, a, r.u() * TAU, 5e-5}; ring(y.l.data(), n, 0, g, 1 - .5 * pan); g.ph += pan; ring(y.r.data(), n, 0, g, 1 + .5 * pan); }
  for (int i = 0; i < 18; i++) { double f = 4500 * std::pow(3., r.u()), pan = r.b(), t = r.u() * r.u() * tau * 1.6; Ring g{f, .0002 + .0005 * r.u(), .26, 0, 3e-5}; ring(y.l.data(), n, t * SR, g, 1 - pan * .8); ring(y.r.data(), n, t * SR, g, 1 + pan * .8); }
  for (int c = 0; c < 2; c++) { Rng q(seed * 3 + c); Bq h = Bq::hp(6900, .7); for (int i = 0; i < n; i++) { double t = double(i) / SR; y[c][i] += float(h(q.b()) * .5 * (std::exp(-t / tau) + .8 * std::exp(-t / .0014)) * (1 - std::exp(-t / 5e-5))); }
    Lr4 k(4900, true); Bq l = Bq::lp(9000 + 8000 * vel, .7); for (auto& a : y[c]) a = float(l(k(a))); }
  fadeEnd(y, 3); return norm(y, vel); }
St splash(double vel, uint64_t seed) {
  int n = int(.13 * SR); St y(n); Rng r(seed); for (int i = 0; i < 60; i++) { double u = r.u(), t = .026 * u * u, f = 1700 * std::pow(5.5, r.u()), g = std::pow(r.u(), 1.2) * std::exp(-t / .012), p = r.b(), d = r.in(.8, 1.6) / f; Ring o{f, d, g, r.u() * TAU, 3e-5}; ring(y.l.data(), n, t * SR, o, 1 - .7 * p); ring(y.r.data(), n, (t + 2e-4 * p) * SR, o, 1 + .7 * p); }
  for (int c = 0; c < 2; c++) { Rng q(seed * 3 + c); Bq h = Bq::hp(3200, .7), l = Bq::lp(12500, .7); for (int i = 0; i < n - 1; i++) y[c][i] += float(l(h(q.b())) * .8 * (std::exp(-i / (.0013 * SR)) + .30 * std::exp(-i / (.014 * SR)))); run(y[c], Lr4(1100, true)); }
  fadeEnd(y, 4); return norm(y, vel); }
St ghost(double vel, uint64_t seed) {                                // stone below, a breath of snare above, never the same twice
  auto m = slab(); for (auto& k : m) { k.f *= 1.9 + .25 * (seed % 3); k.tau *= .55; } St y = norm(strike(m, .13, seed, .45 + vel)); V sn(snare(.25 + vel, seed + 7)); sn.resize(y.n()); run(sn, Lr4(700, true));
  for (int i = 0; i < y.n(); i++) { sn[i] *= float(std::exp(-i / (.030 * SR))); y.l[i] = .55f * y.l[i] + .9f * sn[i]; y.r[i] = .55f * y.r[i] + .9f * sn[i]; } run(y, Lr4(210, true)); fadeEnd(y, 5); return norm(y); }
St grit(double seconds, double decay, uint64_t seed, double f0, double f1) {
  int n = int(seconds * SR); St y(n); Rng r(seed); double t = .004; while (t < seconds) { t += -std::log(1 - r.u()) * .0011 * std::exp(t / decay); double g = std::pow(r.u(), 2.5), p = r.b(), f = f0 * std::pow(f1 / f0, r.u()), d = (.7 + 3 * r.u() * r.u()) / f; Ring q{f, d, g, r.u() * TAU, 3e-5};
    ring(y.l.data(), n, t * SR, q, 1 - .8 * p); ring(y.r.data(), n, t * SR, q, 1 + .8 * p); } fadeEnd(y, 5); return norm(y); }
St rain(double seconds, uint64_t seed) {                             // grains you can almost tell apart, coloured by the sheet they hit
  int n = int(seconds * SR); St y(n), ir(int(.09 * SR)); Rng r(seed); double t = 0; while (t < seconds) { t += -std::log(1 - r.u()) / 2600; double g = std::pow(r.u(), 4), p = r.b(), f = 3400 * std::pow(4.4, r.u()), d = .0003 + .0016 * r.u() * r.u(); Ring q{f, d, g, r.u() * TAU, 3e-5};
    ring(y.l.data(), n, t * SR, q, 1 - .9 * p); ring(y.r.data(), n, t * SR, q, 1 + .9 * p); }
  for (int c = 0; c < 2; c++) for (int i = 0; i < 90; i++) { double f = 2900 * std::pow(4.6, (i + r.u()) / 90), d = .006 + .030 * r.u() * r.u(), a = r.in(.3, 1) * std::pow(f / 5000, -.3); ring(ir[c].data(), ir.n(), 0, {f * (1 + .004 * c), d, a, r.u() * TAU, 5e-5}); }
  St w = convolve(y, ir, n); scale(w, rms(y.l) / rms(w.l) * .5); add(y, w, 0); for (int c = 0; c < 2; c++) { run(y[c], Lr4(4200, true)); run(y[c], Bq::lp(14500, .7)); } return norm(y); }
// A drop falls into deep water: the tap of the surface, 15 ms later the bubble, which climbs a little as it rises, a dull push of the water below, and the spray that falls back. Its pitch sits in the middle
St plink(double f, uint64_t seed) {
  const double r = 3.26 / f, dl = .13 / r + .0072 * std::pow(r, -1.5), xi = .018, lag = .015; St o(int(.45 * SR)); V x(o.n()); Rng g(seed + uint64_t(f)); Svf t1, t2; t1.set(2900, 1.2); t2.set(6400, 1);
  for (int i = 0; i < o.n(); i++) {
    double t0 = double(i) / SR, t = std::max(0., t0 - lag), on = 1 - std::exp(-t / .00025), w = TAU * (t + xi * dl * t * t / 2 * std::min(1., 1.2 / (1 + dl * t * .6))), n = g.b() * std::exp(-t0 / .0009); t1(n); t2(n);
    x[i] = float(on * (std::exp(-dl * t) * std::sin(f * w) + .16 * std::exp(-2.6 * dl * t) * std::sin(2.32 * f * w) + .05 * std::exp(-5 * dl * t) * std::sin(4.17 * f * w))
      + .5 * (n * .4 + 3 * t1.bp * t1.k + 2.4 * t2.bp * t2.k) + .3 * std::sin(TAU * hz("F2") * t) * std::sin(PI * std::min(1., t / .06)) * (t < .06)); }
  add(o, St(x), 0);
  for (int k = 0; k < 9; k++) { double u = g.u(), t = lag + .012 + .13 * u, q = f * (2.3 + 6 * g.u()), pan = g.b() * .8, a = .25 * std::pow(g.u(), 1.3) * (1 - .6 * u), d = PI * 2.2 * q / 740 * 16;
    for (int c = 0; c < 2; c++) { double at = t + (c ? .0002 * pan : 0), z = a * (c ? std::sin((pan + 1) * PI / 4) : std::cos((pan + 1) * PI / 4)); for (int i = int(at * SR) + 1; i < o.n() && (i / double(SR) - at) * d < 9; i++) { double v = i / double(SR) - at; o[c][i] += float(z * std::exp(-d * v) * (1 - std::exp(-v / .00012)) * std::sin(TAU * q * (v + 4.5 * v * v))); } } }
  fadeEnd(o, 50); return norm(o); }

const std::vector<Mode>& slab() {
  static const std::vector<Mode> m = [] { std::vector<Mode> v; Rng r(5); for (int i = 0; i < 26; i++) { double f = 138 * std::pow(38., (i + .6 * r.u()) / 26), a = std::pow(f / 138, -.25) * r.in(.5, 1); v.push_back({f, .034 * std::pow(138 / f, .42), a, .5 * r.b()}); } return v; }(); return m; }
const std::vector<Mode>& gate() {                                    // low modes tuned to the scale, a hundred more above
  static const std::vector<Mode> m = [] { std::vector<Mode> v; Rng r(8); for (const char* q : {"F1", "C2", "F2", "Gb2", "C3", "F3", "Gb3", "Bb3", "Db4", "F4"}) { double f = hz(q) * (1 + .002 * r.b()); v.push_back({f, 1.1 * std::pow(44 / hz(q), .28), std::pow(hz(q) / 44, -.35), .3 * r.b()}); }
    for (int i = 0; i < 130; i++) { double f = 380 * std::pow(20., (i + r.u()) / 130), a = .30 * std::pow(f / 380, -.30) * r.in(.3, 1); v.push_back({f, .55 * std::pow(380 / f, .55), a, r.b()}); } return v; }(); return m; }

static double saw(double p, double inc) { double u = p / (12 * inc); return u < 1 ? std::cos(PI * u) : 2 * p - 1; }   // a jump of 12 steps at 384 kHz: a perfect corner would alias again in the fold after it
St stab(const std::vector<double>& f, double ms, uint64_t seed) {
  int n = int((ms + 40) / 1000 * SR); long N = long(n) * OS; St o;
  for (int c = 0; c < 2; c++) {
    V x(N); Rng r(seed * 2 + c); for (double b : f) for (int k = 0; k < 2; k++) { double p = r.u(), inc = b * std::pow(2., (k ? 4 : -4) * (c ? 1.3 : 1) / 1200) / SR8, lp = 0; for (long i = 0; i < N; i++) { p += inc; if (p >= 1) p -= 1; lp += (saw(p, inc) - lp) * .35; x[i] += float(lp * .5 / std::sqrt(double(f.size()))); } }
    for (double b : f) for (double q : {2.76, 5.4, 8.93, 11.34}) { double h = b * q * (1 + .004 * r.b()); ring(x.data(), N, 0, {h, .05 / std::sqrt(q), .22, r.u() * TAU, 8e-5}, 1, SR8); }
    Svf s, s2; for (long i = 0; i < N; i++) { double t = i / SR8; if (i % 32 == 0) { double fc = 600 + 6800 * std::exp(-t / .034); s.set(fc, .9, SR8); s2.set(fc * 1.2, .6, SR8); } double w = std::sin(2.6 * std::tanh(1.1 * x[i]) + .3) - .29; s(w); s2(s.lp); x[i] = float(std::tanh(1.5 * s2.lp) * (1 - std::exp(-t / 4e-4)) * (1 - smooth(ms / 1000 - .004, ms / 1000, t))); }
    o[c] = down8(x); run(o[c], Lr4(230, true)); }
  return norm(o); }
St semantron(const std::vector<double>& f, double seconds, double vel, uint64_t seed, const std::vector<double>& turn) {   // free-bar modes, driven until the iron bends, choked on the grid
  int n = int(seconds * SR); long N = long(n) * OS; St o; static const double M[8][3] = {{1, .85, 1}, {2.756, .42, .62}, {5.404, .20, .42}, {8.933, .11, .26}, {13.34, .06, .16}, {.5, .5, .40}, {2.02, .5, .30}, {3.01, .3, .22}};   // ratio, s, level; the last three are the frame it hangs in: they give it pitch and weight
  for (int c = 0; c < 2; c++) {
    V x(N); Rng r(seed * 2 + c); for (size_t q = 0; q < f.size(); q++) for (auto& m : M) for (int k = 0; k < 2; k++) { double h = f[q] * m[0] * (1 + (k ? .0021 : -.0017) * (c ? 1.35 : 1)), d = m[1] * std::pow(200 / f[q], .3) * r.in(.8, 1.1), a = m[2] * .5 * r.in(.7, 1) / std::pow(double(f.size()), .7) / std::sqrt(1 + std::pow(h / (2500 + 6000 * vel), 2)); ring(x.data(), N, 0, {h, d, a, 1.2 + .5 * r.u() + (&m == M && q < turn.size() ? turn[q] : 0), 1e-4}, 1, SR8); }   // phase: a struck bar pushes the air hardest at once
    Svf cl; cl.set(2900, .8, SR8); for (long i = 0; i < std::min(N, long(.02 * SR8)); i++) { cl(r.b()); x[i] += float(cl.bp * 1.3 * vel * std::exp(-i / (.0024 * SR8))); }
    Lr4 hp(120, true, SR8); double g = 1.2 + 1.6 * vel; for (long i = 0; i < N; i++) { double t = i / SR8, d = std::tanh(g * x[i]), w = .72 * d + .28 * std::sin(3.2 * d + .3); x[i] = float(hp(w) * (1 - smooth(seconds - .005, seconds, t))); }
    o[c] = down8(x); }
  return norm(o, vel); }
St iron(const std::vector<double>& f, double seconds, double v, uint64_t seed, const std::vector<double>& turn) {
  St d = semantron(f, seconds, v, seed, turn); add(d, stab(f, 130, seed), 0, .3 * v); St w = norm(wet(d, walls('h', 0, 0), 260, std::min(int(seconds * SR), d.n()))); d.l.resize(w.n()); d.r.resize(w.n()); add(d, w, 0, .6 * v);
  double tau = 9. * S16 / SR * (seconds > 8. * S16 / SR ? 1.6 : 1); for (int c = 0; c < 2; c++) for (int i = 0; i < d.n(); i++) d[c][i] *= float(std::exp(-i / SR / tau)); fadeEnd(d, 4); return norm(d, v); }

// ================================================================ rooms
St wet(const St& x, const St& ir, double lowcut, int n) { St y = convolve(x, ir, n); if (lowcut > 0) run(y, Bq::hp(lowcut, .7)); return y; }
const St& hall(const std::string& name, double t60, double seconds, bool direct) {
  static std::mutex m; static std::map<std::string, std::unique_ptr<St>> c; std::lock_guard<std::mutex> g(m); auto& p = c[name + "/" + std::to_string(t60) + "/" + std::to_string(seconds) + (direct ? "d" : "")]; if (p) return *p;
  St raw = load("assets/acoustics/" + name + ".wav"); const int o = 16, n = std::min(int(seconds * SR), raw.n() - o); St y(n);   // the first arrival is at sample 16
  for (int ch = 0; ch < 2; ch++) for (int i = 0; i < n; i++) y[ch][i] = float(raw[ch][i + o] * std::pow(10., -3. * i / SR * std::max(0., 1 / t60 - 1 / 6.5)) * (direct ? 1 : clamp((i - 120) / 48., 0, 1)) * (n + o < raw.n() ? clamp(5 - 5. * i / n, 0, 1) : 1));
  p = std::make_unique<St>(std::move(y)); return *p; }
static St decay(double seconds, const double (&T)[9], const double (&A)[9], double stretch, uint64_t seed, double bright, double rise) {   // noise whose octaves die at their own speed
  static const double F[9] = {63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000}; const int n = int(seconds * SR); St y(n), z[9];
  par(9, [&](int b) { z[b] = St(n); Rng r(seed * 31 + b); for (int i = 0; i < n; i++) { double a = r.g(), c = b < 2 ? .8 * a + .6 * r.g() : r.g(); z[b].l[i] = float(a); z[b].r[i] = float(c); }
    eq(z[b], [&](double f) { double q = std::log2(std::max(f, 1.) / F[b]); return std::abs(q) >= 1 ? (b == 0 && q < 0 && q > -2 ? .7 : 0.) : std::cos(q * PI / 2); });
    double d = 6.91 / (T[b] * stretch), g = db(A[b] + bright * std::max(0, b - 4)); for (int i = 0; i < n; i++) { float e = float(g * std::exp(-d * i / SR) * (1 - std::exp(-i / (rise * SR)))); z[b].l[i] *= e; z[b].r[i] *= e; } });
  for (auto& q : z) add(y, q, 0); return y; }
St cistern(double seconds, double stretch, uint64_t seed, double bright) {
  St y = decay(seconds, {11, 11, 10, 8, 6.5, 4.5, 2.5, 1.2, .6}, {-5, -3, 0, 0, -1, -2.5, -5, -9, -15}, stretch, seed, bright, .035); const int n = y.n();
  Rng r(seed + 999); for (int i = 0; i < 70; i++) { double t = .009 + .11 * std::pow((i + r.u()) / 70, 1.6), g = 9 * std::pow(.009 / t, .8) * (r.u() < .5 ? -1 : 1), p = .9 * r.b(); int at = int(t * SR), w = 2 + int(26 * t / .12);
    for (int k = 0; k < w * 4; k++) { double e = g * std::exp(-double(k) / w) / w; if (at + k < n) { y.l[at + k] += float(e * std::cos((p + 1) * PI / 4) * 1.4); y.r[at + k] += float(e * std::sin((p + 1) * PI / 4) * 1.4); } } }
  double e = std::sqrt(rms(y.l) * rms(y.l) * n); scale(y, 1 / e); fadeEnd(y, 30); return y; }
St walls(char kind, double f, uint64_t seed) {
  // the hall between its columns: seventy single echoes that you can almost count, a thin haze behind them. A dense tail cut after two sixteenths is only a burst of noise
  if (kind == 'h') { static const St h = [] { St y = cistern(1.0, .42, 41, 1); scale(y, .3); Rng r(43); for (int i = 0; i < 70; i++) { double t = .0105 + .34 * std::pow((i + .8 * r.u()) / 70, 1.2), g = .55 * std::pow(.0105 / t, .25) * std::exp(-t / .20) * (r.u() < .5 ? -1 : 1), a = r.in(.6, 1), p = (i & 1 ? 1 : -1) * r.in(.2, 1); g *= a; int at = int(t * SR), w = 1 + int(9 * t / .3);
      for (int k = 0; k < w * 5 && at + k < y.n(); k++) { double e = g * std::exp(-double(k) / w) / w; y.l[at + k] += float(e * std::cos((p + 1) * PI / 4)); y.r[at + k] += float(e * std::sin((p + 1) * PI / 4)); } } return y; }(); return h; }
  int n = int(SR * (kind == 'c' ? .08 : .5)); St y(n); Rng r(seed);
  for (int c = 0; c < 2; c++) { V& o = y[c];
    if (kind == 'c') for (int i = 0; i < 90; i++) { double t = .0011 + .055 * std::pow(r.u(), 1.4); o[int(t * SR)] += float(r.b() * std::exp(-t / .013)); }
    if (kind == 'p') { double d = SR / f * (c ? 1.004 : .998) / 2, z = 0; V b(n); for (int i = 0; i < n; i++) { double q = i - d, v = i == 0 ? 1 : 0; if (q >= 1) { int j = int(q); z += (mix(b[j], b[j + 1], q - j) - z) * .45; v -= .90 * z; } b[i] = float(v); o[i] = float(i ? v : 0); } }
    if (kind == 'k') for (int k = 1; k * 1282 + 400 < n; k++) for (int j = 0; j < 7; j++) { int a = k * 1282 + int(r.u() * 24 * k); double g = std::pow(.80, k) * r.in(.4, 1) * ((k + c) % 2 ? 1 : .35) * (j & 1 ? -1 : 1); int w = 1 + k; for (int m = 0; m < w * 4; m++) if (a + m < n) o[a + m] += float(g * std::exp(-double(m) / w) / w); } }
  double e = rms(y.l) * std::sqrt(double(n)); scale(y, 1 / std::max(e, 1e-9)); fadeEnd(y, 5); return y; }
St room(const St& in, const Fn& size, double t60, const Fn& damp, uint64_t seed) {   // 16 delay lines, all scaled by size(t). Pitch in the room goes as 1 / size
  static const double MS[16] = {23.1, 26.9, 29.3, 33.7, 37.9, 41.3, 45.1, 49.7, 53.9, 58.3, 63.7, 68.9, 74.3, 81.1, 88.7, 96.1}; const int M = 1 << 13; int n = in.n(); St y(n); std::vector<V> d(16, V(M)); One lp[16]; Bq hp[16]; Rng r(seed); double sg[16], in1[16];
  for (int k = 0; k < 16; k++) { sg[k] = r.u() < .5 ? -1 : 1; in1[k] = r.u() < .5 ? -1 : 1; hp[k] = Bq::hp(45, .6); }
  double sz = size(0.); for (int i = 0; i < n; i++) {
    double t = double(i) / SR; sz += (size(t) - sz) * .02; double fc = i % 16 ? 0 : damp(t), o[16];
    for (int k = 0; k < 16; k++) { double D = clamp(MS[k] * sz * SR / 1000, 6, M - 8), p = i - D; long j = long(std::floor(p)); double x = p - j; auto q = [&](long a) { return a < 0 ? 0. : double(d[k][a & (M - 1)]); }; double a = q(j - 1), b = q(j), c = q(j + 1), e = q(j + 2);
      double c1 = (c - a) / 2, c2 = a - 2.5 * b + 2 * c - .5 * e, c3 = (e - a) / 2 + 1.5 * (b - c), v = ((c3 * x + c2) * x + c1) * x + b; if (fc) lp[k].set(fc); o[k] = lp[k](hp[k](v)) * std::pow(10., -3 * D / (t60 * SR)); }
    double l = 0, R = 0; for (int k = 0; k < 16; k++) (k & 1 ? R : l) += o[k] * sg[k]; y.l[i] = float(l * .35); y.r[i] = float(R * .35);
    for (int h = 1; h < 16; h *= 2) for (int a = 0; a < 16; a += 2 * h) for (int k = a; k < a + h; k++) { double u = o[k], v = o[k + h]; o[k] = u + v; o[k + h] = u - v; }
    for (int k = 0; k < 16; k++) d[k][i & (M - 1)] = float(o[k] * .25 + (k & 1 ? in.r[i] : in.l[i]) * in1[k]); }
  return y; }
St underwater(const St& x, double cut) {
  St y = x; const int n = x.n(); for (int c = 0; c < 2; c++) for (int k = 0; k < 4; k++) for (int i = 0; i < n; i++) { double d = (3 + 2 * k + .8 * std::sin(TAU * (.07 + .03 * k) * i / SR + k * 2 + c)) * SR / 1000, p = i - d; long j = long(std::floor(p)); if (j > 0) y[c][i] += float(.5 * mix(x[c][j], x[c][j + 1], p - j) * (k & 1 ? -1 : 1)); }
  run(y, Lr4(cut, false)); return y; }
St openAir(const St& x, double cut) {
  static const struct { int s16; double g, dull; } SLAP[4] = {{3, .5, 1}, {7, .25, .55}, {10, .125, .3}, {14, .06, .17}};   // left, right, left, right
  St y(x.n()); for (int k = 0; k < 4; k++) { auto& q = SLAP[k]; const int side = k & 1; V s = x[side]; run(s, Bq::lp(cut * q.dull, .6)); run(s, Bq::hp(180, .7)); add(y[side], s, long(q.s16) * S16, q.g); add(y[1 - side], s, long(q.s16) * S16 + 300, .25 * q.g); } return y; }
St deepSpace(const St& x, double t60) {
  static std::mutex m; static std::map<double, St> c; St* ir; { std::lock_guard<std::mutex> g(m); St& p = c[t60]; if (!p.n()) { p = decay(std::min(t60 * 1.1, 24.), {1, 1, 1, .9, .75, .55, .35, .2, .1}, {-6, -3, 0, 0, -1, -3, -7, -13, -20}, t60, 71, 0, .30); scale(p, 1 / std::sqrt(rms(p.l) * rms(p.l) * p.n())); fadeEnd(p, 400); } ir = &p; }
  return wet(x, *ir, 40); }
St ownHalls(const St& x, const std::vector<double>& starts, const St& ir, double back) {
  const int n = x.n(); std::vector<St> w(starts.size());
  par(int(starts.size()), [&](int i) { St s = x; const double a = i ? starts[i] : -1, b = i + 1 < int(starts.size()) ? starts[i + 1] : 1e9; for (int j = 0; j < n; j++) { double t = double(j) / SR; float g = float(smooth(-.02, .02, t - a) * (1 - smooth(-.02, .02, t - b))); s.l[j] *= g; s.r[j] *= g; }
    w[i] = wet(s, ir, 90); for (int j = 0; j < n; j++) { double t = double(j) / SR, d = 0; for (size_t q = i + 1; q < starts.size(); q++) d += smooth(.05, .40, t - starts[q]); float v = float(db(-back * d)); w[i].l[j] *= v; w[i].r[j] *= v; } });
  St y(n); for (auto& q : w) add(y, q, 0); lowMono(y, 180); return y; }
