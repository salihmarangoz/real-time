// Antialiasing without history: one ray per pixel first, then more rays only where the picture has an edge.
// A world's main shader ends with #include "aa.glsl" (see there); a second file main_edge.comp defines EDGE and includes it.
//   aa.init(g.w, g.h) in load(); then per frame: aa.begin(c); run main; barrier; aa.find(c, f.hdr, exposure); aa.more(c, pipeEdge, pc); barrier
#pragma once
#include "gpu.h"
struct Aa {
  gpu::Img id; gpu::Buf list; int w = 0, h = 0;                     // id: object and normal per pixel (r32ui); list: {dispatch x, y, z, count, pixels...}, long enough for all of them
  void init(int W, int H) { w = W; h = H; id = gpu::image2(W, H, VK_FORMAT_R32_UINT); list = gpu::buffer(16 + 4ull * W * H); }
  void begin(VkCommandBuffer c) { u32 z[4] = {0, 1, 1, 0}; vkCmdUpdateBuffer(c, list.h, 0, 16, z); gpu::barrier(c); }
  void find(VkCommandBuffer c, const gpu::Img& hdr, float exposure, float contrast = .16f, float edge = .02f) {      // steps in tone that count: on one surface, between two
    struct { u64 list; int hdr, id, w, h; float exposure, contrast, edge; } p = {list.a, hdr.s, id.s, w, h, exposure, contrast, edge}; gpu::runPx(c, gpu::comp("common/edges.comp"), p, w, h); gpu::barrier(c); }
  // for an edge pass that defines AA_SPREAD; most, budget: its AA_MORE and AA_BUDGET
  void spread(VkCommandBuffer c, int most = 7, float budget = 1) { struct { u64 list; int w, h, most; float budget; } p = {list.a, w, h, most, budget}; gpu::run(c, gpu::comp("common/spread.comp"), p, 1); gpu::barrier(c); }
  u32 count() { u32 z[4]; gpu::read(list, z, 16); return z[3]; }    // debugging
  template <class T> void more(VkCommandBuffer c, gpu::Pipe* p, const T& pc) { gpu::bind(c, p); gpu::push(c, &pc, sizeof pc); vkCmdDispatchIndirect(c, list.h, 0); }
};
