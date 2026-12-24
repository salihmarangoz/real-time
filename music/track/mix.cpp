// Part (placing, ducking, space, tape), and the master of the whole track.
#include "kit.h"
#include <sstream>

// ================================================================ tools
void dip(V& g, double t, double depth, double hold, double back, double pre) {
  for (long i = std::max(0l, long((t - pre) * SR)); i < std::min(long(g.size()), long((t + hold + back) * SR)); i++) { double q = double(i) / SR - t, x = q < 0 ? smooth(-pre, 0, q) : 1 - smooth(hold, hold + back, q); g[i] *= float(mix(1, depth, x)); } }
void lowMono(St& s, double f) { Lr4 a(f, false), b(f, true), c(f, false), d(f, true); for (int i = 0; i < s.n(); i++) { float m = float((a(s.l[i]) + c(s.r[i])) * .5); s.l[i] = m + float(b(s.l[i])); s.r[i] = m + float(d(s.r[i])); } }
double lufs(const St& x, long a, long b) {
  if (b < 0) b = x.n(); double s = 0; for (int c = 0; c < 2; c++) { Bq q = Bq::of(1.53512485958697, -2.69169618940638, 1.19839281085285, 1, -1.69065929318241, .73248077421585), w = Bq::of(1, -2, 1, 1, -1.99004745483398, .99007225036621); for (long i = a; i < b; i++) { double v = w(q(x[c][i])); s += v * v; } }
  return -.691 + 10 * std::log10(s / std::max(1l, b - a) + 1e-12); }

St loud(St x, double L, long a, long b) { scale(x, db(L - lufs(x, a, b))); return x; }

static double read(const V& s, double p, double speed) {              // 48 taps of a windowed sinc; faster than 1 it is a low-pass as well, and longer
  const double cut = std::min(1., .96 / std::max(1e-9, std::abs(speed))), H = 24 * clamp(std::abs(speed), 1, 16); const long j = std::lround(p), h = long(H); double v = 0;
  for (long k = std::max(0l, j - h); k <= std::min(long(s.size()) - 1, j + h); k++) { double d = p - k, w = .5 + .5 * std::cos(PI * clamp(d / (H + 1), -1, 1)); v += s[k] * w * (std::abs(d) < 1e-9 ? cut : std::sin(PI * cut * d) / (PI * d)); }
  return v; }
St tape(const St& in, const std::vector<Reel>& cuts) {              // a splice takes the millisecond before its place, so what begins there begins hard; its two sides always add up to one. Where the needle only turns (39), it turns within 4 ms
  St y = in; const int n = in.n(), F = 48; std::vector<Reel> c = cuts; std::sort(c.begin(), c.end(), [](const Reel& p, const Reel& q) { return p.a < q.a; });
  for (size_t k = 0; k < c.size();) {
    size_t e = k + 1; auto end = [](const Reel& q) { return q.x + (q.b - q.a) * (q.r0 + q.r1) / 2; }; while (e < c.size() && c[e].a == c[e - 1].b && std::abs(c[e].x - end(c[e - 1])) < 2) e++;   // a run of reels without a jump: one needle
    const bool turn = std::abs(c[k].x - c[k].a) < 2; const long a = c[k].a - (turn ? 5 * F : F), b = c[e - 1].b; const bool more = e < c.size() && c[e].a == b; std::vector<double> x(b - a + 1);
    for (size_t j = k; j < e; j++) for (long i = j == k ? a : c[j].a; i <= c[j].b; i++) { const double d = double(i - c[j].a), len = double(c[j].b - c[j].a); x[i - a] = c[j].x + (d < 0 ? d * (turn ? 1 : c[j].r0) : d * c[j].r0 + d * d * (c[j].r1 - c[j].r0) / (2 * len)); }
    if (e - k > 1 || turn) for (int pass = 0; pass < 2; pass++) { const std::vector<double> z = x; const int H = 55; std::vector<double> cum(x.size() + 1); for (size_t i = 0; i < x.size(); i++) cum[i + 1] = cum[i] + z[i]; for (long i = H; i + H + 1 < long(x.size()); i++) x[i] = (cum[i + H + 1] - cum[i - H]) / (2 * H + 1); }
    for (int ch = 0; ch < 2; ch++) { const V& s = in[ch]; for (long i = std::max(0l, a); i < std::min<long>(b, n); i++) {
      const double p = x[i - a], r = x[i - a + 1] - p; const long j = std::lround(p); double v;
      if (std::abs(r - 1) < 1e-9 && std::abs(p - j) < 1e-6) v = j >= 0 && j < n ? s[j] : 0; else v = read(s, p, r) * smooth(0, .02, std::abs(r));   // a tape that stands is silent
      const double w = smooth(-1, F, i - a) * (more ? 1 : 1 - smooth(-F, 0, i - b)); y[ch][i] = float(v * w + y[ch][i] * (1 - w)); } }
    k = e; }
  return y; }
St warp(const St& in, const Fn& needle) {
  const int n = in.n(); St y(n); std::vector<double> x(n + 1); for (int i = 0; i <= n; i++) x[i] = needle(double(i) / SR) * SR;
  par(2, [&](int c) { for (int i = 0; i < n; i++) { double r = x[i + 1] - x[i]; y[c][i] = x[i] == i && r == 1 ? in[c][i] : float(read(in[c], x[i], r) * smooth(0, .02, std::abs(r))); } }); return y; }

St zoom(const St& x, double land, double in, double ratio, double leave, double out, double ratio2) {
  const int n = x.n(); St y(n); const double L = std::log(ratio), L2 = std::log(ratio2); par(2, [&](int c) { for (int i = std::max(0, int((land - in) * SR)); i < n; i++) {
    const double t = double(i) / SR; double at = t, r = 1, g = 1;
    if (t < land) { double u = (land - t) / in; r = std::exp(L * u); at = land - in / L * (r - 1); g = std::pow(r, -.5) * smooth(1, .8, u); }                   // its distance decides how small, fast and quiet it is
    else if (leave > 0 && t > leave) { double u = (t - leave) / out; if (u >= 1) break; r = std::exp(-L2 * u); at = leave + out / L2 * (1 - r); g = 1 - smooth(.35, 1, u); }
    y[c][i] = r == 1 ? x[c][i] : float(g * read(x[c], at * SR, r)); } }); return y; }

// ================================================================ how the known buses are treated: one owner per band, and who steps back for whom
struct Eq { char kind; double f, q, dB; };                            // b bell, h high shelf
struct Treat { std::vector<Eq> eq; double wide = 0; char duck = 0; bool narrow = true; };
static const Treat* treatment(const std::string& name) {
  // 180-500 Hz belongs to the snare and the low mouth, not to everything at once; above 6 kHz to water, hats and snare
  static const std::map<std::string, Treat> T = {
    {"growl", {{{'b', 240, .75, -6.5}, {'b', 540, .9, -3}, {'h', 1200, 0, 2.2}, {'h', 3500, 0, 3}, {'h', 6500, 0, -6}}, 2, 'g'}},
    {"rooms", {{{'b', 240, .75, -6.5}, {'b', 540, .9, -3}, {'h', 1200, 0, 2.2}, {'h', 3500, 0, 1}, {'h', 6500, 0, -10}}, 0, 'g'}},
    {"space", {{{'b', 240, .75, -5.5}, {'b', 540, .9, -3}, {'h', 1200, 0, 3}, {'h', 3500, 0, 4}}, 0, 'a'}},
    {"impact", {{{'b', 240, .75, -5.5}, {'b', 540, .9, -3}, {'h', 1200, 0, 3}, {'h', 3500, 0, 4}}, 0, 'a'}},
    {"iron", {{{'b', 270, .8, -5}, {'h', 1800, 0, 2.5}}, 1, 'g'}}, {"kick", {{{'b', 275, .9, -3.5}}}},
    {"hall", {{{'b', 260, .8, -3}}}},
    {"sub", {{}, 0, 's'}}, {"stones", {{}, 0, 'a'}}, {"rain", {{}, 0, 'a'}}, {"bed", {{}, 0, 'a'}}, {"voice", {{}, 0, 'v'}}, {"choir", {{{'b', 800, .8, -3}}, 0, 'v'}}, {"hats", {{{'h', 11000, 0, -3}}}}, {"build", {{}, 0, 0, false}}};
  auto i = T.find(name); return i == T.end() ? nullptr : &i->second; }

// ================================================================ Part
static bool among(const std::string& name, const std::string& list) { return list.empty() ? name != "call" : (" " + list + " ").find(" " + name + " ") != std::string::npos; }
St& Part::bus(const std::string& k) { St& s = buses[k]; if (!s.n()) s = St(n()); return s; }
void Part::put(const std::string& bus, int bar, double s, double dB, std::function<St()> make, double pan) { long t = at(bar, s); job([=] { return std::vector<Out>{{bus, t, db(dB), pan, make()}}; }); }
void Part::play() {
  std::vector<std::vector<Out>> out(todo.size()); par(int(todo.size()), [&](int i) { out[i] = todo[i](); });
  for (auto& v : out) for (auto& o : v) add(bus(o.bus), o.x, o.at, o.gain, o.pan); todo.clear();
  // the iron, last: it plays the growl's own notes, so it has to start in the growl's phase, or the tune cancels itself
  if (irons.empty()) return; std::vector<St> hit(irons.size()); V ref(n()); for (const char* k : {"growl", "rooms"}) if (buses.count(k)) for (int i = 0; i < n(); i++) ref[i] += buses[k].l[i] + buses[k].r[i];
  par(int(irons.size()), [&](int k) { const Strike& q = irons[k]; hit[k] = iron(q.f, q.sec, q.v, q.id); std::vector<double> turn; bool any = false;
    for (double f : q.f) { cd g = 0, h = 0; const int a = 580, b = std::min(hit[k].n(), 7200); for (int i = a; i < b && q.at + i < n(); i++) { const double w = .5 - .5 * std::cos(TAU * (i - a) / (b - a)); const cd e = std::polar(w, -TAU * f * i / SR); g += double(ref[q.at + i]) * e; h += double(hit[k].l[i] + hit[k].r[i]) * e; } const bool good = f > 80 && f < 600 && std::abs(g) > .1 * std::abs(h); turn.push_back(good ? std::arg(g / h) : 0); any |= good; }
    if (any) hit[k] = iron(q.f, q.sec, q.v, q.id, turn); });
  for (size_t k = 0; k < hit.size(); k++) add(bus("iron"), hit[k], irons[k].at, db(-4.5)); irons.clear(); }
void Part::event(const std::string& track, int bar, double s, double vel, double f, double len16) { events.push_back({track, (bar * 16 + s) * S16 / SR, vel, f > 0 ? midi(f) : 0, len16 * S16 / SR}); }

void Part::kick(int bar, double s, double v, double f) {
  if (f == 0) f = hz(motif(bar, s)) / 2; const uint64_t id = uint64_t(bar * 16 + s); kicks.push_back({sec(bar, s), v, f});
  put("kick", bar, s, -11, [=] { return St(knock(v, id)); }); event("kick", bar, s, v, f, 3); }
void Part::sub(int bar, double s, double len, double f, double v) { tones.push_back({sec(bar, s), sec(bar, s + len), f, v}); }
void Part::snare(int bar, double s, double v, double open, char in) {
  const bool big = v == 1; const uint64_t id = uint64_t(bar * 16 + s); static const St room = cistern(2.6, .42, 11, 1.5);
  put("snare", bar, s, big ? -.4 : -3, [=] { return St(::snare(v, id)); }); event("snare", bar, s, v, 174.6, 2); if (big) snares.push_back({sec(bar, s), v, 0});
  const long len = std::lround((big ? open : std::min(open, 1.)) * S16); if (len < 200) return;   // the hall opens with the snare and is shut on the grid
  put("hall", bar, s, big ? 0 : -7.5, [=] { St d(::snare(v, id)); d.l.resize(len + S16); d.r.resize(len + S16); St w = wet(d, in ? walls(in, 174.6, id) : room, 240, int(len));
    for (int i = 0; i < w.n(); i++) { double x = double(i) / SR; float g = float((open > 8 ? 1 : std::exp(std::min(x, .5) * 2.2)) * (1 - smooth(len - 190, len - 10, i))); w.l[i] *= g; w.r[i] *= g; } return norm(w, .8 * v); }); }
void Part::drums(int bar, const char* k, const char* sn, const char* gh, const char* ha, const char* wa) {
  auto vel = [](const char* p, int s) { return size_t(s) >= strlen(p) || p[s] == '.' ? 0. : (p[s] - '0') / 9.; };
  for (int s = 0; s < 16; s++) {
    const uint64_t id = bar * 16 + s; Rng r(id * 7 + 3); const double late = 72 * r.b() / S16, more = 1.5 * r.b(), side = r.b();   // ghosts 9 ms late, hats 4, +-1.5
    if (double v = vel(k, s)) kick(bar, s, v); if (double v = vel(sn, s)) snare(bar, s, v);
    if (double v = vel(gh, s)) { put("ghosts", bar, s + 432. / S16 + late, -13 + 20 * v, [=] { return ghost(v, id); }, .45 * side); event("ghost", bar, s + 432. / S16 + late, v, 260, 1); }
    if (double v = vel(wa, s)) { put("water", bar, s + 192. / S16 + late, -.5 + more, [=] { return splash(v, id); }, .5 * side); event("hat", bar, s + 192. / S16 + late, v * .6, 2637, 1); }
    if (double v = vel(ha, s)) { put("hats", bar, s + 192. / S16 + late, -3.5 + more, [=] { return hat(.018 + .012 * v, v, id); }, .25 * side); event("hat", bar, s + 192. / S16 + late, v, 2637, 1); } } }
void Part::say(int bar, const std::string& line, bool far, std::function<double(double)> note) { if (!note) note = [bar](double s) { return hz(motif(bar, s)); }; for (const Syl& y : lyrics(line, note)) say(bar, y, far); }
void Part::say(int bar, const Syl& y, bool far) {
    const uint64_t id = uint64_t(bar * 100 + y.s); const long t = at(bar, y.s); double tone = y.len; const auto& d = y.drops;
    if (!d.empty()) {                                                 // a syllable that melts: its tone ends where one can count the pulses; from there on each is a light of its own
      size_t k = 0; while (k + 1 < d.size() && d[k + 1] - d[k] < .35) k++; tone = std::max(d[k], .5); for (k += k == 0 ? 0 : 1; k < d.size(); k++) { const double gap = k + 1 < d.size() ? d[k + 1] - d[k] : 1.5; if (gap >= .35) event("wob", bar, y.s + d[k], y.vel * y.env(d[k] * S16 / SR + .001), y.f, std::min(gap, 1.5)); } }
    if (d.empty() || d[0] == 0) event("wob", bar, y.s, y.vel, y.f, tone); if (!y.word.empty()) event(y.word == "REAL" ? "real" : "time", bar, y.s, y.vel, y.f, y.len);
    sub(bar, y.s, tone * std::min(1., y.gate + .06), y.f / 2, y.vel);
    for (long i = 0; i < std::lround(y.len * S16) && t + i < n(); i++) if (t + i >= 0) { double e = y.env(double(i) / SR), x = double(i) / S16; if (x >= tone) { size_t k = size_t(std::upper_bound(d.begin(), d.end(), x) - d.begin()); e *= k ? std::exp(-(x - d[k - 1]) * S16 / SR / .10) : 0; } light[t + i] = float(y.vel * e); }
    job([=] { St x = growl(y, id); std::vector<Out> o; if (y.room && !far) {
        St w = wet(x, walls(y.room, y.f, id), 260); double g = (y.room == 'h' ? .62 : .48) * std::sqrt(rms(x.l) * rms(x.r)) / std::max(1e-6, rms(w.l)); width(w, [](int) { return .9; });
        for (int i = 0; i < w.n(); i++) { float k = float(g * (1 - smooth(w.n() - 150, w.n() - 4, i))); w.l[i] *= k; w.r[i] *= k; } o.push_back({"rooms", t, 1.78, 0, w}); }
      o.push_back({far ? "far" : "growl", t, far ? db(-1.2) : .89, 0, x}); return o; }); }
void Part::strikeIron(int bar, double s, double len, std::vector<const char*> notes, double v) {
  std::vector<double> f; for (auto* c : notes) f.push_back(hz(c)); const uint64_t id = uint64_t(bar * 50 + s); const double sec = std::min(len, 12.) * S16 / SR;
  irons.push_back({at(bar, s), f, sec, v, id}); event("stab", bar, s, v, f.back(), len); }
void Part::call(int bar, double s, double) { event("call", bar, s, 1, hz("Gb5"), 1.2); event("plink", bar, s, 1, hz("Gb5"), 1.2); }

V Part::duck(char kind) const {
  V g(n(), 1.f); auto all = [&](const std::vector<Hit>& h, double depth, double hold, double back) { for (auto& q : h) dip(g, q.t, depth, hold, back); };
  if (kind == 'g') { for (auto& q : kicks) dip(g, q.t, ::mix(1., .42, q.vel), .035, .080, .035); for (auto& q : snares) dip(g, q.t, ::mix(1., .16, q.vel), .070, .110, .045); }   // bow: from 35 ms before a kick, 45 before a snare, back within 80 and 110. A breath drawn in, not a cut
  if (kind == 'l') all(kicks, .22, .060, .070); if (kind == 's') all(snares, .45, .05, .05);
  if (kind == 'a' || kind == 'v') { all(kicks, .45, .05, .10); all(snares, .4, .06, .12); } if (kind == 'v') for (auto& v : g) v = .35f + .65f * v; return g; }

void Part::hole(int bar, double s, double len, const std::string& names, double ms) { holes.push_back({at(bar, s), at(bar, s + len), names, ms}); }
void Part::narrow(int bar, double s, int bar2, double s2, double w, double in) { narrows.push_back({at(bar, s), at(bar2, s2), w, in}); }
void Part::scratch(int bar, double s, double len, double from, double r0, double r1) {
  if (r1 > 1e8) r1 = r0; reels.push_back({at(bar, s), at(bar, s + len), double(at(bar, from)) - (r0 < 0 ? 1 : 0), r0, r1});
  events.push_back({"tape", (bar * 16 + s) * S16 / SR, r0, (bar * 16 + from) * S16 / SR, len * S16 / SR}); }

St Part::mix(std::map<std::string, St>* stems, long from, long len) {
  play(); auto hits = [](std::vector<Hit>& h) { std::sort(h.begin(), h.end(), [](const Hit& p, const Hit& q) { return p.t < q.t; }); }; hits(kicks); hits(snares);
  if (!kicks.empty() || !tones.empty()) {                             // kick and sub, one oscillator. Its pitch: the last note or kick that began; its level: the notes
    std::stable_sort(tones.begin(), tones.end(), [](const Tone& p, const Tone& q) { return p.t < q.t; }); struct P { double t, f; }; std::vector<P> pitch; for (auto& k : kicks) pitch.push_back({k.t, k.f}); for (auto& q : tones) pitch.push_back({q.t, q.f});
    std::stable_sort(pitch.begin(), pitch.end(), [](const P& p, const P& q) { return p.t < q.t; }); size_t i = 0, j = 0; One sm; sm.set(90, SR8);
    Low l = lows(n(), kicks, [&](double t) { while (i + 1 < pitch.size() && t >= pitch[i + 1].t) i++; return pitch[i].f; },
      [&](double t) { while (j + 1 < tones.size() && t >= tones[j + 1].t) j++; if (tones.empty()) return 0.; auto& q = tones[j]; return sm(t >= q.t && t < q.end ? q.v * ::mix(.45, 1, std::pow(1 - (t - q.t) / (q.end - q.t), .6)) : 0.); });
    add(bus("kick"), St(l.kick), 0, db(-6.4)); add(bus("sub"), St(l.sub), 0, db(-10.8)); }
  { St x(n()); bool any = false; for (const char* k : {"kick", "snare"}) if (buses.count(k) && buses[k].n()) { add(x, buses[k], 0); any = true; }   // kick and snare once more, crushed, under themselves: weight without peaks
    if (any) { for (int c = 0; c < 2; c++) { run(x[c], Lr4(110, true)); Env e(.1, 18); for (auto& v : x[c]) v = float(v * std::min(6., std::pow(std::sqrt(e(v * v)) / .3 + 1e-3, -.75))); at8(x[c], [](double v) { return std::tanh(1.6 * v); }); run(x[c], Bq::lp(9000, .7)); } add(bus("smash"), x, 0, .14); } }
  if (!echoes.empty()) { St all(n()); for (auto& e : echoes) { St x(e.b - e.a); for (auto& s : buses) if (s.second.n() && s.first != "later" && among(s.first, e.buses)) add(x, s.second, -e.a); run(x, Lr4(e.lp, false)); run(x, Bq::hp(60, .7)); std::swap(x.l, x.r); for (long i = 0; i < 48 && i < x.n(); i++) { x.l[i] *= float(i / 48.); x.r[i] *= float(i / 48.); } fadeEnd(x, 2); add(all, x, e.a + e.d, db(e.dB)); } add(bus("later"), all, 0); }
  std::vector<std::string> names; for (auto& s : buses) if (s.second.n()) names.push_back(s.first); std::map<char, V> g; for (char k : {'g', 'l', 's', 'a', 'v'}) g[k] = duck(k);
  std::map<std::string, double> gains; if (const char* e = getenv("GAINS")) { std::istringstream in(e); std::string w; while (std::getline(in, w, ',')) { size_t p = w.find(':'); gains[w.substr(0, p)] = std::stod(w.substr(p + 1)); } }   // GAINS=growl:-3,hats:2 for trials
  V lift(n(), 1.f); std::stable_sort(levels.begin(), levels.end(), [](const Step& p, const Step& q) { return p.at < q.at; }); for (size_t k = 0; k < levels.size(); k++) { float v = float(db(levels[k].dB)); for (long i = k ? long(levels[k].at) : 0; i < (k + 1 < levels.size() ? long(levels[k + 1].at) : n()); i++) if (i >= 0) lift[i] = v; }
  par(int(names.size()), [&](int no) {
    const std::string& name = names[no]; St& s = buses[name]; auto as = alias.find(name); const Treat* t = treatment(as == alias.end() ? name : as->second); const int N = n();
    if (t) {
      for (auto& e : t->eq) run(s, e.kind == 'b' ? Bq::bell(e.f, e.q, e.dB) : Bq::shelf(e.f, e.dB, true));
      if (t->wide) { Bq a = Bq::bell(900, .6, t->wide); for (int i = 0; i < N; i++) { float m = (s.l[i] + s.r[i]) / 2, d = float(a((s.l[i] - s.r[i]) / 2)); s.l[i] = m + d; s.r[i] = m - d; } }
      if (t->duck == 'g' && name == "growl") for (int c = 0; c < 2; c++) { Lr4 lo(260, false), hi(260, true); for (int i = 0; i < N; i++) s[c][i] = float(lo(s[c][i]) * g['l'][i] + hi(s[c][i])); }   // the kick takes the growl's chest, not its mouth
      if (t->duck) mul(s, g[t->duck]); }
    if (!t || t->narrow) for (auto& q : narrows) for (long i = std::max(0l, q.a); i < std::min<long>(q.b, N); i++) { float w = float(::mix(1, q.w, smooth(0, q.in, i - q.a))), m = (s.l[i] + s.r[i]) * .5f, d = (s.l[i] - s.r[i]) * .5f * w; s.l[i] = m + d; s.r[i] = m - d; }
    for (auto& h : holes) if (among(name, h.buses)) { const double f = h.ms * SR / 1000; for (long i = std::max(0l, h.a); i < std::min<long>(h.b, N); i++) { float k = float(1 - smooth(0, f, i - h.a) * (1 - smooth(-48, 0, i - h.b))); s.l[i] *= k; s.r[i] *= k; } }
    if (!among(name, freed) && !reels.empty()) {
      s = tape(s, reels);
      for (size_t k = 0; k < reels.size();) {                         // while a beat stutters, the floor goes
        size_t e = k + 1; while (e < reels.size() && reels[e].a == reels[e - 1].b && reels[e].x == reels[k].x) e++;
        if (e - k > 2) { const long a = reels[k].a, b = reels[e - 1].b; for (int c = 0; c < 2; c++) { Svf f; for (long i = a; i < std::min<long>(b, N); i++) { if (i % 32 == 0) f.set(glide(24, 420, double(i - a) / (b - a)), .7); f(s[c][i]); s[c][i] = float(f.hp); } } } k = e; } }
    if (!among(name, freed)) for (auto& b : bends) {
      const St in = s; std::vector<double> x(b.b - b.a + 41); for (size_t i = 0; i < x.size(); i++) x[i] = b.bar + b.needle((b.a + long(i) - b.bar) / S16) * S16;
      for (int c = 0; c < 2; c++) for (long i = b.a; i < std::min<long>(b.b + 40, N); i++) { const long k = i - b.a; const double r = k + 1 < long(x.size()) ? x[k + 1] - x[k] : x[k] - x[k - 1], v = read(in[c], x[k], r) * smooth(0, .02, std::abs(r)), g = smooth(-1, 40, k), h = i < b.b ? 0 : smooth(0, 40, i - b.b); s[c][i] = float(i < b.b ? v * g + in[c][i] * (1 - g) : v * (1 - h) + in[c][i] * h); } }
    for (auto& f : fades) if (f.bus == name) for (long i = std::max(0l, f.a); i < std::min<long>(f.b, N); i++) { float k = float(db(::mix(f.d0, f.d1, double(i - f.a) / (f.b - f.a)))); s.l[i] *= k; s.r[i] *= k; }
    if (gains.count(name)) scale(s, db(gains[name])); mul(s, lift); });
  St m(n()); for (auto& k : names) { add(m, buses[k], 0); if (stems) { St& o = (*stems)[k]; if (!o.n()) o = St(int(len)); add(o, buses[k], -from); } buses[k] = St(); } return m; }

// ================================================================ master
St master(St x, std::string* log) {
  const int n = x.n(); run(x, Lr4(25, true));
  { Env e(25, 160); Bq h = Bq::hp(90, .7); double most = 0; for (int i = 0; i < n; i++) { double m = h((x.l[i] + x.r[i]) * .5), g = todb(std::sqrt(e(m * m)) * 1.414), r = std::max(0., g + 11) * .3; most = std::max(most, r); float k = float(db(-r)); x.l[i] *= k; x.r[i] *= k; } if (log) *log += "glue at most " + std::to_string(most).substr(0, 4) + " dB"; }
  { Bq a[2] = {Bq::bp(3500, .9), Bq::bp(3500, .9)}; Env e(1.5, 60); for (int i = 0; i < n; i++) { double l = a[0](x.l[i]), r = a[1](x.r[i]), g = todb(std::sqrt(e((l * l + r * r) / 2)) * 1.414), k = 1 - db(-std::max(0., g + 15) * .5); x.l[i] -= float(l * k); x.r[i] -= float(r * k); } }
  V p(n, 1.f); const double c = db(-1.05); double least = 1; int low = 0; const int block = 1 << 18, over = 256; std::vector<V> pk((n + block - 1) / block); St y(n);   // oversampled in blocks: the whole track would be 160 MB a side
  par(int(pk.size()), [&](int b) {
    const int a = b * block, e = std::min(n, a + block), a0 = std::max(0, a - over), e0 = std::min(n, e + over); pk[b] = V(e - a);
    for (int ch = 0; ch < 2; ch++) { V h = up8(V(x[ch].begin() + a0, x[ch].begin() + e0)); const double k = .708; for (auto& v : h) { double m = std::abs(v); if (m > k) v = float((v > 0 ? 1 : -1) * (k + (1.06 - k) * std::tanh((m - k) / (1.06 - k)))); }
      V d = down8(h); h = up8(d); for (int i = a; i < e; i++) { y[ch][i] = d[i - a0]; float m = pk[b][i - a]; for (int q = 0; q < OS; q++) m = std::max(m, std::abs(h[size_t(i - a0) * OS + q])); pk[b][i - a] = m; } } });
  for (size_t b = 0; b < pk.size(); b++) for (size_t i = 0; i < pk[b].size(); i++) p[b * block + i] = float(std::min(1., c / std::max(1e-9, double(pk[b][i]))));
  const int L = 72; V q(n, 1.f); { std::vector<int> d; size_t h = 0; for (int i = 0; i < n + L; i++) { if (i < n) { while (d.size() > h && p[d.back()] >= p[i]) d.pop_back(); d.push_back(i); } while (h < d.size() && d[h] < i - 2 * L) h++; if (i >= L && h < d.size()) q[i - L] = p[d[h]]; } }   // smallest gain within +-L
  double z = 1; for (int i = 0; i < n; i++) { z = std::min<double>(q[i], z + (1 - z) * (1 - std::exp(-1 / (.07 * SR)))); q[i] = float(z); }
  double s = 0; V g(n, 1.f); for (int i = -L; i < n; i++) { s += i + L < n ? q[i + L] : 1; if (i - L - 1 >= 0) s -= q[i - L - 1]; int cnt = std::min(i + L, n - 1) - std::max(i - L, 0) + 1; if (i >= 0) { g[i] = float(s / (i + L < n ? cnt : cnt + (i + L - n + 1))); least = std::min<double>(least, g[i]); low += g[i] < .89; } }
  mul(y, g); if (log) *log += ", limiter at most " + std::to_string(-todb(least)).substr(0, 4) + " dB, over 1 dB in " + std::to_string(100. * low / std::max(1, n)).substr(0, 4) + " % of the time"; return y; }
