// Low frequencies, where walls and columns are small against the wave and rays are wrong: the wave equation on a grid cut from the same hall.
// Three runs: the drop sounds and both listeners' microphones listen; then each far microphone sounds and everything else listens (sound takes
// the same way in both directions), which gives all rows of columns at once.
#include "hall.h"
#include <algorithm>
using namespace gpu;

struct Grid { u32 n[3]; f3 o; float dx, dt, l2; Buf cells, p, q; std::vector<u8> m; };
struct Push { u32 cell; float a, b; };
struct Probe { u32 cell[8]; float w[8]; };

static Grid voxels(const Hall& h, int rate) {
  Grid G; G.dt = 1.f / rate; float l = .5765f; G.l2 = l * l; G.dx = C * G.dt / l; float X = cis::NX * .5f * PITCH + PITCH * .5f, Z = cis::NZ * .5f * PITCH + PITCH * .5f;
  G.n[0] = u32(std::ceil(2 * X / G.dx)) + 2; G.n[1] = u32(std::ceil(11 / G.dx)); G.n[2] = u32(std::ceil(2 * Z / G.dx)) + 2; G.o = {-.5f * G.n[0] * G.dx, 0, -.5f * G.n[2] * G.dx};
  const u64 N = u64(G.n[0]) * G.n[1] * G.n[2], sy = G.n[0], sz = sy * G.n[1]; G.cells = buffer(N); Setup s{}; s.mods = h.mods.a; s.tlas = h.tl.as.idx; Buf set = buffer(sizeof s, GPU, &s);
  struct { u64 s, c; u32 n[3]; f3 o; float dx; u32 z; } pc = {set.a, G.cells.a, {G.n[0], G.n[1], G.n[2]}, G.o, G.dx, 0}; now([&](VkCommandBuffer c) { for (pc.z = 0; pc.z < G.n[2]; pc.z++) run(c, comp("../acoustics/spv/voxel.comp"), pc, (G.n[0] + 63) / 64, G.n[1]); });
  std::vector<u8> b(N); read(G.cells, b.data(), N); G.m.assign(N, 0); free(set); if (getenv("VOXDUMP")) save("vox.u8", b.data(), N);
  // the air is what can be reached from the drop. The mesh is ragged around the well: a plug under it is left out, its face towards the hall is open
  auto plug = [&](u32 x, u32 y, u32 z) { return (y + .5f) * G.dx > cis::SPRING + cis::R1 - .1f && std::hypot(G.o.x + (x + .5f) * G.dx, G.o.z + (z + .5f) * G.dx) < cis::WELLR + .25f; };
  std::vector<u32> st = {u32(-G.o.x / G.dx + sz * u32(-G.o.z / G.dx))}; std::vector<u8> in(N, 0); in[st[0]] = 1; u64 cnt = 0, faces[4] = {0, 0, 0, 0}, edge = 0;
  while (!st.empty()) {
    u32 i = st.back(); st.pop_back(); cnt++; u32 z = u32(i / sz), y = u32(i % sz / sy), x = u32(i % sy); u8 m = 0; auto go = [&](bool ok, u64 j, int bit) { if (!ok) return; m |= u8(1 << bit); if (!in[j]) { in[j] = 1; st.push_back(u32(j)); } };
    go(x > 0 && !(b[i - 1] & 1) && !plug(x - 1, y, z), i - 1, 0); go(x + 1 < G.n[0] && !(b[i] & 1) && !plug(x + 1, y, z), i + 1, 1); go(y > 0 && !(b[i - sy] & 2), i - sy, 2); go(y + 1 < G.n[1] && !(b[i] & 2) && !plug(x, y + 1, z), i + sy, 3); go(z > 0 && !(b[i - sz] & 4) && !plug(x, y, z - 1), i - sz, 4); go(z + 1 < G.n[2] && !(b[i] & 4) && !plug(x, y, z + 1), i + sz, 5);
    bool stone = (b[i] & 56) || (x && (b[i - 1] & 8)) || (y && (b[i - sy] & 16)) || (z && (b[i - sz] & 32)), top = !(b[i] & 2) && y + 1 < G.n[1] && plug(x, y + 1, z) && std::hypot(G.o.x + (x + .5f) * G.dx, G.o.z + (z + .5f) * G.dx) < cis::WELLR; if (stone) m |= 64; if (top) m = u8((m & 63) | 128); if (x == 0 || z == 0 || x + 1 == G.n[0] || z + 1 == G.n[2] || y + 1 == G.n[1]) edge++;
    int k = __builtin_popcount(m & 63), w = y == 0; faces[2] += w; faces[top ? 3 : stone ? 1 : 0] += 6 - k - w; G.m[i] = m ? m : 128;
  }
  write(G.cells, G.m.data(), N); G.p = buffer(N * 4); G.q = buffer(N * 4); float a = G.dx * G.dx;
  fprintf(stderr, "  grid %u x %u x %u, cells %.4f m, air %.0f m3, surface (in steps) brick %.0f, stone %.0f, water %.0f, open %.1f m2, cells at the rim %llu, %.1f s\n", G.n[0], G.n[1], G.n[2], G.dx, cnt * a * G.dx, faces[0] * a, faces[1] * a, faces[2] * a, faces[3] * a, (unsigned long long)edge, seconds());
  if (edge) { fprintf(stderr, "  the air gets out of the hall: there is a new gap in its geometry (see README.md, Limits)\n"); exit(1); } return G;
}
static Probe at(const Grid& G, f3 p) {                        // trilinear, without the cells inside stone
  Probe r{}; float q[3] = {(p.x - G.o.x) / G.dx - .5f, (p.y - G.o.y) / G.dx - .5f, (p.z - G.o.z) / G.dx - .5f}, sum = 0; int b[3]; for (int i = 0; i < 3; i++) { b[i] = int(std::floor(q[i])); q[i] -= b[i]; }
  for (int k = 0; k < 8; k++) { int x = b[0] + (k & 1), y = std::max(0, b[1] + (k >> 1 & 1)), z = b[2] + (k >> 2); u32 i = u32(x + G.n[0] * (y + u64(G.n[1]) * z)); float w = ((k & 1) ? q[0] : 1 - q[0]) * ((k >> 1 & 1) ? q[1] : 1 - q[1]) * ((k >> 2) ? q[2] : 1 - q[2]); if (!G.m[i]) w = 0; r.cell[k] = i; r.w[k] = w; sum += w; }
  if (sum <= 0) { fprintf(stderr, "wave: a point at %.2f %.2f %.2f is inside stone\n", p.x, p.y, p.z); exit(1); } for (float& w : r.w) w /= sum; return r;
}
// The pulse f, a Gaussian, and its derivative. A monopole of strength 1 pushes with f', so that a pressure of f'(t - r / c) / r arrives.
static const double SIG = .0004, NEAR = 40;          // NEAR: below this the gradient part of the microphones fades (Butterworth, 2nd order), or near sources would boom
 static double pulse(double t, bool d) { double u = (t - 6 * SIG) / SIG, e = std::exp(-.5 * u * u); return d ? -u / SIG * e : e; }
struct Point { f3 p; float a, b; };                           // a: with f', b: with f
static std::vector<float> simulate(const Grid& G, const std::vector<Point>& src, const std::vector<f3>& ears, float length, float brick) {
  u32 N = u32(length / G.dt); std::vector<Push> pu; float k = 4 * kPi * G.l2 / G.dx; for (auto& s : src) { Probe t = at(G, s.p); for (int i = 0; i < 8; i++) if (t.w[i] > 0) { bool have = false; for (auto& o : pu) if (o.cell == t.cell[i]) { o.a += k * s.a * t.w[i]; o.b += k * s.b * t.w[i]; have = true; } if (!have) pu.push_back({t.cell[i], k * s.a * t.w[i], k * s.b * t.w[i]}); } }
  std::vector<Probe> pr; for (auto& e : ears) pr.push_back(at(G, e)); std::vector<float> sig(N * 2); double w0 = std::tan(M_PI * NEAR * G.dt), d = 1 + std::sqrt(2.) * w0 + w0 * w0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
  for (u32 i = 0; i < N; i++) { double x = pulse(i * G.dt, false), y = (x - 2 * x1 + x2 - 2 * (w0 * w0 - 1) * y1 - (1 - std::sqrt(2.) * w0 + w0 * w0) * y2) / d; x2 = x1; x1 = x; y2 = y1; y1 = y; sig[i * 2] = float(pulse(i * G.dt, true)); sig[i * 2 + 1] = float(y); }
  Buf bp = buffer(pu), be = buffer(pr), bs = buffer(sig), rec = buffer(u64(N) * pr.size() * 4); now([&](VkCommandBuffer c) { vkCmdFillBuffer(c, G.p.h, 0, VK_WHOLE_SIZE, 0); vkCmdFillBuffer(c, G.q.h, 0, VK_WHOLE_SIZE, 0); });
  float h = .5f * std::sqrt(G.l2); struct { u64 p, q, cells; u32 n[3]; float l2, brick, stone, water; } w = {G.p.a, G.q.a, G.cells.a, {G.n[0], G.n[1], G.n[2]}, G.l2, h * brick, h * .0013f, h * .001f};
  struct { u64 q, push, probe, sig, rec; u32 nPush, nProbe, step; } io = {0, bp.a, be.a, bs.a, rec.a, u32(pu.size()), u32(pr.size()), 0}; Pipe *a = comp("../acoustics/spv/wave.comp"), *b = comp("../acoustics/spv/wave_io.comp"); double t = seconds();
  for (u32 i = 0; i < N;) now([&](VkCommandBuffer c) { for (int j = 0; j < 40 && i < N; j++, i++) { run(c, a, w, (G.n[0] + 63) / 64, (G.n[1] + 3) / 4, G.n[2]); barrier(c); io.q = w.q; io.step = i; run(c, b, io, (std::max(io.nPush, io.nProbe) + 63) / 64); barrier(c); std::swap(w.p, w.q); } });
  std::vector<float> r(u64(N) * pr.size()); read(rec, r.data(), r.size() * 4); for (Buf* x : {&bp, &be, &bs, &rec}) free(*x); t = seconds() - t; fprintf(stderr, "  %u steps in %.1f s, %.1f G cells/s\n", N, t, double(N) * G.n[0] * G.n[1] * G.n[2] / t * 1e-9); return r;
}
static double decay(const std::vector<float>& x, u32 stride, float dt, double f) {     // T60 in an octave around f, from -5 to -25 dB
  double w = 2 * M_PI * f * dt, al = std::sin(w) / 2 / 1.414, a0 = 1 + al, b0 = al / a0, a1 = -2 * std::cos(w) / a0, a2 = (1 - al) / a0; std::vector<double> y(x.size() / stride); for (size_t i = 0; i < y.size(); i++) y[i] = x[i * stride];
  for (int k = 0; k < 2; k++) { double x1 = 0, x2 = 0, y1 = 0, y2 = 0; for (auto& v : y) { double o = b0 * v - b0 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = v; y2 = y1; y1 = o; v = o; } }
  std::vector<double> s(y.size() + 1, 0); for (size_t i = y.size(); i-- > 0;) s[i] = s[i + 1] + y[i] * y[i]; double n = 0, a = 0, b = 0, aa = 0, ab = 0; double tail = 0;      // the sound cut off at the end is added as if it went on at the same rate
  for (int it = 0; it < 6; it++) { n = a = b = aa = ab = 0; for (size_t i = 0; i < y.size(); i += 8) { double d = 10 * std::log10((s[i] + tail) / (s[0] + tail) + 1e-30); if (d > -5 || d < -25) continue; double t = i * dt; n++; a += t; b += d; aa += t * t; ab += t * d; } double r = -(n * ab - a * b) / (n * aa - a * a), T = 60 / r; size_t q = size_t(.2 / dt); double e = 0; for (size_t i = y.size() - q; i < y.size(); i++) e += y[i] * y[i]; tail = e / .2 * T / 13.8155 * dt / dt; tail = e / (std::exp(13.8155 / T * .2) - 1); }
  return 60 / (-(n * ab - a * b) / (n * aa - a * a));
}

std::string wave(const Hall& h, float brickAlpha, int rate, float length) {
  auto L = listeners(); auto R = rows(); float beta = brickAlpha / 8;
  { Grid G = voxels(h, 3000); float x0 = 0, y0 = 0; for (int i = 0; i < 3; i++) { auto r = simulate(G, {{DROP, 1, 0}}, {L[0].c}, 4, beta); double t[3]; for (int k = 0; k < 3; k++) t[k] = decay(r, 1, G.dt, FREQ[k]); float y = float(std::max(T60[0] / t[0], T60[1] / t[1])), want = 1;            // 63 and 125 Hz: no faster than wanted, synth.py damps the rest
      fprintf(stderr, "  admittance %.5f: T60 %.2f %.2f %.2f s at 63, 125, 250 Hz\n", beta, t[0], t[1], t[2]); if (std::abs(y / want - 1) < .02) break;
      float n = i ? beta + (want - y) * (beta - x0) / (y - y0) : beta * want / y; x0 = beta; y0 = y; beta = std::max(1e-4f, n); } for (Buf* b : {&G.cells, &G.p, &G.q}) free(*b); }
  Grid G = voxels(h, rate); float e = G.dx; std::vector<f3> ears, feet = {DROP}; for (auto& l : L) for (int i = 0; i < 2; i++) for (float s : {0.f, 1.f, -1.f}) ears.push_back(l.c + l.off[i] + l.axis[i] * (s * e)); for (auto& r : R) feet.push_back(r.p);
  auto a = simulate(G, {{DROP, 1, 0}}, ears, length, beta); save("wave_drop.f32", a.data(), a.size() * 4); std::string js;
  for (int i = 0; i < 2; i++) { f3 m = L[0].c + L[0].off[i], n = L[0].axis[i]; auto r = simulate(G, {{m, .5f, 0}, {m + n * e, 0, .5f * C / (2 * e)}, {m - n * e, 0, -.5f * C / (2 * e)}}, feet, length, beta); save("wave_ear" + std::to_string(i) + ".f32", r.data(), r.size() * 4); }      // a cardioid: half pressure, half gradient
  char s[256]; snprintf(s, sizeof s, ", \"wave\": {\"rate\": %d, \"dx\": %.6f, \"sigma\": %.6f, \"admittance\": %.6f, \"near\": %g, \"probes\": [%zu, %zu]}", rate, G.dx, SIG, beta, NEAR, ears.size(), feet.size()); for (Buf* b : {&G.cells, &G.p, &G.q}) free(*b); return s;
}
