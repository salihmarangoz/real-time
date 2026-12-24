// Impulse responses of the cistern, traced in the demo's own geometry (cis::build). Writes raw data for synth.py; README.md explains.
//   acoustics OUTDIR [--rays MILLIONS] [--quick] [--norays] [--nowave]
#include "hall.h"
#include <chrono>
#include <unistd.h>
#include <unordered_map>
using namespace gpu;

std::string assetPath(const std::string& r) { return g.root + "/assets/" + r; }
double seconds() { using namespace std::chrono; static auto t0 = steady_clock::now(); return duration<double>(steady_clock::now() - t0).count(); }
static std::string outDir;
void save(const std::string& name, const void* d, size_t n) { FILE* f = fopen((outDir + "/" + name).c_str(), "wb"); if (!f || fwrite(d, 1, n, f) != n) { fprintf(stderr, "cannot write %s\n", name.c_str()); exit(1); } fclose(f); }
static double airDb(double f) {                               // ISO 9613-1, dB per metre, 15 degrees C, 90 % humidity, sea level
  double T = 288.15, r = T / 293.15, h = 90 * std::pow(10, -6.8346 * std::pow(273.16 / T, 1.261) + 4.6151), o = 24 + 4.04e4 * h * (.02 + h) / (.391 + h), n = std::pow(r, -.5) * (9 + 280 * h * std::exp(-4.170 * (std::pow(r, -1 / 3.) - 1)));
  return 8.686 * f * f * (1.84e-11 * std::sqrt(r) + std::pow(r, -2.5) * (.01275 * std::exp(-2239.1 / T) / (o + f * f / o) + .1068 * std::exp(-3352 / T) / (n + f * f / n)));
}

// ---- the hall: the coarsest level of the demo's modules, its curved surfaces rounded with point-normal triangles; no relief
struct V { f3 p, n; u32 mat; };
struct Mod { u64 v, i; };
static f3 unpack(u32 u) { float x = int16_t(u & 65535) / 32767.f, y = int16_t(u >> 16) / 32767.f, z = 1 - std::abs(x) - std::abs(y), t = std::max(-z, 0.f); return norm({x + (x >= 0 ? -t : t), y + (y >= 0 ? -t : t), z}); }
static void smoothMesh(const cis::Module::Lod& L, std::vector<V>& v, std::vector<u32>& ix, int N = 4) {
  std::vector<f3> n(L.v.size()); for (size_t i = 0; i < n.size(); i++) { n[i] = unpack(L.v[i].n); v.push_back({L.v[i].p, n[i], L.v[i].mat & 3u}); }
  std::unordered_map<u64, u32> edge; auto P = [&](u32 i) { return L.v[i].p; };
  auto ctl = [&](u32 a, u32 b) { return (P(a) * 2.f + P(b) - n[a] * dot(P(b) - P(a), n[a])) / 3.f; };      // control point near a on the edge ab
  auto onEdge = [&](u32 a, u32 b, int k) -> u32 { if (k == 0) return a; if (k == N) return b; if (a > b) { std::swap(a, b); k = N - k; } u64 key = (u64(a) << 34) | (u64(b) << 4) | k; auto it = edge.find(key); if (it != edge.end()) return it->second;
    float t = float(k) / N, s = 1 - t; edge[key] = u32(v.size()); v.push_back({P(a) * (s * s * s) + ctl(a, b) * (3 * s * s * t) + ctl(b, a) * (3 * s * t * t) + P(b) * (t * t * t), norm(n[a] * s + n[b] * t), L.v[a].mat & 3u}); return u32(v.size() - 1); };
  for (size_t q = 0; q < L.i.size(); q += 3) {
    u32 a = L.i[q], b = L.i[q + 1], c = L.i[q + 2]; f3 e = (ctl(a, b) + ctl(b, a) + ctl(b, c) + ctl(c, b) + ctl(c, a) + ctl(a, c)) / 6.f, mid = e + (e - (P(a) + P(b) + P(c)) / 3.f) * .5f; std::vector<u32> id((N + 1) * (N + 1));
    for (int j = 0; j <= N; j++) for (int i = 0; i + j <= N; i++) {                                     // weights: a w, b u, c t
      int k = N - i - j; u32& o = id[j * (N + 1) + i]; if (j == 0) { o = onEdge(a, b, i); continue; } if (i == 0) { o = onEdge(a, c, j); continue; } if (k == 0) { o = onEdge(b, c, j); continue; }
      float u = float(i) / N, t = float(j) / N, w = float(k) / N; o = u32(v.size());
      v.push_back({P(a) * (w * w * w) + P(b) * (u * u * u) + P(c) * (t * t * t) + (ctl(a, b) * (w * w * u) + ctl(b, a) * (w * u * u) + ctl(b, c) * (u * u * t) + ctl(c, b) * (u * t * t) + ctl(c, a) * (t * t * w) + ctl(a, c) * (t * w * w)) * 3.f + mid * (6 * u * t * w), norm(n[a] * w + n[b] * u + n[c] * t), L.v[a].mat & 3u}); }
    for (int j = 0; j < N; j++) for (int i = 0; i + j < N; i++) { u32 p = id[j * (N + 1) + i], r = id[j * (N + 1) + i + 1], s = id[(j + 1) * (N + 1) + i]; ix.insert(ix.end(), {p, r, s}); if (i + j < N - 1) ix.insert(ix.end(), {r, id[(j + 1) * (N + 1) + i + 1], s}); }
  }
}
static Hall loadHall() {
  Hall h; cis::Scene sc; cis::build(sc, cis::Heights{}); std::vector<Mod> m; size_t tris = 0;
  // the tears carved into one kind of column are finer than this mesh and would become random bumps: a plain column stands in
  auto bumpy = [](const cis::Module& q) { float a = 9, b = 0; for (auto& v : q.lod[2].v) if (v.p.y > 2 && v.p.y < 3) { float r = std::hypot(v.p.x, v.p.z); a = std::min(a, r); b = std::max(b, r); } return b > .3f && b < .7f ? b - a : -1.f; };
  size_t plain = 0; while (plain < sc.mod.size() && !(bumpy(sc.mod[plain]) >= 0 && bumpy(sc.mod[plain]) < .01f)) plain++;
  for (auto& q0 : sc.mod) { bool swap = bumpy(q0) >= .01f && plain < sc.mod.size(); if (swap) for (auto& i : sc.inst) if (&sc.mod[i.module] == &q0) fprintf(stderr, "  bumpy column at %.2f, %.2f\n", i.pos.x, i.pos.z);
    auto& q = swap ? sc.mod[plain] : q0; std::vector<V> v; std::vector<u32> i; smoothMesh(q.lod[2], v, i); if (i.empty()) { v.assign(3, {f3(0, -99, 0), f3(0, 1, 0), 0}); i = {0, 1, 2}; } Buf a = buffer(v), b = buffer(i); h.keep.push_back(a); h.keep.push_back(b); m.push_back({a.a, b.a}); h.bl.push_back(blas({{a.a, sizeof(V), u32(v.size()), b.a, u32(i.size() / 3)}})); tris += i.size() / 3; }
  std::vector<Inst> in;
  for (auto& q : sc.inst) { int k = int(q.yaw) & 3; float c = k == 0 ? 1 : k == 2 ? -1 : 0, s = k == 1 ? 1 : k == 3 ? -1 : 0; Inst n; float t[12] = {c, 0, -s, q.pos.x, 0, 1, 0, q.pos.y, s, 0, c, q.pos.z}; memcpy(n.m, t, 48); n.custom = u32(q.module | k << 8); n.mask = 1; n.blas = h.bl[q.module].a; in.push_back(n); }
  // along the walls the arches spring from nothing and are open from below: close them with small brick caps
  { const float w = .5f, y = cis::SPRING; std::vector<V> v = {{{-w, y, -w}, {0, -1, 0}, 0}, {{w, y, -w}, {0, -1, 0}, 0}, {{w, y, w}, {0, -1, 0}, 0}, {{-w, y, w}, {0, -1, 0}, 0}}; std::vector<u32> i = {0, 1, 2, 0, 2, 3}; Buf a = buffer(v), b = buffer(i); h.keep.push_back(a); h.keep.push_back(b); m.push_back({a.a, b.a}); h.bl.push_back(blas({{a.a, sizeof(V), 4, b.a, 2}}));
    auto put = [&](float x, float z) { Inst n; float t[12] = {1, 0, 0, x, 0, 1, 0, 0, 0, 0, 1, z}; memcpy(n.m, t, 48); n.custom = u32(m.size() - 1); n.mask = 1; n.blas = h.bl.back().a; in.push_back(n); }; const float X = (cis::NX + 1) * .5f * PITCH, Z = (cis::NZ + 1) * .5f * PITCH;
    for (int k = 0; k <= cis::NX + 1; k++) for (float z : {-Z, Z}) put(k * PITCH - X, z); for (int k = 1; k <= cis::NZ; k++) for (float x : {-X, X}) put(x, k * PITCH - Z); }
  h.mods = buffer(m); h.tl = tlas(u32(in.size())); now([&](VkCommandBuffer c) { build(c, h.tl, in); }); fprintf(stderr, "hall: %zu modules, %zu instances, %zu k triangles, bay %.5f m\n", sc.mod.size(), in.size(), tris / 1000, PITCH); return h;
}

// ---- tracing
const float SPEC_TIME = .5f, DET_MAX = 3e6f; const int SPEC_N = 8;                      // exact reflections: within this time, down to -65 dB of the sound at 1 m, up to so many walls and columns
static Setup setup(const Hall& h, const Listener& l, const Buf& src, u32 nSrc, int band, float brick, float seconds) {
  Setup s{}; s.mods = h.mods.a; s.src = src.a; s.c = l.c; s.tlas = h.tl.as.idx; s.nSrc = nSrc; for (int i = 0; i < 2; i++) { s.axis[i] = l.axis[i]; s.off[i] = l.off[i]; }
  s.k = 2 * kPi * FREQ[band] / C; s.air = float(airDb(FREQ[band]) / 4.342945); s.perM = SR / C; s.maxLen = seconds * C; s.disc = .5f; float al[4] = {brick, brick, MARBLE[band], WATER[band]}; memcpy(s.alpha, al, 16);
  for (int i = 0; i < 3; i++) { s.sigma[i] = RELIEF[i]; s.s0[i] = SCATTER[i]; } s.specLen = SPEC_TIME * C; s.detMax = DET_MAX; s.specN = SPEC_N; s.samples = u32(seconds * SR); s.bins = u32(seconds * 1000); s.binPerM = 1000 / C; return s;
}
struct Curves { std::vector<float> press, energy; };          // [group][ear][sample], [group][kind][ms]
static Curves grains(const Setup& s, u32 groups, double paths, bool write, u32 seed0) {
  static Buf set = buffer(sizeof(Setup), UPLOAD); memcpy(set.p, &s, sizeof s); u64 np = u64(groups) * 2 * s.samples, ne = u64(groups) * 3 * s.bins; Buf p = buffer(write ? np * 4 : 16), e = buffer(ne * 4); now([&](VkCommandBuffer c) { vkCmdFillBuffer(c, p.h, 0, VK_WHOLE_SIZE, 0); vkCmdFillBuffer(c, e.h, 0, VK_WHOLE_SIZE, 0); });
  const u32 T = 1 << 17; u32 runs = u32(std::max(1., paths / T)); struct { u64 s, p, e; u32 seed, write; } pc = {set.a, p.a, e.a, 0, write}; for (u32 i = 0; i < runs; i++) { pc.seed = seed0 + i; now([&](VkCommandBuffer c) { run(c, comp("../acoustics/spv/grains.comp"), pc, T / 64); }); }
  Curves r; float w = float(4 * kPi / (double(runs) * T)), a = std::sqrt(w); r.energy.resize(ne); read(e, r.energy.data(), ne * 4); for (auto& x : r.energy) x *= w; if (write) { r.press.resize(np); read(p, r.press.data(), np * 4); for (auto& x : r.press) x *= a; } free(p); free(e); return r;
}
static double decay(const std::vector<float>& e, u32 bins) {  // T60 from the fall between -5 and -35 dB of what is still to come
  std::vector<double> s(bins + 1, 0); for (int i = int(bins) - 1; i >= 0; i--) { s[i] = s[i + 1]; for (int k = 0; k < 3; k++) s[i] += e[size_t(k) * bins + i]; } double n = 0, x = 0, y = 0, xx = 0, xy = 0;
  for (u32 i = 0; i < bins; i++) { double d = 10 * std::log10(s[i] / s[0] + 1e-30); if (d > -5 || d < -35) continue; double t = i * .001; n++; x += t; y += d; xx += t * t; xy += t * d; } return -60 / ((n * xy - x * y) / (n * xx - x * x));
}

struct Path { f3 d; float len, det, rough; u32 src, solid, water, brick, caustics; float miss; };
static std::vector<Path> mirrors(const Hall& h, const Setup& s, u32 rays) {
  static Buf set = buffer(sizeof(Setup), UPLOAD); memcpy(set.p, &s, sizeof s); const u32 MC = 8u << 20, MP = 2u << 20; Buf cand = buffer(16 + 16ull * MC), path = buffer(16 + sizeof(Path) * u64(MP)); now([&](VkCommandBuffer c) { vkCmdFillBuffer(c, cand.h, 0, 16, 0); vkCmdFillBuffer(c, path.h, 0, 16, 0); });
  struct { u64 s, c, p; u32 mode, first, count, maxC, maxP; float near; } pc = {set.a, cand.a, path.a, 0, 0, rays, MC, MP, 2.5f * std::sqrt(4 * kPi / rays)}; const u32 T = 1 << 21; auto go = [&] { for (pc.first = 0; pc.first < pc.count; pc.first += T) now([&](VkCommandBuffer c) { run(c, comp("../acoustics/spv/paths.comp"), pc, T / 64); }); };
  go(); u32 n; read(cand, &n, 4); if (n > MC) fprintf(stderr, "  %u candidates, room for %u: some are lost\n", n, MC); pc.mode = 1; pc.count = std::min(n, MC); go(); u32 k; read(path, &k, 4); if (k > MP) fprintf(stderr, "  %u hits, room for %u: some are lost\n", k, MP); k = std::min(k, MP); std::vector<Path> v(k), o; if (k) read(path, v.data(), k * sizeof(Path), 16);
  // the same path is found from several rays: keep one
  std::sort(v.begin(), v.end(), [](const Path& a, const Path& b) { return a.src != b.src ? a.src < b.src : a.solid != b.solid ? a.solid < b.solid : a.len < b.len; });
  for (size_t i = 0; i < v.size(); i++) { bool dup = false; for (size_t j = o.size(); j-- > 0 && o[j].src == v[i].src && o[j].solid == v[i].solid && v[i].len - o[j].len < .004f;) if (len(o[j].d - v[i].d) < 2e-3f + 4 / std::sqrt(std::abs(v[i].det))) { dup = true; break; } if (!dup) o.push_back(v[i]); }
  fprintf(stderr, "  mirror paths: %u candidates, %u hits, %zu different ones, %.1f s\n", n, k, o.size(), seconds()); free(cand); free(path); return o;
}

int main(int argc, char** argv) {
  seconds(); outDir = argc > 1 ? argv[1] : "out/acoustics"; double M = 16; bool quick = false, rays = true, waves = true;
  for (int i = 2; i < argc; i++) { std::string a = argv[i]; if (a == "--rays" && i + 1 < argc) M = atof(argv[++i]); if (a == "--quick") quick = true; if (a == "--norays") rays = false; if (a == "--nowave") waves = false; } if (quick) M /= 8;
  char exe[4096]; ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1); std::string r(exe, std::max<ssize_t>(n, 0)); g.root = r.substr(0, r.find("/build/")); init({}, getenv("VALIDATE") != nullptr); use(0);
  Hall hall = loadHall(); auto L = listeners(); std::vector<Src> one = {{DROP, 0, f3(), 0}}, many = rows(); Buf bOne = buffer(one), bMany = buffer(many); const u32 G = u32(many.size() / 2);
  std::string js = "{\"c\": " + std::to_string(C) + ", \"sr\": 48000, \"pitch\": " + std::to_string(PITCH); auto arr = [&](const char* k, const float* v, int n) { js += std::string(", \"") + k + "\": ["; for (int i = 0; i < n; i++) js += (i ? ", " : "") + std::to_string(v[i]); js += "]"; };

  // the brick's absorption, so that the sound at the far listener dies away as fast as the music wants
  float brick[BANDS], got[BANDS], secs[BANDS], want[BANDS];
  for (int b = 0; b < BANDS; b++) {
    secs[b] = std::min(14.f, 1.3f * T60[b] + .4f); double x0 = .02, x1 = .06, y0 = 0, y1 = 0; auto f = [&](double x) { Setup s = setup(hall, L[0], bOne, 1, b, float(1 - std::exp(-x)), secs[b]); return 60 / decay(grains(s, 1, quick ? 2.5e5 : 2e6, false, 900000 + b * 1000).energy, s.bins); };
    if (b == BANDS - 1) { x1 = -std::log(1 - brick[b - 1]); y1 = f(x1); }                                  // at 16 kHz the air decides: the brick stays as at 8 kHz
    else { y0 = f(x0); y1 = f(x1); double y = 60 / T60[b]; for (int k = 0; k < 4 && std::abs(y1 / y - 1) > .003; k++) { double x2 = std::max(1e-4, x1 + (y - y1) * (x1 - x0) / (y1 - y0)); x0 = x1; y0 = y1; x1 = x2; y1 = f(x1); } }
    brick[b] = float(1 - std::exp(-x1)); got[b] = float(60 / y1); want[b] = b == BANDS - 1 ? got[b] : T60[b]; fprintf(stderr, "%6.0f Hz: brick absorbs %.3f, T60 %.2f s (wanted %.2f), %.1f s\n", FREQ[b], brick[b], got[b], want[b], seconds());
  }
  arr("freq", FREQ, BANDS); arr("t60", want, BANDS); arr("t60_traced", got, BANDS); arr("brick", brick, BANDS); arr("marble", MARBLE, BANDS); arr("water", WATER, BANDS); arr("relief", RELIEF, 3); arr("scatter", SCATTER, 3); arr("seconds", secs, BANDS); js += ", \"spec_time\": " + std::to_string(SPEC_TIME);

  js += ", \"listeners\": ["; for (size_t l = 0; l < L.size(); l++) { js += std::string(l ? ", " : "") + "{\"name\": \"" + L[l].name + "\""; arr("c", &L[l].c.x, 3); arr("look", &L[l].look.x, 3); arr("axis", &L[l].axis[0].x, 6); arr("off", &L[l].off[0].x, 6); js += "}"; }
  js += "], \"rows\": ["; for (size_t i = 0; i < many.size(); i++) { js += (i ? ", " : "") + std::string("{\"group\": ") + std::to_string(many[i].group); arr("p", &many[i].p.x, 3); js += "}"; } js += "]"; arr("drop", &DROP.x, 3);

  if (waves) js += wave(hall, brick[1], quick ? 3000 : 6000, 12.5f);
  struct Set { const char* name; int l; const Buf* src; u32 nSrc, groups; double paths; } sets[] = {{"far", 0, &bOne, 1, 1, M}, {"close", 1, &bOne, 1, 1, M}, {"rows", 0, &bMany, u32(many.size()), G, M * 2}};
  if (rays) for (auto& q : sets) {
    auto p = mirrors(hall, setup(hall, L[q.l], *q.src, q.nSrc, 4, 0, 1), quick ? 1u << 24 : 1u << 27); save(std::string("paths_") + q.name + ".bin", p.data(), p.size() * sizeof(Path));
    for (int b = 0; b < BANDS; b++) { Setup s = setup(hall, L[q.l], *q.src, q.nSrc, b, brick[b], secs[b]); Curves c = grains(s, q.groups, q.paths * 1e6 * std::min(1., 1.2 / T60[b] + .25), true, 1000 + b * 10000); std::string t = std::string(q.name) + "_" + std::to_string(int(FREQ[b])) + ".f32"; save("grains_" + t, c.press.data(), c.press.size() * 4); save("energy_" + t, c.energy.data(), c.energy.size() * 4); fprintf(stderr, "  %s %.0f Hz, %.1f s\n", q.name, FREQ[b], seconds()); }
  }
  js += "}\n"; save("meta.json", js.data(), js.size()); fprintf(stderr, "done in %.1f s\n", seconds()); waitIdle(); fflush(stdout); _exit(0);
}
