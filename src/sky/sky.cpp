#include "bolt.h"
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <tuple>
using namespace gpu;

namespace sky {
namespace {
const int N_AIR = 24, N_IN = 16, TAB = 384, AXIS_N = 208; const float AXIS_H = 13000, RANGE = 36000, THICK = 12;      // as in shaders/sky/bolt.glsl
struct Live {                                                        // SkyStroke in shaders/sky/bolt.glsl
  WaveRef wave; float gain, core; u64 fine, coarse, axis; int table, light; f3 foot; float top; int vis, echo, base, baseAt; f3 lo; float cell; int n[3], air, ground, groundAt, shade; float lead;
};
struct Params {                                                      // SkyParams
  int live, tlas, storm, detail, view, front, airView, noise, slope; float haze, rain, cloudGain, see, drift, halo, gridFront; f3 glow; float rate; f3 gridFrom; float motion; f3 lo; float cell; int n[3]; float sunE; f3 sun; int thread; Live s[LIVE];
};
static_assert(sizeof(Live) == 128 && offsetof(Params, s) == 144);
struct Mesh { Buf fine, coarse, axis, v, i; Accel as; };
struct Air { Vapour d; Img shape, bulk, under; Buf at; };            // a box of vapour, and what the shaders know of it (VapourBuf)
struct Box { Img response, arrive, vis, base, baseAt, ground, groundAt, shade; f3 lo; float cell = 80; };      // how the cloud round a stroke answers its light
const int BX = 96, BY = 80, BZ = 96, ROWS = 4096, GROUND = 64;       // as in shaders/sky/transport.glsl
}  // namespace

struct Sky::Impl {
  std::vector<Stroke> strokes; std::vector<Channel> ch; std::vector<Mesh> mesh; std::vector<Box> box; std::vector<Air> airs; Tlas tl; Wave wave[LIVE]; Img table[LIVE], light[LIVE], echo[LIVE], storm, detail, noise, slope, view, front, air, map, thread, wisps, glow, from; Buf params;
  f3 lo; float cell = 50; int n[3] = {512, 264, 512}; int in_ = -1;      // in_: the box of vapour that this frame's camera is in

  void build(const Channel& c, Mesh& m) {                             // buffers for the shaders, and round every piece a prism for rays to find it
    auto f = c.fine(); m.fine = buffer(f); m.coarse = buffer(c.coarse(N_AIR, N_IN)); std::vector<f3> ax(AXIS_N); auto& L = c.line[0]; size_t k = 0;
    for (int i = 0; i < AXIS_N; i++) { float y = AXIS_H * i / (AXIS_N - 1); while (k + 1 < L.size() && L[k].p.y < y) k++; f3 q = L[k].p; ax[i] = {q.x, q.z, 10}; }
    std::vector<f3> sm(ax); for (int i = 1; i + 1 < AXIS_N; i++) sm[i] = (ax[i - 1] + ax[i] * 2 + ax[i + 1]) / 4;
    for (auto& n : L) { float u = n.p.y / AXIS_H * (AXIS_N - 1); int i = int(u); if (i < 0 || i + 1 >= AXIS_N) continue; f3 q = mix(sm[i], sm[i + 1], u - i); float d = 10 + 1.5f * std::hypot(n.p.x - q.x, n.p.z - q.y); for (int j = i; j < i + 2; j++) sm[j].z = std::max(sm[j].z, d); }      // z: how far the kinks stray from the axis
    ax = sm; for (int i = 1; i + 1 < AXIS_N; i++) sm[i].z = (ax[i - 1].z + 2 * ax[i].z + ax[i + 1].z) / 4; m.axis = buffer(sm);
    std::vector<f3> v; std::vector<u32> ix; for (auto& s : f) {
      f3 e = norm(s.b - s.a), x = norm(cross(e, std::abs(e.y) < .8f ? f3(0, 1, 0) : f3(1, 0, 0))), y = cross(e, x); u32 b = u32(v.size());
      for (int end = 0; end < 2; end++) for (int j = 0; j < 3; j++) { float a = j * 2 * kPi / 3; v.push_back((end ? s.b + e * THICK : s.a - e * THICK) + (x * std::cos(a) + y * std::sin(a)) * (2 * THICK)); }
      const u32 t[24] = {0, 2, 1, 3, 4, 5, 0, 1, 4, 0, 4, 3, 1, 2, 5, 1, 5, 4, 2, 0, 3, 2, 3, 5}; for (u32 q : t) ix.push_back(b + q); }
    m.v = buffer(v); m.i = buffer(ix); m.as = blas({{m.v.a, 12, u32(v.size()), m.i.a, u32(ix.size() / 3), false}});
  }
  static Img vol(int x, int y, int z, VkFormat f) { ImgDesc d; d.w = x; d.h = y; d.d = z; d.f = f; return image(d); }
  // The vapour (shaders/sky/vapour.glsl): eddies, the pattern they leave at the cloud's edges, and the large shapes in every box
  void steam() {
    if (airs.empty()) return; const int F = 128, W = 256; Img pot = vol(F, F, F, VK_FORMAT_R32G32B32A32_SFLOAT), flow = vol(F, F, F, VK_FORMAT_R16G16B16A16_SFLOAT); ImgDesc wd; wd.w = wd.h = wd.d = W; wd.f = VK_FORMAT_R8G8B8A8_UNORM; wd.mips = 8; wisps = image(wd);
    struct { int src, dst, n, mode, z0; } e = {-1, pot.u[0], F, 0, 0}; now([&](VkCommandBuffer c) { run(c, comp("sky/eddies.comp"), e, F / 4, F / 4, F / 4); barrier(c); e = {pot.s, flow.u[0], F, 1, 0}; run(c, comp("sky/eddies.comp"), e, F / 4, F / 4, F / 4); });
    e = {flow.s, wisps.u[0], W, 2, 0}; for (; e.z0 < W; e.z0 += 32) now([&](VkCommandBuffer c) { run(c, comp("sky/eddies.comp"), e, W / 4, W / 4, 8); }); genMips(wisps); free(pot);
    for (auto& a : airs) { ImgDesc d; d.w = a.d.n[0]; d.h = a.d.n[1]; d.d = a.d.n[2]; d.f = VK_FORMAT_R8G8_UNORM; d.mips = 6; a.shape = image(d); struct { int flow, dst, z0, kind; int n[3]; f3 lo; float cell; } s = {flow.s, a.shape.u[0], 0, a.d.kind, {d.w, d.h, d.d}, a.d.lo, a.d.cell};
      for (; s.z0 < d.d; s.z0 += 32) now([&](VkCommandBuffer c) { run(c, comp("sky/shape.comp"), s, d.w / 8, d.h / 8, 8); }); genMips(a.shape);
      const int x = d.w / 4, y = d.h / 4, z = d.d / 4; a.under = vol(x, y, z, VK_FORMAT_R8_UNORM); ImgDesc h; h.w = d.w / 2; h.h = d.h / 2; h.d = d.d / 2; h.f = VK_FORMAT_R8_UNORM; h.mips = 5; a.bulk = image(h); struct { int shape, wisps, kind, under; f3 lo; float cell; int n[3], bulk; } b = {a.shape.s, wisps.s, a.d.kind, a.under.s, a.d.lo, a.d.cell, {d.w, d.h, d.d}, a.bulk.s}; a.at = buffer(sizeof b, GPU, &b);
      struct { u64 v; int dst; int n[3]; } k = {a.at.a, a.bulk.u[0], {h.w, h.h, h.d}}; now([&](VkCommandBuffer c) { run(c, comp("sky/bulk.comp"), k, h.w / 4, h.h / 4, h.d / 4); }); genMips(a.bulk);
      struct { u64 v; int dst, z0; int n[3]; } g = {a.at.a, a.under.u[0], 0, {x, y, z}}; for (; g.z0 < z; g.z0 += 16) now([&](VkCommandBuffer c) { run(c, comp("sky/under.comp"), g, x / 4, y / 4, 4); }); }
    free(flow);
  }
  // How much of a stroke's own light gets to every place of its box of vapour
  void shade(size_t i, Box& q) {
    const Air& a = airs[strokes[i].in]; int x = a.d.n[0] / 2, y = a.d.n[1] / 2, z = a.d.n[2] / 2; q.shade = vol(x, y, z, VK_FORMAT_R8_UNORM); struct { u64 v, seg; int dst, z0; int n[3]; } s = {a.at.a, mesh[i].coarse.a, q.shade.u[0], 0, {x, y, z}};
    for (; s.z0 < z; s.z0 += 16) now([&](VkCommandBuffer c) { run(c, comp("sky/shade.comp"), s, x / 4, y / 4, 4); });
  }
  // The light transport round every stroke (shaders/sky/transport.glsl): needs the storm and the strokes' pieces, nothing of a frame
  void bake() {
    const u32 N = BX * BY * BZ; Img rho[2], dir[2][2][12], phi[2][2]; for (int l = 0; l < 2; l++) { int x = BX >> l, y = BY >> l, z = BZ >> l; rho[l] = vol(x, y, z, VK_FORMAT_R16_SFLOAT); for (int k = 0; k < 2; k++) { phi[l][k] = vol(x, y, z, VK_FORMAT_R32G32_SFLOAT); for (auto& i : dir[l][k]) i = vol(x, y, z, VK_FORMAT_R16G16B16A16_SFLOAT); } }      // 1: cells twice as wide
    Buf seen = buffer(40ull * N), tents = buffer(64ull * N); u64 b = params.a; Params p{}; p.storm = storm.s; p.detail = detail.s; p.noise = noise.s; p.slope = slope.s; p.lo = lo; p.cell = cell; memcpy(p.n, n, 12); memcpy(params.p, &p, sizeof p);
    for (size_t i = 0; i < strokes.size(); i++) {
      Box q; q.cell = strokes[i].cell; auto& L = ch[i].line[0]; f3 c; float m = 0; for (size_t k = ch[i].airNodes - 1; k < L.size(); k++) { c += L[k].p; m++; } c = c / m; q.lo = {c.x - BX * q.cell / 2, strokes[i].from > 0 ? std::max(900.f, c.y - BY * q.cell / 2) : 900.f, c.z - BZ * q.cell / 2};
      q.response = vol(BX, BY, BZ * 4, VK_FORMAT_R16G16B16A16_SFLOAT); q.arrive = vol(BX, BY, BZ, VK_FORMAT_R32_SFLOAT); q.vis = vol(BX, BY, BZ, VK_FORMAT_R8G8_UNORM);
      now([&](VkCommandBuffer c) { clear(c, q.arrive, -1); vkCmdFillBuffer(c, tents.h, 0, VK_WHOLE_SIZE, 0); }); int last = 0;
      for (int l = 1; l >= 0; l--) { const int X = BX >> l, Y = BY >> l, Z = BZ >> l; const float C = q.cell * (1 << l);
        struct { u64 b, seen, seg; int rho, vis, mode; int n[3]; float cell; f3 lo; u64 vapour; } f = {b, seen.a, mesh[i].coarse.a, rho[l].u[0], q.vis.u[0], 0, {X, Y, Z}, C, q.lo, strokes[i].in < 0 ? 0 : airs[strokes[i].in].at.a};
        now([&](VkCommandBuffer c) { run(c, comp("sky/first.comp"), f, X / 4, Y / 4, Z / 4); barrier(c); f.mode = 1; f.rho = rho[l].s; run(c, comp("sky/first.comp"), f, X / 4, Y / 4, Z / 4); for (auto& x : phi[l]) clear(c, x); for (auto& x : dir[l][0]) clear(c, x); });
        struct { u64 seen, tents, seg; int rho, arrive, phi, phiNew, total, src[12], dst[12], mode; int n[3]; float cell, step, tau, fine; f3 lo; } s = {seen.a, tents.a, mesh[i].coarse.a, rho[l].s, q.arrive.u[0]}; s.total = phi[1][last].s; s.mode = !l; s.n[0] = X; s.n[1] = Y; s.n[2] = Z; s.cell = C; s.fine = q.cell * .75f; s.lo = q.lo;
        for (int a = 0; s.tau < 22900;) now([&](VkCommandBuffer c) { for (int k = 0; k < 32 && s.tau < 22900; k++, a = !a) {      // late light is smooth: longer steps
          s.step = s.fine * (l || s.tau > 9000 ? 2 : 1); s.phi = phi[l][a].s; s.phiNew = phi[l][!a].u[0]; for (int j = 0; j < 12; j++) { s.src[j] = dir[l][a][j].s; s.dst[j] = dir[l][!a][j].u[0]; }
          run(c, comp("sky/stream.comp"), s, X / 4, Y / 4, Z / 4); barrier(c); s.tau += s.step; last = !a; } }); }
      struct { u64 tents; int dst; int n[3]; } st = {tents.a, q.response.u[0], {BX, BY, BZ}}; now([&](VkCommandBuffer c) { run(c, comp("sky/store.comp"), st, BX / 4, BY / 4, BZ); });
      q.base = vol(BX, BZ, 4, VK_FORMAT_R16G16B16A16_SFLOAT); q.ground = vol(GROUND, GROUND, 4, VK_FORMAT_R16G16B16A16_SFLOAT); q.baseAt = image2(BX, BZ, VK_FORMAT_R32G32B32A32_SFLOAT); q.groundAt = image2(GROUND, GROUND, VK_FORMAT_R32G32B32A32_SFLOAT);
      struct { u64 seen, seg; int response, arrive, dst, at, mode; int n[3]; float cell; f3 lo; } gr = {seen.a, mesh[i].coarse.a, q.response.s, q.arrive.s, q.base.u[0], q.baseAt.u[0], 0, {BX, BY, BZ}, q.cell, q.lo}; now([&](VkCommandBuffer c) { run(c, comp("sky/base.comp"), gr, BX / 8, BZ / 8); barrier(c);
        gr.response = q.base.s; gr.arrive = q.baseAt.s; gr.dst = q.ground.u[0]; gr.at = q.groundAt.u[0]; gr.mode = 1; run(c, comp("sky/base.comp"), gr, GROUND / 8, GROUND / 8); }); if (strokes[i].in >= 0) shade(i, q); box.push_back(q); }
    for (int l = 0; l < 2; l++) { free(rho[l]); for (int k = 0; k < 2; k++) { free(phi[l][k]); for (auto& i : dir[l][k]) free(i); } } free(seen); free(tents);
  }
  void load() {
    auto clock = [t0 = std::chrono::steady_clock::now()] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
    for (auto& s : strokes) { ch.push_back(makeChannel(s)); mesh.emplace_back(); build(ch.back(), mesh.back()); }
    tl = tlas(LIVE); for (int i = 0; i < LIVE; i++) { wave[i].init(); ImgDesc d; d.w = d.h = TAB; d.layers = 4; table[i] = image(d); }
    ImgDesc nd; nd.w = nd.h = nd.d = 128; nd.f = VK_FORMAT_R8G8B8A8_UNORM; nd.mips = 6; noise = image(nd); detail = image(nd); slope = image(nd); struct { int d, n, s; } np = {noise.u[0], 128, -1}; now([&](VkCommandBuffer c) { run(c, comp("common/noise3d.comp"), np, 32, 32, 32); np.d = detail.u[0]; run(c, comp("sky/detail.comp"), np, 32, 32, 32); genMips(c, detail); genMips(c, noise); np = {slope.u[0], 128, detail.s}; run(c, comp("sky/detail.comp"), np, 32, 32, 32); genMips(c, slope); });
    std::vector<u8> f; if (!readFile(assetPath("sky/storm.bin"), f) || memcmp(f.data(), "SKY1", 4)) quit("assets/sky/storm.bin is missing.");
    memcpy(n, &f[4], 12); memcpy(&lo, &f[16], 12); memcpy(&cell, &f[28], 4); const u64 vb = 2ull * n[0] * n[1] * n[2]; Img body = vol(n[0], n[1], n[2], VK_FORMAT_R16_SFLOAT); write(body, &f[32], vb); storm = vol(n[0], n[1], n[2], VK_FORMAT_R16_SFLOAT);
    struct { int src, dst, y0, mode; int n[3]; f3 lo; float cell, size, amp; } pc = {0, 0, 0, 0, {n[0], n[1], n[2]}, lo, cell, 0, 0}; Img* in = &body, *to = &storm;
    for (auto [mode, size, amp] : {std::tuple{0, 0.f, 0.f}, {1, 1150.f, 380.f}, {2, 560.f, 190.f}, {3, 285.f, 95.f}, {9, 0.f, 0.f}}) { pc.src = in->s; pc.dst = to->u[0]; pc.mode = mode; pc.size = size; pc.amp = amp; for (pc.y0 = 0; pc.y0 < n[1]; pc.y0 += 24) now([&](VkCommandBuffer c) { run(c, comp("sky/storm.comp"), pc, n[0] / 8, 3, n[2] / 4); }); std::swap(in, to); }
    if (in != &storm) std::swap(storm, body); free(body);
    const int F = gpu::hook("FULL") ? 1 : 2; view = image2(g.w / F, g.h / F, VK_FORMAT_R16G16B16A16_SFLOAT); air = image2(g.w / F, g.h / F, VK_FORMAT_R16G16B16A16_SFLOAT); front = image2(g.w / F, g.h / F, VK_FORMAT_R32_SFLOAT); thread = image2(g.w / F, g.h / F, VK_FORMAT_R16G16B16A16_SFLOAT); if (!airs.empty()) { glow = vol(g.w / 8, g.h / 8, 128, VK_FORMAT_R16G16B16A16_SFLOAT); from = vol(g.w / 8, g.h / 8, 128, VK_FORMAT_R16G16B16A16_SFLOAT); } params = buffer(sizeof(Params) * 2, UPLOAD);
    for (int i = 0; i < LIVE; i++) { light[i] = vol(BX, BY, BZ, VK_FORMAT_R16G16B16A16_SFLOAT); echo[i] = image2(12, ROWS, VK_FORMAT_R32G32B32A32_SFLOAT); } steam(); double shaped = clock(); bake(); double baked = clock(); for (auto s : {"sky/table.comp", "sky/view.comp", "sky/echo.comp", "sky/light.comp"}) comp(s);
    size_t t = 0; for (auto& c : ch) t += c.fine().size(); fprintf(stderr, "sky: storm %.1f s, light transport round %zu strokes (%zu pieces) %.1f s\n", shaped, ch.size(), t, baked - shaped);
  }
  void update(VkCommandBuffer c, int slot, const Now& w) {
    Params p{}; std::vector<Inst> in; p.live = std::min(int(w.flash.size()), LIVE);
    for (int i = 0; i < p.live; i++) { auto& f = w.flash[i]; Live& l = p.s[i]; Mesh& m = mesh[f.stroke]; const Stroke& s = strokes[f.stroke]; wave[i].update(c, slot, *f.groove, f.x, f.motion, w.rate, RANGE);
      l.wave = ref(wave[i]); l.gain = f.gain; l.core = f.core; l.lead = f.lead; l.fine = m.fine.a; l.coarse = m.coarse.a; l.axis = m.axis.a; l.foot = {s.x, s.ground, s.z}; l.top = s.top; l.table = table[i].s; l.air = s.from <= 0; Box& b = box[f.stroke]; l.light = light[i].s; l.vis = b.vis.s; l.echo = echo[i].s; l.base = b.base.s; l.baseAt = b.baseAt.s; l.ground = b.ground.s; l.groundAt = b.groundAt.s; l.shade = b.shade.h ? b.shade.s : -1; l.lo = b.lo; l.cell = b.cell; l.n[0] = BX; l.n[1] = BY; l.n[2] = BZ;
      Inst q; float M[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}; memcpy(q.m, M, 48); q.custom = u32(i); q.blas = m.as.a; q.twoSided = false; in.push_back(q); }
    gpu::build(c, tl, in, slot); p.tlas = tl.as.idx; p.storm = storm.s; p.detail = detail.s; p.noise = noise.s; p.slope = slope.s; p.view = view.s; p.front = front.s; p.airView = air.s;
    p.haze = w.haze; p.rain = w.rain; p.cloudGain = w.cloudGain; p.see = w.channel; p.halo = w.halo; p.drift = float(w.drift); p.glow = w.glow * w.glowLevel; p.gridFrom = w.gridFrom; p.gridFront = w.gridFront; p.rate = float(w.rate); p.sun = norm(w.sun); p.sunE = w.sunLight; p.thread = w.vapour < 0 ? -1 : thread.s; in_ = w.vapour; p.lo = lo; p.cell = cell; memcpy(p.n, n, 12);
    memcpy((u8*)params.p + sizeof(Params) * slot, &p, sizeof p); barrier(c); stamp(c, "sky: waves, tlas");
    for (int i = 0; i < p.live; i++) { struct { u64 b; int dst, stroke; } pc = {params.a + sizeof(Params) * slot, table[i].u[0], i}; runPx(c, comp("sky/table.comp"), pc, TAB, TAB);
      struct { WaveRef w; int dst; float gain; } e = {p.s[i].wave, echo[i].u[0], p.s[i].gain}; run(c, comp("sky/echo.comp"), e, 3, ROWS / 16); } barrier(c); stamp(c, "sky: tables");
    for (int i = 0; i < p.live; i++) { Box& b = box[w.flash[i].stroke]; struct { int response, arrive, echo, dst; int n[3]; } pc = {b.response.s, b.arrive.s, echo[i].s, light[i].u[0], {BX, BY, BZ}}; run(c, comp("sky/light.comp"), pc, BX / 4, BY / 4, BZ / 4); } barrier(c); stamp(c, "sky: light in the cloud");
  }
  void look(VkCommandBuffer c, int slot, const Cam& m, int w, int h) {
    float ty = std::tan(m.fov * kPi / 360); if (in_ >= 0) { struct { u64 b, v; int dst, from; f3 pos, fwd, right, up; float tx, ty; } gl = {params.a + sizeof(Params) * slot, airs[in_].at.a, glow.u[0], from.u[0], m.pos, m.fwd(), m.right(), m.upv(), ty * w / h, ty}; run(c, comp("sky/glow.comp"), gl, (glow.w + 7) / 8, (glow.hgt + 7) / 8, glow.d / 4); barrier(c); stamp(c, "sky: light in the vapour");
      struct { u64 b, v; int dst, front, air, thread, glow, from, w, h; f3 pos, fwd, right, up; float tx, ty; } pc = {gl.b, gl.v, view.u[0], front.u[0], air.u[0], thread.u[0], glow.s, from.s, view.w, view.hgt, m.pos, m.fwd(), m.right(), m.upv(), ty * w / h, ty};
      runPx(c, comp("sky/vapour.comp"), pc, view.w, view.hgt); barrier(c); stamp(c, "sky: vapour"); return; }
    struct { u64 b; int dst, front, air, w, h; f3 pos, fwd, right, up; float tx, ty; } pc = {params.a + sizeof(Params) * slot, view.u[0], front.u[0], air.u[0], view.w, view.hgt, m.pos, m.fwd(), m.right(), m.upv(), ty * w / h, ty};
    runPx(c, comp("sky/view.comp"), pc, view.w, view.hgt); barrier(c); stamp(c, "sky: clouds");
  }
};

int  Sky::add(const Stroke& s) { if (!p) p = new Impl; auto& v = p->strokes; auto i = std::find(v.begin(), v.end(), s); if (i == v.end()) i = v.insert(i, s); return int(i - v.begin()); }
int  Sky::vapour(const Vapour& v) { if (!p) p = new Impl; p->airs.push_back({v}); return int(p->airs.size()) - 1; }
void Sky::load() { if (!p) p = new Impl; p->load(); }
void Sky::update(VkCommandBuffer c, int slot, const Now& n) { p->update(c, slot, n); }
void Sky::view(VkCommandBuffer c, int slot, const Cam& m, int w, int h) { p->look(c, slot, m, w, h); }
u64  Sky::params(int slot) const { return p->params.a + sizeof(Params) * slot; }
f3   Sky::at(int i, float s, float smooth) const { return p->ch[i].at(s, smooth); }
}  // namespace sky
