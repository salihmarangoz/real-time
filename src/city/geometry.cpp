#include "room.h"
#include <cstdio>
#include <dirent.h>
#include <map>
#include <unordered_map>
#include <unordered_set>
using namespace gpu;

namespace city {
u32 packN(f3 n) {                                       // octahedral, as unpackN() in bindless.glsl
  float s = std::abs(n.x) + std::abs(n.y) + std::abs(n.z); if (s <= 0) return 0; float x = n.x / s, y = n.y / s; if (n.z < 0) { float a = (1 - std::abs(y)) * (x >= 0 ? 1 : -1), b = (1 - std::abs(x)) * (y >= 0 ? 1 : -1); x = a; y = b; }
  auto q = [](float v) { return u32(u16(int16_t(std::lround(std::min(1.f, std::max(-1.f, v)) * 32767)))); }; return q(x) | q(y) << 16;
}
// tiles grow with the distance from the origin, so that there are a few hundred of them with a few ten thousand triangles each
u32 tileOf(f3 c) { float r = std::hypot(c.x, c.z); int l = r < 2600 ? 0 : r < 6500 ? 1 : r < 17000 ? 2 : 3; const float S[4] = {400, 1000, 3600, 16000}; return u32(l) << 28 | u32(int(std::floor(c.x / S[l])) + 512) << 14 | u32(int(std::floor(c.z / S[l])) + 512); }

void build(Model& M) {
  std::vector<std::string> files; if (DIR* d = opendir(assetPath("city").c_str())) { while (dirent* e = readdir(d)) { std::string n = e->d_name; if (n.size() > 4 && n.substr(n.size() - 4) == ".rtm" && n.compare(0, 4, "tree")) files.push_back("city/" + n); } closedir(d); } std::sort(files.begin(), files.end());
  auto& part = M.part; std::unordered_map<u64, Lamp> wall;
  for (auto& f : files) {
    Mesh m; if (!loadRtm(assetPath(f), m)) continue; size_t T = m.idx.size() / 3; std::vector<u32> key(T), ord(T); std::map<u32, u32> cnt;
    std::vector<u8> gone(T, 0); auto thin = [&](size_t i) { if (m.id.empty() || (m.id[i] & 15) != 6) return false; f3 a = m.p[m.idx[i * 3]], b = m.p[m.idx[i * 3 + 1]], c = m.p[m.idx[i * 3 + 2]]; auto d = [](f3 a, f3 b) { return std::hypot(a.x - b.x, a.z - b.z); }; return std::max(d(a, b), std::max(d(b, c), d(a, c))) < .16f && std::max(a.y, std::max(b.y, c.y)) - std::min(a.y, std::min(b.y, c.y)) > 2; };
    std::unordered_set<u32> off; bool houses = f.find("buildings") != f.npos, small = f.find("street") != f.npos; if (houses || small) for (size_t i = 0; i < T; i++) if (onSite(m.p[m.idx[i * 3]]) || onSite(m.p[m.idx[i * 3 + 1]]) || onSite(m.p[m.idx[i * 3 + 2]])) { if (houses) off.insert(m.id[i] >> 4); else gone[i] = 2; } if (off.size()) for (size_t i = 0; i < T; i++) if (off.count(m.id[i] >> 4)) gone[i] = 2;      // whole houses make room for the one of bars 67-68
    for (size_t i = 0; i < T; i++) { if (!gone[i]) gone[i] = thin(i); key[i] = tileOf((m.p[m.idx[i * 3]] + m.p[m.idx[i * 3 + 1]] + m.p[m.idx[i * 3 + 2]]) / 3); if (gone[i]) key[i] = ~0u; else cnt[key[i]]++; }
    u32 s = 0; for (auto& c : cnt) { u32 n = c.second; c.second = s; s += n; } { auto at = cnt; for (size_t i = 0; i < T; i++) if (!gone[i]) ord[at[key[i]]++] = u32(i); } size_t kept = s;
    std::vector<u32> where(m.p.size(), ~0u), stamp(m.p.size(), ~0u);
    for (size_t a = 0; a < kept;) { u32 k = key[ord[a]]; Part& q = part[k]; size_t b = a;
      for (; b < kept && key[ord[b]] == k; b++) { u32 t = ord[b]; for (int c = 0; c < 3; c++) { u32 v = m.idx[size_t(t) * 3 + c]; if (stamp[v] != k) { stamp[v] = k; where[v] = u32(q.p.size()); q.p.push_back(m.p[v]); q.n.push_back(m.n.empty() ? 0 : packN(m.n[v])); q.uv.push_back(m.uv.empty() ? f2{m.p[v].x, m.p[v].z} : m.uv[v]); } q.idx.push_back(where[v]); } q.id.push_back(m.id.empty() ? 12 : m.id[t]); }
      a = b; }
    if (!m.id.empty()) for (size_t i = 0; i < T; i++) if (gone[i] == 1) {                    // hangers of the bridges, 14 cm thick, are drawn as lines
      f3 v[3]; for (int c = 0; c < 3; c++) v[c] = m.p[m.idx[i * 3 + c]]; f3 p = (v[0] + v[1] + v[2]) / 3; Line* l = nullptr; for (auto& q : M.lines) if (std::hypot(q.a.x - p.x, q.a.z - p.z) < .3f) l = &q; if (!l) { M.lines.push_back({{p.x, 1e9f, p.z}, {p.x, -1e9f, p.z}, .07f}); l = &M.lines.back(); } for (auto& q : v) { l->a.y = std::min(l->a.y, q.y); l->b.y = std::max(l->b.y, q.y); } }
    if (!m.id.empty()) for (size_t i = 0; i < T; i++) if ((m.id[i] & 15) == 0 && gone[i] != 2) {       // walls with windows, summed per building and direction
      f3 a = m.p[m.idx[i * 3]], b = m.p[m.idx[i * 3 + 1]], c = m.p[m.idx[i * 3 + 2]], n = cross(b - a, c - a), p = (a + b + c) / 3; float A = len(n) * .5f; if (A < 2 || std::abs(p.x) > 8000 || std::abs(p.z) > 8000) continue; if (!m.n.empty() && dot(n, m.n[m.idx[i * 3]]) < 0) n = n * -1.f;
      Lamp& w = wall[u64(m.id[i] >> 4) << 3 | u64(int(std::floor(std::atan2(n.z, n.x) / kPi * 4 + 8.5)) & 7)]; w.p += p * A; w.c += n * .5f; w.i += A; }
    fprintf(stderr, "%s: %.2f M triangles\n", f.c_str(), T * 1e-6);
  }
  for (auto& w : wall) if (w.second.i > 30) { Lamp l = w.second; l.p = l.p / l.i; l.c = norm(l.c); l.i *= -.0007f; M.facades.push_back(l); }
  u64 V = 0, T = 0; for (auto& p : part) { V += p.second.p.size(); T += p.second.id.size(); }
  M.idx = buffer(T * 12); M.id = buffer(T * 4); M.nrm = buffer(V * 4); M.uv = buffer(V * 8); Buf pos = buffer(V * 12); auto& tiles = M.tile; u64 v = 0, t = 0; size_t k = 0;
  for (auto& it : part) { Part& p = it.second; u32 nv = u32(p.p.size()), nt = u32(p.id.size()); write(M.idx, p.idx.data(), nt * 12ull, t * 12); write(M.id, p.id.data(), nt * 4ull, t * 4); write(M.nrm, p.n.data(), nv * 4ull, v * 4); write(M.uv, p.uv.data(), nv * 8ull, v * 8); write(pos, p.p.data(), nv * 12ull, v * 12);
    M.bl.push_back(blas({{pos.a + v * 12, 12, nv, M.idx.a + t * 12, nt}})); tiles.push_back({M.idx.a + t * 12, M.nrm.a + v * 4, M.uv.a + v * 8, M.id.a + t * 4});
    Inst n; float m[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}; memcpy(n.m, m, 48); n.custom = u32(tiles.size() - 1); n.mask = 1; n.blas = M.bl.back().a; M.inst.push_back(n); v += nv; t += nt; if (++k % 32 == 0) progress(.1f + .5f * k / part.size()); }
  const char* kinds[3] = {"broad", "pine", "cypress"}; for (int k = 0; k < 9; k++) {      // trees: three kinds, each in three grades of detail
    Mesh m; if (!loadRtm(assetPath(std::string("city/tree_") + kinds[k / 3] + (k % 3 ? k % 3 > 1 ? "_2" : "_1" : "") + ".rtm"), m)) continue; std::vector<u32> n; for (auto& q : m.n) n.push_back(packN(q)); Buf* b = new Buf[5]{buffer(m.p), buffer(m.idx), buffer(n), buffer(m.uv), buffer(m.id)};
    M.bl.push_back(blas({{b[0].a, 12, u32(m.p.size()), b[1].a, u32(m.idx.size() / 3)}})); M.tree[k] = {M.bl.back().a, u32(tiles.size())}; tiles.push_back({b[1].a, b[2].a, b[3].a, b[4].a}); }
  { std::vector<u8> d; if (readFile(assetPath("city/trees.bin"), d)) { M.trees.resize(d.size() / sizeof(Tree)); memcpy(M.trees.data(), d.data(), M.trees.size() * sizeof(Tree)); } std::erase_if(M.trees, [](const Tree& q) { return onSite({q.x, 0, q.z}); }); if (readFile(assetPath("room/green.bin"), d)) { size_t n = M.trees.size(); M.trees.resize(n + d.size() / sizeof(Tree)); memcpy(&M.trees[n], d.data(), d.size()); } }      // what grows below its lane
  free(pos); M.tiles = buffer(tiles); M.tl = tlas(u32(M.inst.size() + M.trees.size()) + 8); now([&](VkCommandBuffer c) { gpu::build(c, M.tl, M.inst); }); u64 as = 0; for (auto& b : M.bl) as += b.buf.size;
  fprintf(stderr, "city: %.2f M triangles in %zu tiles, %zu trees, %.0f MB to trace, %.0f MB of attributes, %zu hangers\n", T * 1e-6, tiles.size(), M.trees.size(), as * 1e-6, (T * 16 + V * 12) * 1e-6, M.lines.size());
}
void plant(Model& M, const std::vector<View>& views) {
  const float RAD[3] = {.36f, .26f, .11f}; int count[3] = {};
  for (auto& q : M.trees) {
    float px = 0; for (auto& e : views) px = std::max(px, e.px * q.h / std::max(1.f, len(f3(q.x, q.y, q.z) - e.pos))); int k = int(q.kind), l = px > 90 ? 0 : px > 18 ? 1 : 2; auto& t = M.tree[k * 3 + l]; if (!t.blas) continue; count[l]++;
    float s = q.r / RAD[k], c = std::cos(q.yaw), a = std::sin(q.yaw), w[12] = {c * s, 0, -a * s, q.x, 0, q.h, 0, q.y, a * s, 0, c * s, q.z}; Inst n; memcpy(n.m, w, 48); n.custom = t.tile; n.mask = 1; n.blas = t.blas; M.inst.push_back(n); }
  dress(M, views); M.part.clear(); free(M.tiles); M.tiles = buffer(M.tile); now([&](VkCommandBuffer c) { gpu::build(c, M.tl, M.inst); }); fprintf(stderr, "city: trees near, middle, far: %d, %d, %d\n", count[0], count[1], count[2]);
}
}  // namespace city
