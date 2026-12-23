// Water that moves: a sequence of meshes (.rts, src/core/meshseq.h), one per picture. A thread decodes the next one ahead of time;
// every frame uploads its mesh and builds a BLAS for it.
#pragma once
#include "../core/meshseq.h"
#include "hall.h"
#include <algorithm>
#include <atomic>
#include <future>
#include <thread>
struct MovingWater {
  struct Decoded { int i = -1; std::vector<MeshSeq::Vertex> v; std::vector<u32> idx; };
  MeshSeq seq; gpu::Buf raw[2], v, i; gpu::DynBlas as; gpu::Tlas ts; std::future<Decoded> next; int shown = -1; u32 nv = 0, nt = 0; std::vector<f3> lamp;        // lamp: where the light is in every mesh
  std::vector<int> play;                               // the meshes that are shown, one per picture; empty: all
  // ride: how deep the light sits in the tip of the jet and later in its drop; 0: it always floats 1 mm above the floor of the cavity. from: where it floats when the drop falls on it and takes it down with
  // itself, half as fast as it came (sink, m/s), until the crater's floor is 1 mm under it; it stays on that floor until the jet closes over it
  bool open(const std::string& path, float ride, float from = 0, float sink = 0) {
    if (!seq.open(path.c_str())) return false; for (auto& e : seq.frames) { nv = std::max(nv, e.vertices); nt = std::max(nt, e.triangles); }
    for (auto& r : raw) r = gpu::buffer(nv * 12ull + nt * 12ull, gpu::UPLOAD); v = gpu::buffer(nv * 16ull); i = gpu::buffer(nt * 12ull); as = gpu::dynBlas(nv, nt); ts = gpu::tlas(1);
    std::vector<f3> p(seq.count()); std::vector<std::thread> th; std::atomic<int> k{0}; for (unsigned t = 0; t < std::max(1u, std::thread::hardware_concurrency() / 2); t++) th.emplace_back([&] { for (int j; (j = k++) < seq.count();) p[j] = find(decode(j), ride); }); for (auto& t : th) t.join();
    auto hit = [&](int j) { return ride > 0 && seq.frames[j].time < .0085f; }; for (int j = 0; j < seq.count(); j++) if (hit(j)) { const float x = seq.frames[j].time; p[j].y = mix(from - sink * x, p[j].y, smooth(.0024f, .0085f, x)); }
    lamp = p; for (int j = 0; j < seq.count(); j++) if (!hit(j)) { f3 s; float n = 0; const int m = std::min(std::min(j, seq.count() - 1 - j), 6); for (int q = j - m; q <= j + m; q++) { float w = std::exp(-.5f * (q - j) * (q - j) / 4.f); s = s + p[q] * w; n += w; } lamp[j] = s * (1 / n); }
    return true; }
  // Even motion: from the last mesh back to the moment `from` always the one that is nearest to an even step (as long as the last one), however densely the file is sampled there
  void plan(double from) {
    auto& F = seq.frames; const int first = seq.at(from); const double step = F[seq.count() - 1].time - F[seq.count() - 2].time; play.clear();
    for (int i = seq.count() - 1; i > first;) { play.push_back(i); int k = i - 1; while (k > first && std::abs(F[i].time - F[k - 1].time - step) < std::abs(F[i].time - F[k].time - step)) k--; i = k; }
    play.push_back(first); std::reverse(play.begin(), play.end()); }
  // the moment (seconds, physical) that is shown `left` seconds before the shot ends with the last mesh
  double moment(double left) const { const int n = int(play.size()); return seq.frames[play[std::min(std::max(n - 1 - int(std::ceil(left * 60)), 0), n - 1)]].time; }
  Decoded decode(int k) const { Decoded d; d.i = k; auto& e = seq.frames[k]; d.v.resize(e.vertices); d.idx.resize(e.triangles * size_t(3)); if (!seq.decode(k, d.v.data(), d.idx.data())) fprintf(stderr, "water: mesh %d is damaged\n", k); return d; }
  // The cavity's floor on the axis; or, seen from above, the first body near the axis that is big enough to carry the light (not a splinter that flies ahead of it): ride
  // below its tip, and once it is free in its centre of mass, which flies evenly however the drop swings
  f3 find(const Decoded& d, float ride) const {
    auto& e = seq.frames[d.i]; const float R = .006f, H = 1e-4f; const int N = 2000; struct Bin { f3 lo{1e9f}, hi{-1e9f}; }; std::vector<Bin> bin(N); std::vector<f3> p(d.v.size()); float low = 0, r2 = 1e9f;
    for (size_t j = 0; j < p.size(); j++) { f3& q = p[j]; MeshSeq::position(e, d.v[j], &q.x); float r = q.x * q.x + q.z * q.z; if (r < r2 && q.y < .02f) { r2 = r; low = q.y; } if (r > R * R) continue; int k = int((q.y + .05f) / H); if (k < 0 || k >= N) continue; auto& b = bin[k]; b.lo = {std::min(b.lo.x, q.x), std::min(b.lo.y, q.y), std::min(b.lo.z, q.z)}; b.hi = {std::max(b.hi.x, q.x), std::max(b.hi.y, q.y), std::max(b.hi.z, q.z)}; }
    if (ride <= 0 || e.time < .065f) return f3(0, mix(low + .001f, low - ride, ride > 0 ? smooth(.045f, .060f, e.time) : 0.f), 0);          // the jet closes over it; its tip stands clear of the water after that
    for (int k = N - 1; k > 0; k--) if (bin[k].hi.y > -1) { f3 lo(1e9f), hi(-1e9f); float top = bin[k].hi.y; int gap = 0; for (; k > 0 && gap < 4; k--) { auto& b = bin[k]; if (b.hi.y < -1) { gap++; continue; } gap = 0; if (b.hi.y < top - 2.3f * ride) break; lo = {std::min(lo.x, b.lo.x), std::min(lo.y, b.lo.y), std::min(lo.z, b.lo.z)}; hi = {std::max(hi.x, b.hi.x), 0, std::max(hi.z, b.hi.z)}; }
      if (std::max(hi.x - lo.x, hi.z - lo.z) < 1.2f * ride) continue; if (gap < 4) return f3((lo.x + hi.x) / 2, top - ride, (lo.z + hi.z) / 2);
      f3 c(0); float V = 0; for (size_t j = 0; j < d.idx.size(); j += 3) { const f3 &a = p[d.idx[j]], &b = p[d.idx[j + 1]], &g = p[d.idx[j + 2]]; if (a.y < lo.y || a.y > top || a.x < lo.x || a.x > hi.x || a.z < lo.z || a.z > hi.z) continue; float v = dot(a, cross(b, g)); V += v; c = c + (a + b + g) * (v / 4); } return c * (1 / V); }
    return f3(0, low - ride, 0); }
  // the mesh at a moment (seconds, physical), ready to be traced
  void build(VkCommandBuffer c, int slot, double time) {
    int k = seq.at(time); if (k == shown) return; Decoded d; if (next.valid()) d = next.get(); if (d.i != k) d = decode(k); shown = k;
    int n = k + 1; if (auto p = std::upper_bound(play.begin(), play.end(), k); p != play.end()) n = *p; if (n < seq.count()) next = std::async(std::launch::async, [this, n] { return decode(n); });
    auto& e = seq.frames[k]; memcpy(raw[slot].p, d.v.data(), d.v.size() * 12); memcpy((u8*)raw[slot].p + nv * 12ull, d.idx.data(), d.idx.size() * 4);
    VkBufferCopy r{nv * 12ull, 0, d.idx.size() * 4}; vkCmdCopyBuffer(c, raw[slot].h, i.h, 1, &r); struct { u64 from, to; f3 lo, hi; u32 n; } pc = {raw[slot].a, v.a, {e.lo[0], e.lo[1], e.lo[2]}, {e.hi[0], e.hi[1], e.hi[2]}, e.vertices}; gpu::run(c, gpu::comp("cistern/crown_unpack.comp"), pc, (e.vertices + 63) / 64); gpu::barrier(c);
    gpu::build(c, as, {v.a, 16, e.vertices, i.a, e.triangles}); gpu::barrier(c); gpu::Inst in; in.blas = as.as.a; const float id[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}; memcpy(in.m, id, 48); gpu::build(c, ts, {in}, slot); gpu::barrier(c); }
  void ahead() { if (shown < 0 && !next.valid()) next = std::async(std::launch::async, [this] { return decode(0); }); }          // so that its first picture isn't late
  float box() const { return -seq.frames[0].lo[0] * .9999f; }
};
