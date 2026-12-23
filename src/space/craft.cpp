#include "craft.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_map>
using namespace gpu;

// ---- json
static const Json NOTHING;
const Json& Json::operator[](const char* k) const { for (auto& e : o) if (e.first == k) return e.second; return NOTHING; }
const Json& Json::operator[](size_t i) const { return i < a.size() ? a[i] : NOTHING; }
static Json value(const char*& p) {
  auto skip = [&] { while (*p && strchr(" \t\r\n,:", *p)) p++; }; skip(); Json j; j.set = true;
  auto text = [&] { std::string s; for (p++; *p && *p != '"'; p++) { if (*p == '\\' && p[1]) p++; s += *p; } if (*p) p++; return s; };
  if (*p == '{') { p++; for (skip(); *p && *p != '}'; skip()) { std::string k = text(); j.o.push_back({k, value(p)}); } if (*p) p++; }
  else if (*p == '[') { p++; for (skip(); *p && *p != ']'; skip()) j.a.push_back(value(p)); if (*p) p++; }
  else if (*p == '"') j.s = text();
  else if (!strncmp(p, "true", 4)) { j.n = 1; p += 4; } else if (!strncmp(p, "false", 5)) p += 5; else if (!strncmp(p, "null", 4)) { j.set = false; p += 4; }
  else { char* e; j.n = strtod(p, &e); p = e > p ? e : p + 1; }
  return j;
}
Json Json::parse(const std::string& t) { const char* p = t.c_str(); return value(p); }

u32 rgb9e5(f3 c) {
  auto lim = [](float v) { return std::min(std::max(v, 0.f), 65408.f); }; c = {lim(c.x), lim(c.y), lim(c.z)}; float top = std::max(c.x, std::max(c.y, c.z)); int e = std::max(-16, top > 0 ? int(std::floor(std::log2(top))) : -16) + 16; double d = std::pow(2., e - 24);
  if (int(top / d + .5) == 512) { d *= 2; e++; } auto q = [&](float v) { return u32(v / d + .5); }; return q(c.x) | q(c.y) << 9 | q(c.z) << 18 | u32(e) << 27;
}
static u32 packN(f3 n) { float s = std::abs(n.x) + std::abs(n.y) + std::abs(n.z); f2 p{n.x / s, n.y / s}; if (n.z < 0) p = {(1 - std::abs(p.y)) * (p.x >= 0 ? 1.f : -1.f), (1 - std::abs(p.x)) * (p.y >= 0 ? 1.f : -1.f)}; auto q = [](float v) { return u32(int(std::lround(std::min(1.f, std::max(-1.f, v)) * 32767)) & 0xffff); }; return q(p.x) | q(p.y) << 16; }

// ---- files
bool Craft::describe(const std::string& name) {
  std::vector<u8> d; if (!readFile(assetPath("craft/" + name + ".json"), d)) { fprintf(stderr, "craft: %s missing\n", name.c_str()); return false; }
  info = Json::parse(std::string(d.begin(), d.end())); mats.clear(); place.clear(); const Json& retro = info["retro"]; base = retro.set ? u32(retro["id_base"].n) : ~0u;
  static const std::map<std::string, int> kinds = {{"foil", FOIL}, {"cells", CELLS}, {"mirror", MIRROR}, {"metal", METAL}, {"paint", PAINT}, {"black", BLACK}, {"glass", GLASS}, {"retro", RETRO}, {"mesh", MESH}, {"ablative", ABLATIVE}}, grains = {{"turned", TURNED}, {"disc", DISC}, {"uv", ALONG_U}};
  for (auto& [id, j] : info["materials"].o) {
    Mat q{}; const Json &x = j["look"], &r = j["grain"]; auto k = kinds.find(j["kind"].s), gr = grains.find(r["type"].s); q.kind = k == kinds.end() ? PAINT : k->second; q.grain = gr == grains.end() ? NONE : gr->second; q.color = j["color"].vec(f3(.5f)); q.rough = j["rough"].num(.4f); q.metal = j["metal"].num(0);
    q.axis = r["axis"].vec({0, 1, 0}); q.stretch = r["stretch"].num(.75f); q.scratches = r["scratches"].num(0); q.crinkle = x["crinkle"].num(1); q.tilt = x["tilt"].num(q.kind == MIRROR ? .006f : .012f); q.gap = x["gap"].num(q.kind != MIRROR ? .012f : x["tiles"].set ? .006f : 0); q.aspect = x["aspect"].num(1); q.corner = x["corner"].num(q.kind == CELLS ? .06f : 0); q.bus = x["busbars"].num(3); q.busw = x["buswidth"].num(.02f); q.gapColor = x["gapcolor"].vec({.03f, .03f, .035f});
    q.wire = x["wire"].num(.02f); q.weave = x["weave"].num(0); q.ior = x["ior"].num(1.46f); q.haze = x["haze"][size_t(0)].num(.3f); q.hazeA = x["haze"][size_t(1)].num(.47f); q.hazeA *= q.hazeA; q.through = x["translucent"].num(0);
    if (x["patch"].set) { const Json& p = x["patch"]; q.corner = p["radius"].num(.33f); q.gapColor = p["color"].vec(q.color); q.busw = p["rough"].num(q.rough); }      // a round patch in every cell of uv: an antenna's elements
    if (x["perforation"].set) { const Json& p = x["perforation"]; q.wire = p["pitch"].num(.027f); q.weave = p["size"].num(.001f); q.stretch = p["scale"][size_t(0)].num(1); q.ior = p["scale"][size_t(1)].num(1); }      // rows of tiny holes that let the air out
    for (auto& t : j["tint"].a) if (q.tints < 8) { f3 c = t.a.at(1).vec({}); q.tint[q.tints++] = f4(float(t.a[0].n), c.x, c.y, c.z); } if (j["soot"].set) q.tints = -1; q.seed = hash1(u32(atoi(id.c_str())) * 77 + 5) * 97; place[u32(atoi(id.c_str()))] = u32(mats.size()); mats.push_back(q); } return true;
}
bool Craft::read(const std::string& name) {
  if (!loadRtm(assetPath("craft/" + name + ".rtm"), mesh)) return false;
  if (mesh.uv.empty()) mesh.uv.resize(mesh.p.size()); mesh.id.resize(mesh.idx.size() / 3); for (u32& k : mesh.id) { if (k >= base) k = place[base] | (k - base) << 8; else { auto p = place.find(k); k = p == place.end() ? 0 : p->second; } }
  // A corner that lies almost wholly in one flat face stands as that face does; else the turn of the small bevel beside it would bend the light over all of the plate
  { size_t n = mesh.p.size(); std::vector<f4> big(n); std::vector<f2> sum(n);      // a face weighs as much as its longest edge squared: thin splinters count too
    auto each = [&](auto f) { for (size_t t = 0; t < mesh.id.size(); t++) { const u32* k = &mesh.idx[t * 3]; f3 g = cross(mesh.p[k[1]] - mesh.p[k[0]], mesh.p[k[2]] - mesh.p[k[0]]); float a = len(g), l = 0; for (int j = 0; j < 3; j++) { f3 e = mesh.p[k[(j + 1) % 3]] - mesh.p[k[j]]; l = std::max(l, dot(e, e)); } if (a > 1e-14f) for (int j = 0; j < 3; j++) f(k[j], g * (1 / a), l); } };
    each([&](u32 k, f3 g, float a) { if (a > big[k].w) big[k] = f4(g.x, g.y, g.z, a); }); each([&](u32 k, f3 g, float a) { sum[k].x += a; if (dot(g, f3(big[k].x, big[k].y, big[k].z)) > .99998f) sum[k].y += a; });
    for (size_t k = 0; k < n; k++) { f3 g(big[k].x, big[k].y, big[k].z); float d = dot(g, mesh.n[k]); if (sum[k].y > .9f * sum[k].x && std::abs(d) > .5f) mesh.n[k] = d > 0 ? g : g * -1.f; } }
  lo = f3(1e9f); hi = f3(-1e9f); for (auto& p : mesh.p) { lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)}; } return true;
}

void Craft::drop(const char* group) {
  std::vector<bool> out(mats.size()); for (auto& k : info["groups"][group].a) out[place[u32(k.n)]] = true; size_t n = 0;
  for (size_t t = 0; t < mesh.id.size(); t++) if (!out[mesh.id[t] & 255]) { for (int k = 0; k < 3; k++) mesh.idx[n * 3 + k] = mesh.idx[t * 3 + k]; mesh.id[n++] = mesh.id[t]; } mesh.idx.resize(n * 3); mesh.id.resize(n);
}

// Whether an edge is cut, and how it is bent, depends on its two ends alone, so both triangles at it agree and no gap opens. Wires (bent) are cut finer, and the
// new point stands on the arc that the normals at both ends describe, if the surface runs on smoothly over the edge: if two triangles have the same two ends there
void Craft::refine(f3 eye, f3 fwd, float cone, float angle, float least, size_t most) {
  Mesh& q = mesh; bent.resize(mats.size()); std::vector<bool> wire(q.p.size()); std::vector<u32> same(q.p.size()); std::unordered_map<u64, u32> next; std::unordered_map<u64, u8> sides;      // same: one number for all corners at one place with one normal
  { struct H { size_t operator()(const std::array<float, 6>& a) const { u64 h = 1469598103934665603ull; for (float f : a) { u32 v; memcpy(&v, &f, 4); h = (h ^ v) * 1099511628211ull; h ^= h >> 31; } return h; } }; std::unordered_map<std::array<float, 6>, u32, H> at;
    for (size_t t = 0; t < q.id.size(); t++) if (bent[q.id[t] & 255]) for (int k = 0; k < 3; k++) wire[q.idx[t * 3 + k]] = true;
    for (u32 k = 0; k < q.p.size(); k++) same[k] = wire[k] ? at.try_emplace({q.p[k].x, q.p[k].y, q.p[k].z, q.n[k].x, q.n[k].y, q.n[k].z}, k).first->second : k; }
  auto key = [](u32 a, u32 b) { return u64(std::min(a, b)) << 32 | std::max(a, b); };
  auto cut = [&](u32 a, u32 b) { f3 A = q.p[a], B = q.p[b], m = (A + B) * .5f - eye; float d = len(m), l = len(A - B), fine = wire[a] && wire[b] ? .3f : 1.f; return l > std::max(least, angle * d) * fine * (dot(m, fwd) > cone * d - l ? 1.f : 6.f); };
  for (int round = 0; round < 12 && q.id.size() < most; round++) {
    sides.clear(); for (size_t t = 0; t < q.id.size(); t++) if (bent[q.id[t] & 255]) for (int k = 0; k < 3; k++) sides[key(same[q.idx[t * 3 + k]], same[q.idx[t * 3 + (k + 1) % 3]])]++;
    std::unordered_map<u64, u32> mid; std::vector<u32> idx, id; bool any = false; idx.reserve(q.idx.size() * 5 / 4); id.reserve(q.id.size() * 5 / 4);
    auto half = [&](u32 a, u32 b) {
      auto [it, fresh] = mid.try_emplace(key(a, b), u32(q.p.size())); if (!fresh) return it->second; f3 m = (q.p[a] + q.p[b]) * .5f; bool w = wire[a] && wire[b]; u64 k = key(same[a], same[b]);
      if (w) if (auto s = sides.find(k); s != sides.end() && s->second == 2) { f3 e = q.p[b] - q.p[a]; m = m - (q.n[a] * dot(e, q.n[a]) - q.n[b] * dot(e, q.n[b])) * .125f; }      // the middle of the cubic arc
      q.p.push_back(m); q.n.push_back(norm(q.n[a] + q.n[b])); q.uv.push_back({(q.uv[a].x + q.uv[b].x) * .5f, (q.uv[a].y + q.uv[b].y) * .5f}); wire.push_back(w); same.push_back(w ? next.try_emplace(k, it->second).first->second : it->second); return it->second; };
    auto put = [&](u32 a, u32 b, u32 c, u32 m) { idx.push_back(a); idx.push_back(b); idx.push_back(c); id.push_back(m); };
    for (size_t t = 0; t < q.id.size(); t++) {
      u32 v[3] = {q.idx[t * 3], q.idx[t * 3 + 1], q.idx[t * 3 + 2]}, m = q.id[t]; bool e[3]; int n = 0; for (int k = 0; k < 3; k++) n += e[k] = cut(v[k], v[(k + 1) % 3]); if (!n) { put(v[0], v[1], v[2], m); continue; } any = true;
      if (n == 3) { u32 a = half(v[0], v[1]), b = half(v[1], v[2]), c = half(v[2], v[0]); put(v[0], a, c, m); put(a, v[1], b, m); put(c, b, v[2], m); put(a, b, c, m); continue; }
      int k = 0; if (n == 1) while (!e[k]) k++; else while (e[(k + 2) % 3]) k++;      // the only edge to cut; or the first of two that follow each other
      u32 A = v[k], B = v[(k + 1) % 3], C = v[(k + 2) % 3], x = half(A, B); if (n == 1) { put(A, x, C, m); put(x, B, C, m); } else { u32 y = half(B, C); put(x, B, y, m); if (len(q.p[A] - q.p[y]) < len(q.p[x] - q.p[C])) { put(A, x, y, m); put(A, y, C, m); } else { put(A, x, C, m); put(x, y, C, m); } } }
    if (!any) break; q.idx.swap(idx); q.id.swap(id); }
}
std::vector<float> Craft::cubes(const Vtx* q, const u32* k, const u32* id, u32 ts) const {
  struct Sum { f3 lo{1e9f}, hi{-1e9f}, face, facet; }; std::vector<Sum> s; const u32 kind = place.at(base);
  for (u32 t = 0; t < ts; t++) {
    if ((id[t] & 255) != kind) continue; u32 c = id[t] >> 11, part = id[t] >> 8 & 7; if (part != 0 && part != 2) continue; if (c >= s.size()) s.resize(c + 1); Sum& o = s[c]; f3 a = q[k[t * 3]].p, b = q[k[t * 3 + 1]].p, d = q[k[t * 3 + 2]].p, n = cross(b - a, d - a);
    if (part == 2) { o.facet = o.facet + n; continue; } o.face = o.face + n; for (f3 p : {a, b, d}) { o.lo = {std::min(o.lo.x, p.x), std::min(o.lo.y, p.y), std::min(o.lo.z, p.z)}; o.hi = {std::max(o.hi.x, p.x), std::max(o.hi.y, p.y), std::max(o.hi.z, p.z)}; } }
  std::vector<float> r; for (const Sum& o : s) { f3 a = norm(o.face), n = norm(o.facet), c = (o.lo + o.hi) * .5f; if (dot(n, a) < 0) n = n * -1.f; f3 e = norm(n - a * dot(n, a)), h = o.hi - o.lo; float R = std::sqrt(dot(h, h) / 8); for (float v : {c.x, c.y, c.z, 0.f, a.x, a.y, a.z, R, e.x, e.y, e.z, 0.f}) r.push_back(v); } return r;      // the box of a round face: its three sides squared make 8 R squared
}
std::vector<Craft::Vtx> Craft::vertices() const { std::vector<Vtx> o(mesh.p.size()); for (size_t k = 0; k < o.size(); k++) o[k] = {mesh.p[k], packN(mesh.n[k]), mesh.uv[k], 0, 0}; return o; }
void Craft::upload(const Vtx* q, u32 vs, const u32* idx, const u32* id, u32 ts) {
  for (Buf* b : {&v, &i, &m, &mat, &tl.inst, &tl.scratch}) free(*b); free(as); free(tl.as); nv = vs; nt = ts; v = buffer(u64(nv) * sizeof(Vtx), GPU, q); i = buffer(nt * 12ull, GPU, idx); m = buffer(nt * 4ull, GPU, id); mat = buffer(mats); as = blas({{v.a, sizeof(Vtx), nv, i.a, nt}});
  Inst n; float I[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}; memcpy(n.m, I, 48); n.blas = as.a; tl = tlas(1); now([&](VkCommandBuffer c) { build(c, tl, {n}); });
}
