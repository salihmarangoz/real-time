// REAL TIME, the track: 120 bars, one binary. Renders the piece or any range of bars:
//   build/track/track FROM TO OUT.wav [EVENTS.txt [STEMS/PREFIX_]]      ALONE=1: without what the neighbours leave in the air; ONLY=sec_32: one section
#include "kit.h"
#include <chrono>
#include <filesystem>
#include <set>

// Every section is a function in a file of its own. One that isn't written yet (or doesn't compile) is silent.
#define SECTION(name) __attribute__((weak)) void name(Part&) {}
SECTION(sec_00) SECTION(sec_12) SECTION(sec_24) SECTION(sec_32) SECTION(sec_48) SECTION(sec_63) SECTION(sec_88) SECTION(sec_104)
static const struct Section { const char* name; int a, b, tail; void (*make)(Part&); } SECTIONS[] = {   // bars [a, b), and for how many bars its last sounds may ring on
  {"sec_00", 0, 12, 1, sec_00}, {"sec_12", 12, 24, 1, sec_12}, {"sec_24", 24, 32, 0, sec_24}, {"sec_32", 32, 48, 6, sec_32},
  {"sec_48", 48, 63, 1, sec_48}, {"sec_63", 63, 88, 0, sec_63}, {"sec_88", 88, 104, 0, sec_88}, {"sec_104", 104, 120, 0, sec_104}};

static void writeEvents(const std::string& path, std::vector<Event>& ev, const V& light, const V& level, long from) {   // read by src/core/sync.cpp: seconds of the whole demo; everything on the groove, before the tape
  FILE* f = fopen(path.c_str(), "w"); if (!f) { perror(path.c_str()); exit(1); } std::stable_sort(ev.begin(), ev.end(), [](const Event& a, const Event& b) { return a.t < b.t; });
  fprintf(f, "# REAL TIME, light for the picture. E track t vel pitch dur: seconds of the demo, 0..1, MIDI, seconds, before the tape. E tape: t, speed, needle (s), length.\n# C name rate count: growl = envelope of the growl, before the tape; level = loudness of the mix, 0..1\n");
  for (auto& e : ev) fprintf(f, "E %s %.6f %.3f %.3f %.4f\n", e.track.c_str(), e.t, e.vel, e.pitch, e.dur);
  const int R = 960, D = SR / R; const size_t N = size_t((from + long(light.size())) / D) + 1;
  for (auto [name, v] : {std::pair{"growl", &light}, std::pair{"level", &level}}) { fprintf(f, "C %s %d %zu\n", name, R, N); for (size_t k = 0; k < N; k++) { long i = long(k) * D - from; float x = i >= 0 && i < long(v->size()) ? (*v)[i] : 0; fprintf(f, x > 0 ? "%.4g " : "0 ", std::min(1.f, x)); } fprintf(f, "\n"); }
  fclose(f); }

static int remix(const std::string& out, const std::string& stems) {  // GAINS=NAME:dB,... track mix OUT.wav STEMS/PREFIX_   the stems of an earlier render once more through the master, in a second
  std::map<std::string, double> g; if (const char* e = getenv("GAINS")) { std::string s = e; for (size_t i = 0; i < s.size();) { size_t c = s.find(':', i), k = std::min(s.find(',', i), s.size()); g[s.substr(i, c - i)] = std::stod(s.substr(c + 1, k - c - 1)); i = k + 1; } }
  St m; const size_t cut = stems.rfind('/'); std::vector<std::string> names; for (auto& f : std::filesystem::directory_iterator(stems.substr(0, cut))) { std::string n = f.path().filename(); if (n.rfind(stems.substr(cut + 1), 0) == 0) names.push_back(n); }
  std::sort(names.begin(), names.end()); for (auto& n : names) { St x = load(stems.substr(0, cut + 1) + n); if (!m.n()) m = St(x.n()); const std::string k = n.substr(stems.size() - cut - 1, n.size() - 4 - (stems.size() - cut - 1)); add(m, x, 0, g.count(k) ? db(g[k]) : 1); }
  std::string log; m = master(std::move(m), &log); save(out, m); printf("%s: %.1f LUFS, %s\n", out.c_str(), lufs(m), log.c_str()); return 0; }

int main(int argc, char** argv) {
  if (argc == 4 && !strcmp(argv[1], "mix")) return remix(argv[2], argv[3]);
  if (argc < 4) { fprintf(stderr, "track FROM TO OUT.wav [EVENTS.txt [STEMS/PREFIX_]]\n"); return 1; } auto t0 = std::chrono::steady_clock::now();
  const double from = atof(argv[1]), to = atof(argv[2]); const std::string events = argc > 4 ? argv[4] : "", stems = argc > 5 ? argv[5] : ""; const bool alone = getenv("ALONE"); const char* only = getenv("ONLY");
  const long A = long(from * BAR), N = long(to * BAR) - A, pre = std::min<long>(A, BAR), n = pre + N + 4800; St m(n); std::map<std::string, St> buses; V light(N); std::vector<Event> ev; std::vector<std::pair<long, long>> zeros;   // a bar of run-up, so that the master knows what came before
  for (auto& s : SECTIONS) {
    if (only ? std::string(only) != s.name : alone ? s.b <= from || s.a >= to : s.b + s.tail <= from - double(pre) / BAR || s.a >= to) continue;
    Part p(s.a, s.b, s.tail); s.make(p); const long at = long(s.a) * BAR - A; St x = p.mix(stems.empty() ? nullptr : &buses, -at, N); add(m, x, at + pre);
    for (long i = std::max(0l, -at); i < p.n() && at + i < N; i++) light[at + i] = std::max(light[at + i], p.light[i]);
    for (auto& e : p.events) if (e.t * SR >= A - 1 && e.t * SR < A + N - 1) ev.push_back(e); for (auto& z : p.zeros) zeros.push_back(z);
    printf("%-8s %5.1f LUFS before the master, %.1f s\n", s.name, lufs(x, 0, long(s.b - s.a) * BAR), std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count()); fflush(stdout); }
  std::string log; St y = master(std::move(m), &log); St o(N); for (int c = 0; c < 2; c++) std::copy(y[c].begin() + pre, y[c].begin() + pre + N, o[c].begin());
  for (auto& z : zeros) for (long i = std::max(0l, z.first - A); i < std::min(N, z.second - A); i++) o.l[i] = o.r[i] = 0;
  save(argv[3], o); for (auto& k : buses) if (peak(k.second) > 1e-6) save(stems + k.first + ".wav", k.second, true);
  if (!events.empty()) { Env e(4, 90); V level(N); for (long i = 0; i < N; i++) level[i] = float(std::sqrt(e((o.l[i] * o.l[i] + o.r[i] * o.r[i]) / 2)) / .4); writeEvents(events, ev, light, level, A); }
  printf("%s: bars %g-%g, %.1f LUFS, %s, %.1f s\n", argv[3], from, to, lufs(o), log.c_str(), std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count()); }
