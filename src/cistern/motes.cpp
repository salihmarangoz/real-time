#include "motes.h"
#include <cstdio>
#include <cstdlib>
using namespace gpu;

void Motes::load(Hall& h) {
  hall = &h; motes = buffer(16 + 32ull * CAP); blocks = buffer(16 + 16ull * LIST); chunks = buffer(16 + 16ull * LIST); if (gpu::hook("MOTES")) counter = buffer(48, READBACK);
  ImgDesc d; d.w = d.h = d.d = 128; drift = image(d); d.w = d.h = d.d = 64; d.f = VK_FORMAT_R16_SFLOAT; crowd = image(d); disc = image2(256, 64, VK_FORMAT_R16G16B16A16_SFLOAT); pulse = image2(4096, 4, VK_FORMAT_R16G16B16A16_SFLOAT); crest = image2(512, 1, VK_FORMAT_R32_SFLOAT, 10);
  for (Img* i : {&deep, &deepW}) *i = image2((g.w + 255) / 256 * 32, (g.h + 255) / 256 * 32, VK_FORMAT_R32_SFLOAT, 6); ImgDesc o; o.w = o.h = 128; o.layers = 6; o.cube = true; o.mips = 6; o.f = VK_FORMAT_R32_SFLOAT; open = image(o);
  struct { int d, n; float veil; int src, crowd; } a = {drift.u[0], 128, 2.4f / 7.3f, -1, crowd.u[0]}; struct { int d, w, h; } b = {disc.u[0], disc.w, disc.hgt}; now([&](VkCommandBuffer c) { Pipe* p = comp("cistern/motes_drift.comp"); run(c, p, a, 32, 32, 32); barrier(c); a.src = drift.u[0]; run(c, p, a, 16, 16, 16); runPx(c, comp("cistern/motes_disc.comp"), b, b.w, b.h); });
  sum = image2(g.w, g.h, VK_FORMAT_R16G16B16A16_UNORM, 1, true); GfxDesc q; q.vs = "cistern/motes.vert"; q.fs = "cistern/motes.frag"; q.color = {VK_FORMAT_R16G16B16A16_UNORM}; q.blend = 1; q.topo = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST; draw = gfx(q);
}
static Dust look(Dust d) { if (const char* e = gpu::hook("DUST")) sscanf(e, "%f,%f,%f,%f,%f,%f,%f,%f", &d.gain, &d.many, &d.lens, &d.focus, &d.tail, &d.see, &d.grain, &d.most); if (const char* e = gpu::hook("DUST2")) sscanf(e, "%f,%f,%f,%f", &d.blaze, &d.near, &d.rich, &d.web); return d; }          // for exploring
Motes::Push Motes::push(const Frame& f, const View& v, const Dust& d, u64 params) const {
  const Cam& k = v.cam0; return {params, motes.a, blocks.a, chunks.a, k.pos, k.fwd(), k.right(), k.upv(), f.depth.s, deep.s, deepW.s, open.s, drift.s, crowd.s, pulse.s, crest.s, disc.s, d.lens * .5f, d.focus, d.many, d.gain, d.tail, d.see, d.grain, d.most, REACH, d.near, CAP, LIST, d.web, sum.s, 0, d.blaze, d.rich};
}
void Motes::find(Frame& f, const View& v, const Params& hp, u64 params, const char* lamps) {
  const Dust d = look(v.dust); if (d.gain <= 0) return;
  VkCommandBuffer c = f.c; Push p = push(f, v, d, params);
  // the farthest things in every part of the picture and of the lamp's sky, and what the light looks like to a mote
  Pipe* far = comp("cistern/motes_far.comp"); struct { int src, dst, k, kind; u64 b; } fp = {f.depth.u[0], deep.u[0], 8, 0, params}; const u32 none[4] = {256, 0, 1, 0}, nobody[4] = {0, 1, 0, 0}; vkCmdUpdateBuffer(c, blocks.h, 0, 16, none); vkCmdUpdateBuffer(c, chunks.h, 0, 16, none); vkCmdUpdateBuffer(c, motes.h, 0, 16, nobody);
  runPx(c, far, fp, deep.w, deep.hgt); fp.dst = deepW.u[0]; fp.kind = 2; runPx(c, far, fp, deep.w, deep.hgt); const bool moved = openY != hall->shadowY; if (moved) { fp = {hall->shadow.u[0], open.u[0], 16, 1, 0}; run(c, far, fp, 16, 16, 6); }
  if (!*lamps) { struct { WaveRef w; float reach, tail; int dst, src, crest[10]; } q = {hp.wave, REACH, d.tail, pulse.u[0], -1, {}}; for (int i = 0; i < 10; i++) q.crest[i] = crest.u[i]; Pipe* s = comp("cistern/motes_pulse.comp"); run(c, s, q, 4096 * 4 / 64); barrier(c); q.src = pulse.s; run(c, s, q, 1); }
  barrier(c); for (int i = 1; i < 6; i++) { for (Img* d : {&deep, &deepW}) { fp = {d->u[i - 1], d->u[i], 2, 0, 0}; runPx(c, far, fp, d->w >> i, d->hgt >> i); } if (moved) { fp = {open.u[i - 1], open.u[i], 2, 1, 0}; run(c, far, fp, std::max(16 >> i, 1), std::max(16 >> i, 1), 6); } barrier(c); } openY = hall->shadowY; stamp(c, "motes: maps");
  auto pass = [&](const char* name) { return comp((std::string("cistern/motes_") + name + lamps + ".comp").c_str()); }; run(c, pass("blocks"), p, (116 * 9 * 52 + 63) / 64); barrier(c);
  bind(c, pass("cells")); gpu::push(c, &p, sizeof p); vkCmdDispatchIndirect(c, blocks.h, 0); barrier(c); stamp(c, "motes: cells"); bind(c, pass("light")); gpu::push(c, &p, sizeof p); vkCmdDispatchIndirect(c, chunks.h, 0); barrier(c); stamp(c, "motes: light");
  if (counter.h) { static double last = -1; const u32* n = (const u32*)counter.p; if (last >= 0) fprintf(stderr, "b%.3f: %u blocks, %u chunks, %u motes\n", mus::bars(last), n[3], n[7], n[8] / 3); last = f.t; int i = 0; for (VkBuffer b : {blocks.h, chunks.h, motes.h}) { VkBufferCopy r{0, 16ull * i++, 16}; vkCmdCopyBuffer(c, b, counter.h, 1, &r); } }      // testing: MOTES=1, prints one frame late
  f.after = [this, p, c](const Img& picture) mutable { p.picture = picture.u[0]; beginRender(c, {{&sum, true}}); bind(c, draw); gpu::push(c, &p, sizeof p); vkCmdDrawIndirect(c, motes.h, 0, 1, 16); endRender(c); barrier(c); runPx(c, comp("cistern/motes_sum.comp"), p, sum.w, sum.hgt); };
}
