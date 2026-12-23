#include "hall.h"
#include <cstdio>
#include <cstdlib>
using namespace gpu;

struct Rec { u64 v, i; int lmx, lmy; u32 seed, yaw; };      // as in scene.glsl

void Hall::textures() {
  for (int i = 0; i < 3; i++) { const char* n[3] = {"brick", "wall", "stone"}; std::vector<u8> a, b; const std::string p = std::string("cistern/") + n[i]; if (!readFile(assetPath(p + "_a.raw"), a) || !readFile(assetPath(p + "_b.raw"), b)) quit("assets/" + p + "_a.raw or _b.raw is missing.");
    texA[i] = image2(2048, 2048, VK_FORMAT_R8G8B8A8_SRGB, 12); write(texA[i], a.data(), a.size()); genMips(texA[i]); texB[i] = image2(2048, 2048, VK_FORMAT_R8G8B8A8_UNORM, 12); write(texB[i], b.data(), b.size()); genMips(texB[i]); }
}
void Hall::load() {
  textures();
  ImgDesc nd; nd.w = nd.h = nd.d = 128; nd.f = VK_FORMAT_R8G8B8A8_UNORM; noise = image(nd); { struct { int d, n; } pc = {noise.u[0], 128}; now([&](VkCommandBuffer c) { run(c, comp("common/noise3d.comp"), pc, 32, 32, 32); }); }
  progress(.1f); geometry(); progress(.5f); lights(); progress(.8f); wave.init(); aa.init(g.w, g.h); mist = image2((g.w + 1) / 2, (g.h + 1) / 2, VK_FORMAT_R16G16B16A16_SFLOAT); params = buffer(4096 * 2, UPLOAD); if (gpu::hook("AACOUNT")) counter = buffer(16, READBACK);
}
void Hall::geometry() {
  cis::Heights H; const char* n[3] = {"brick", "wall", "stone"}; float tile[4] = {1.2f, 2.f, 1.f, 2.f};
  for (int i = 0; i < 4; i++) { H.tile[i] = tile[i]; if (i < 3) { std::vector<u8> d; readFile(assetPath(std::string("cistern/") + n[i] + "_h.raw"), d); H.h[i].resize(d.size() / 2); memcpy(H.h[i].data(), d.data(), d.size()); } }
  cis::build(sc, H); std::vector<u64> va[3], ia[3]; u64 tris = 0;
  for (int l = 0; l < 3; l++) for (auto& m : sc.mod) { auto& L = m.lod[l]; Buf v = buffer(L.v), i = buffer(L.i); keep.push_back(v); keep.push_back(i); va[l].push_back(v.a); ia[l].push_back(i.a); bl[l].push_back(blas({{v.a, sizeof(cis::Vtx), u32(L.v.size()), i.a, u32(L.i.size() / 3)}})); tris += L.i.size() / 3; L = {}; }
  // light map: every instance gets its module's rectangle in the atlas
  lmAt.resize(sc.inst.size()); std::vector<int> ord(sc.inst.size()); for (size_t i = 0; i < ord.size(); i++) ord[i] = int(i); std::stable_sort(ord.begin(), ord.end(), [&](int a, int b) { return sc.mod[sc.inst[a].module].lmH > sc.mod[sc.inst[b].module].lmH; });
  int x = 0, y = 0, rowH = 0; for (int i : ord) { auto& m = sc.mod[sc.inst[i].module]; if (x + m.lmW > LMW) { x = 0; y += rowH; rowH = 0; } lmAt[i] = {x, y}; x += m.lmW; rowH = std::max(rowH, m.lmH); } lmH = y + rowH;
  std::vector<Rec> r; for (size_t i = 0; i < sc.inst.size(); i++) for (int l = 0; l < 3; l++) { auto& q = sc.inst[i]; r.push_back({va[l][q.module], ia[l][q.module], lmAt[i].first, lmAt[i].second, u32(i * 2654435761u), u32(q.yaw)}); } recs = buffer(r);
  tl = tlas(u32(sc.inst.size()) + 4); tlFar = tlas(u32(sc.inst.size()) + 4); now([&](VkCommandBuffer c) { build(c, tlFar, instances({0, 0, 0}, true)); });
  fprintf(stderr, "cistern: %zu instances, %.1f M triangles in modules, light map %d x %d\n", sc.inst.size(), tris * 1e-6, LMW, lmH);
}
std::vector<gpu::Inst> Hall::instances(f3 eye, bool far, float detail) {
  std::vector<gpu::Inst> v; v.reserve(sc.inst.size() + 1);
  for (size_t i = 0; i < sc.inst.size(); i++) { auto& q = sc.inst[i]; int k = int(q.yaw) & 3; float c = k == 0 ? 1 : k == 2 ? -1 : 0, s = k == 1 ? 1 : k == 3 ? -1 : 0; float d = std::hypot(std::max(0.f, std::abs(eye.x - q.pos.x) - 2.5f), std::max(0.f, std::abs(eye.z - q.pos.z) - 2.5f)) + std::max(0.f, eye.y - 9); d *= detail; int l = far ? 2 : d < 11 ? 0 : d < 36 ? 1 : 2;
    gpu::Inst n; float m[12] = {c, 0, -s, q.pos.x, 0, 1, 0, q.pos.y, s, 0, c, q.pos.z}; memcpy(n.m, m, 48); n.custom = u32(i * 3 + l); n.mask = 1; n.blas = bl[l][q.module].a; v.push_back(n); }
  return v;
}
// ---- impulse responses for the source at 1.6 m (hanging drop) and at the water (crown); cached on disk
void Hall::lights() {
  struct Texel { f3 p; u32 n, xy; }; std::vector<Texel> tx; std::vector<u32> index(size_t(LMW) * lmH, ~0u);
  for (size_t i = 0; i < sc.inst.size(); i++) { auto& q = sc.inst[i]; auto& m = sc.mod[q.module]; int k = int(q.yaw) & 3; auto rot = [&](f3 v) { return k == 0 ? v : k == 1 ? f3(-v.z, v.y, v.x) : k == 2 ? f3(-v.x, v.y, -v.z) : f3(v.z, v.y, -v.x); };
    for (int y = 0; y < m.lmH; y++) for (int x = 0; x < m.lmW; x++) { auto& t = m.lm[size_t(y) * m.lmW + x]; if (t.mat == ~0u) continue; int ax = lmAt[i].first + x, ay = lmAt[i].second + y; index[size_t(ay) * LMW + ax] = u32(tx.size()); tx.push_back({rot(t.p) + q.pos, cis::packNormal(rot(t.n)), u32(ax) | u32(ay) << 16}); } }
  const float hs[2] = {1.6f, .035f}; const int SPP = gpu::hook("BAKE") ? atoi(gpu::hook("BAKE")) : 1536; Buf bt, bi, hist, dirs;
  ImgDesc sd; sd.layers = 6; sd.cube = true; sd.f = VK_FORMAT_R16_SFLOAT; sd.w = sd.h = 2048; shadow = image(sd); sd.w = sd.h = 1024; shadowM = image(sd); echo = image2(IRL * 3, ROWS, VK_FORMAT_R32G32B32A32_SFLOAT);
  u32 layout = 7; for (auto& i : sc.inst) layout = layout * 31 + u32(i.module);      // which column stands where: another order, another light map
  for (int k = 0; k < 2; k++) {
    ImgDesc d; d.w = LMW; d.h = lmH; d.layers = IRL; ir[k] = image(d); irDist[k] = image2(LMW, lmH, VK_FORMAT_R32_SFLOAT); irDir[k] = image2(LMW, lmH, VK_FORMAT_R16G16B16A16_SFLOAT); now([&](VkCommandBuffer c) { clear(c, ir[k]); clear(c, irDist[k]); clear(c, irDir[k]); });
    std::string cache = assetPath("cistern/echo_" + std::to_string(k) + "_" + std::to_string(lmH) + "_" + std::to_string(SPP) + "_" + std::to_string(int(cis::PITCH * 1e4f)) + "_" + std::to_string(layout) + ".bin"); std::vector<u8> f; const u64 L = u64(LMW) * lmH * 8, D = L / 2;
    if (readFile(cache, f) && f.size() == L * (IRL + 1) + D) { for (int l = 0; l < IRL; l++) write(ir[k], &f[L * l], L, l); write(irDir[k], &f[L * IRL], L); write(irDist[k], &f[L * (IRL + 1)], D); continue; }
    if (!bt.h) { bt = buffer(tx); bi = buffer(index); hist = buffer(u64(tx.size()) * BINS * 4); dirs = buffer(u64(tx.size()) * 16); }
    f3 src(0, hs[k], 0); now([&](VkCommandBuffer c) { vkCmdFillBuffer(c, hist.h, 0, VK_WHOLE_SIZE, 0); vkCmdFillBuffer(c, dirs.h, 0, VK_WHOLE_SIZE, 0); });
    struct { u64 tex, hist, dir, rec; f3 L; int tlas; u32 first, count, seedBase, spp; } pc = {bt.a, hist.a, dirs.a, recs.a, src, tlFar.as.idx, 0, u32(tx.size()), 0, 32};
    for (int s = 0; s < SPP; s += 32) { pc.seedBase = s + k * 100000; now([&](VkCommandBuffer c) { run(c, comp("cistern/bake.comp"), pc, (pc.count + 63) / 64); }); }
    struct { u64 tex, hist, dir, index; f3 L; int atlas, dist, dirs, w, h; u32 count; float scale; } st = {bt.a, hist.a, dirs.a, bi.a, src, ir[k].u[0], irDist[k].u[0], irDir[k].u[0], LMW, lmH, u32(tx.size()), 1.f / SPP}; now([&](VkCommandBuffer c) { run(c, comp("cistern/bake_store.comp"), st, (st.count + 63) / 64); });
    f.resize(L * (IRL + 1) + D); for (int l = 0; l < IRL; l++) read(ir[k], &f[L * l], L, l); read(irDir[k], &f[L * IRL], L); read(irDist[k], &f[L * (IRL + 1)], D); if (FILE* o = fopen(cache.c_str(), "wb")) { fwrite(f.data(), 1, f.size(), o); fclose(o); }
  }
  free(bt); free(bi); free(hist); free(dirs);
}

void Hall::prepare(Frame& f, const View& q, const Groove& gr, Params& p, const std::vector<gpu::Inst>& extra) {
  double rate = lightRate(q.scale), mv = q.needle - q.needle0; const bool dark = q.needle < 0; if (!dark) wave.update(f.c, f.slot, gr, q.needle - .5 * mv, mv, rate, q.range);
  f3 L(0, q.srcY, 0); auto in = instances(q.cam.pos, false, q.detail); in.insert(in.end(), extra.begin(), extra.end()); build(f.c, tl, in, f.slot);
  if (shadowY != q.srcY) { struct { f3 L; int tlas, dst, n, mirror; } pc = {L, tlFar.as.idx, shadow.u[0], shadow.w, 0}; Pipe* s = comp("cistern/shadow.comp"); run(f.c, s, pc, shadow.w / 8, shadow.w / 8, 6); pc.dst = shadowM.u[0]; pc.n = shadowM.w; pc.mirror = 1; if (L.y > .1f) run(f.c, s, pc, shadowM.w / 8, shadowM.w / 8, 6); shadowY = q.srcY; }
  barrier(f.c); stamp(f.c, "tlas, shadows");
  int k = q.srcY > .5f ? 0 : 1; struct { WaveRef w; int dst; f3 tint; } pc = {ref(wave), echo.u[0], {1.16f, .97f, .82f}}; if (!dark) { runPx(f.c, comp("cistern/echo.comp"), pc, IRL * 3, ROWS); barrier(f.c); stamp(f.c, "echo table"); }
  p = {}; const Cam& c = q.cam; p.pos = c.pos; p.fwd = c.fwd(); p.right = c.right(); p.up = c.upv(); p.ty = std::tan(c.fov * kPi / 360); p.tx = p.ty * f.w / f.h; p.L = L; p.wave = ref(wave); p.rec = recs.a; p.tlas = tl.as.idx; p.w = f.w; p.h = f.h; p.spare = gpu::hook("AASHOW") != nullptr; p.frame = int(f.t * 60);
  for (int i = 0; i < 3; i++) { p.texA[i] = texA[i].s; p.texB[i] = texB[i].s; } p.tile[0] = 1.2f; p.tile[1] = 2; p.tile[2] = 1; p.shadow = shadow.s; p.shadowM = shadowM.s; p.ir = ir[k].s; p.irDist = irDist[k].s; p.irDir = irDir[k].s; p.echo = echo.s; p.noise = noise.s; p.gobo = -1; p.open = q.open;
  p.motion = float(rate * std::abs(mv)); p.fog = q.fog; p.falloff = q.falloff; p.srcRadius = q.srcRadius; p.srcGain = dark ? 0 : q.srcGain; p.matter = q.matter; p.mistTex = mist.s; p.dark = dark; p.splash = q.splash; p.waves = q.waves; p.dropR = q.dropR; p.rainGain = q.rainGain; p.storm = q.storm; p.dropP = L; p.glint = q.glint; p.lensR = c.lens * .5f; p.lensF = c.focus > 0 ? c.focus : len(c.at - c.pos); p.giGain = q.echo; p.echoTint = q.echoTint; p.bare = q.bare; p.bed = q.bed; p.night = q.night; p.lid = q.lid; p.lidAge = q.lidAge; p.dusk = q.dusk; p.exposure = q.exposure;
}
u64 Hall::put(Frame& f, const Params& p) { static_assert(sizeof p <= 4096); const u64 at = 4096 * u64(f.slot); memcpy((u8*)params.p + at, &p, sizeof p); return params.a + at; }
void Hall::draw(Frame& f, u64 pa, float exposure, const char* v) {
  std::string n = std::string("cistern/") + v;
  struct { u64 b; int hdr, depth, id; u64 list; } pc = {pa, f.hdr.u[0], f.depth.u[0], aa.id.u[0], aa.list.a}; struct { u64 b; int dst; } mc = {pa, mist.u[0]}; runPx(f.c, comp((n + "_mist.comp").c_str()), mc, (f.w + 1) / 2, (f.h + 1) / 2); aa.begin(f.c); barrier(f.c); stamp(f.c, "mist"); runPx(f.c, comp((n + ".comp").c_str()), pc, f.w, f.h); barrier(f.c); stamp(f.c, "cistern");
  aa.find(f.c, f.hdr, exposure); aa.more(f.c, comp((n + "_edge.comp").c_str()), pc); barrier(f.c); stamp(f.c, "edges");
  if (counter.h) { static double last = -1; if (last >= 0) fprintf(stderr, "b%.2f: %.1f %% of the pixels refined\n", mus::bars(last), 100. * ((u32*)counter.p)[3] / f.w / f.h); last = f.t; VkBufferCopy r{0, 0, 16}; vkCmdCopyBuffer(f.c, aa.list.h, counter.h, 1, &r); }      // testing: AACOUNT=1, prints one frame late
}
