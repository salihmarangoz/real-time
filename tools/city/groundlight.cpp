// Light of the lamps on the ground, with the shadows of the buildings. Used by 51_groundlight.py through ctypes.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <thread>
#include <vector>
using std::max; using std::min;
extern "C" {
// raise map h (n x n, cell metres, centred on the origin) to the tops of the triangles whose type is in the bit mask
int raster(const char* path, float* h, int n, float cell, uint32_t types) {
  FILE* f = fopen(path, "rb"); if (!f) return -1; char m[4]; uint32_t hd[3]; if (fread(m, 1, 4, f) != 4 || fread(hd, 4, 3, f) != 3) return -2; uint32_t v = hd[0], t = hd[1], fl = hd[2]; std::vector<float> p(3ul * v); std::vector<uint32_t> i(3ul * t), id(t, 0); size_t k = fread(p.data(), 4, 3ul * v, f);
  if (fl & 1) fseek(f, 12l * v, SEEK_CUR); if (fl & 2) fseek(f, 8l * v, SEEK_CUR); k += fread(i.data(), 4, 3ul * t, f); if (fl & 4) k += fread(id.data(), 4, t, f); fclose(f); float o = n * cell / 2;
  for (uint32_t q = 0; q < t; q++) {
    if (!(types >> (id[q] & 15) & 1)) continue; float x[3], y[3], z[3]; for (int c = 0; c < 3; c++) { uint32_t w = i[3 * q + c]; x[c] = (p[3 * w] + o) / cell - .5f; y[c] = p[3 * w + 1]; z[c] = (p[3 * w + 2] + o) / cell - .5f; }
    int x0 = max(0, (int)ceilf(min({x[0], x[1], x[2]}))), x1 = min(n - 1, (int)floorf(max({x[0], x[1], x[2]}))), z0 = max(0, (int)ceilf(min({z[0], z[1], z[2]}))), z1 = min(n - 1, (int)floorf(max({z[0], z[1], z[2]}))); float d = (x[1] - x[0]) * (z[2] - z[0]) - (x[2] - x[0]) * (z[1] - z[0]); if (fabsf(d) < 1e-9f) continue; d = 1 / d;
    for (int r = z0; r <= z1; r++) for (int c = x0; c <= x1; c++) { float a = ((x[1] - c) * (z[2] - r) - (x[2] - c) * (z[1] - r)) * d, b = ((x[2] - c) * (z[0] - r) - (x[0] - c) * (z[2] - r)) * d, g = 1 - a - b; if (a < -1e-4f || b < -1e-4f || g < -1e-4f) continue; float& w = h[(size_t)r * n + c]; w = max(w, a * y[0] + b * y[1] + g * y[2]); }
  }
  return (int)t;
}
// out: n x n x 3 lux. lamps: x y z r g b strength(kcd); g: height of the lit surface, top: roofs, tree: crowns (they let 45 % through)
void splat(const float* L, int nl, const float* g, const float* top, const float* tree, float* out, int n, float cell, int threads) {
  const int TB = 128; int nt = (n + TB - 1) / TB; std::vector<std::vector<int>> bin(nt * nt); std::vector<float> rad(nl), hh(nl); float o = n * cell / 2;
  for (int i = 0; i < nl; i++) {
    const float* l = L + 7 * i; int c = (l[0] + o) / cell, r = (l[2] + o) / cell; float gy = (c >= 0 && r >= 0 && c < n && r < n) ? g[(size_t)r * n + c] : 0; hh[i] = max(1.f, l[1] - gy); rad[i] = min(6.5f * max(hh[i], 3.f), 130.f) / cell;
    int a0 = max(0, int((l[0] + o) / cell - rad[i])) / TB, a1 = min(n - 1, max(0, int((l[0] + o) / cell + rad[i]))) / TB, b0 = max(0, int((l[2] + o) / cell - rad[i])) / TB, b1 = min(n - 1, max(0, int((l[2] + o) / cell + rad[i]))) / TB; if (l[0] < -o - 130 || l[0] > o + 130 || l[2] < -o - 130 || l[2] > o + 130) continue;
    for (int b = b0; b <= b1; b++) for (int a = a0; a <= a1; a++) bin[b * nt + a].push_back(i);
  }
  std::atomic<int> next{0}; auto work = [&] { for (int k; (k = next++) < nt * nt;) for (int i : bin[k]) {
    const float* l = L + 7 * i; float cx = (l[0] + o) / cell - .5f, cz = (l[2] + o) / cell - .5f, R = rad[i]; int x0 = max((k % nt) * TB, (int)ceilf(cx - R)), x1 = min(min(n, (k % nt + 1) * TB) - 1, (int)floorf(cx + R)), z0 = max((k / nt) * TB, (int)ceilf(cz - R)), z1 = min(min(n, (k / nt + 1) * TB) - 1, (int)floorf(cz + R));
    for (int r = z0; r <= z1; r++) for (int c = x0; c <= x1; c++) {
      float dx = c - cx, dz = r - cz, q = sqrtf(dx * dx + dz * dz); if (q > R) continue; size_t at = (size_t)r * n + c; float dy = l[1] - g[at]; if (dy < 2.f) continue; float d2 = (dx * dx + dz * dz) * cell * cell + dy * dy, cs = dy / sqrtf(d2);
      float E = l[6] * 1000 * cs / (d2 + 6) * (cs > .42f ? 1.f : .12f + .88f * max(0.f, cs / .42f) * max(0.f, cs / .42f)); float e = 1 - q / R; E *= min(1.f, e * 4); if (E < .02f) continue;
      float T = 1; int st = (int)ceilf(q); for (int s = 2; s < st; s++) { float u = s / q; int a = (int)lrintf(cx + dx * u), b = (int)lrintf(cz + dz * u); if (a < 0 || b < 0 || a >= n || b >= n) break; size_t w = (size_t)b * n + a; float y = l[1] - dy * u; if (top[w] > y + .4f) { T = 0; break; } if (tree && tree[w] > y) T *= .82f; } if (T < .02f) continue;
      float* p = out + 3 * at; for (int m = 0; m < 3; m++) p[m] += E * T * l[3 + m];
    }
  } }; std::vector<std::thread> th; for (int t = 0; t < threads; t++) th.emplace_back(work); for (auto& t : th) t.join();
}
}
