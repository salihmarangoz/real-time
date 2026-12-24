// From the simulator's fill levels (.vof) to a smooth, adaptive triangle mesh (.rtm).
//
//   1  every partly filled cell gets a plane that cuts off exactly its volume; two least-squares passes turn the planes into
//      quadric patches (surfels) that are exact for the volume and free of grid noise
//   2  the lightly smoothed fill level gives the topology (surface nets, about one vertex a cell)
//   3  every vertex is projected onto the blend of the patches around it that face the same way (so the two sides of a thin
//      sheet don't pull on each other); position and normal come from that blend, never from faces
//   4  components: tiny drops become spheres of the same volume, bubbles inside the water go; the pool is blended to y = 0
//      towards its edge and continued as a flat square
//   5  coarsen.h thins it out: edges as long as the curvature allows; the vertices that stay are vertices of step 3
//
// mesh [options] FRAME.vof ... ; units of the output: metres, y up, origin on the rest surface under the drop.
#include <cuda_runtime.h>
#include <unistd.h>
#include <zstd.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <numeric>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#include "../../third_party/meshoptimizer/meshoptimizer.h"
#include "coarsen.h"

typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long long u64;
#define DEV __device__ __forceinline__
#define CK(x) do { cudaError_t e_ = (x); if (e_ != cudaSuccess) { fprintf(stderr, "CUDA: %s at %s:%d\n", cudaGetErrorString(e_), __FILE__, __LINE__); exit(1); } } while (0)
constexpr int B3 = 512, EMPTY = -1, FULL = -2;

struct Surfel { float3 o, n; float a, bx, by, A, B, C; };          // patch over the plane through o with normal n, in the frame of frame(n)
struct Vol {
  const int* grid; int nx, ny, nz; const u16* fill; const short* pos; const int* sid; const u16* smooth; const int* vid; const Surfel* surf;
  float ax, ay, H, Rflat;                                          // axis, rest level; beyond Rflat the pool is taken as still
};
DEV float3 operator+(float3 a, float3 b) { return make_float3(a.x + b.x, a.y + b.y, a.z + b.z); }
DEV float3 operator-(float3 a, float3 b) { return make_float3(a.x - b.x, a.y - b.y, a.z - b.z); }
DEV float3 operator*(float3 a, float s) { return make_float3(a.x * s, a.y * s, a.z * s); }
DEV float dot(float3 a, float3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
DEV float3 cross(float3 a, float3 b) { return make_float3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
DEV float3 unit(float3 a) { return a * rsqrtf(fmaxf(dot(a, a), 1e-20f)); }
DEV void frame(float3 n, float3& e1, float3& e2) { e1 = unit(fabsf(n.x) > .6f ? make_float3(-n.z, 0, n.x) : make_float3(0, n.z, -n.y)); e2 = cross(n, e1); }
DEV int find(const Vol& v, int x, int y, int z, int& l) {           // brick index (or EMPTY, FULL) and cell in it
  l = (x & 7) | ((y & 7) << 3) | ((z & 7) << 6); const int bx = x >> 3, by = y >> 3, bz = z >> 3; if (z < 0) return FULL;
  if (bx < 0 || by < 0 || bx >= v.nx || by >= v.ny || bz >= v.nz) return EMPTY; return v.grid[bx + v.nx * (by + v.ny * bz)];
}
DEV float still(const Vol& v, int z) { return fminf(fmaxf(v.H + .5f - z, 0.f), 1.f); }
DEV float fillAt(const Vol& v, int x, int y, int z) { int l; const int b = find(v, x, y, z, l); return b >= 0 ? v.fill[b * B3 + l] * (1.f / 65535) : b == FULL; }

DEV float planeOffset(float V0, float3 n) {                        // see sim.cu
  const float a = fabsf(n.x), b = fabsf(n.y), c = fabsf(n.z), L = a + b + c, V = fminf(V0, 1 - V0);
  const float m1 = fminf(a, fminf(b, c)) / L, m3 = fmaxf(a, fmaxf(b, c)) / L, m2 = fmaxf(1 - m1 - m3, 0.f), m12 = m1 + m2;
  const float V1 = m1 * m1 / fmaxf(6 * m2 * m3, 1e-9f), V2 = V1 + .5f * (m2 - m1) / m3, p = 6 * m1 * m2 * m3;
  const float V3 = m3 < m12 ? (m3 * m3 * (3 * m12 - m3) + m1 * m1 * (m1 - 3 * m3) + m2 * m2 * (m2 - 3 * m3)) / fmaxf(p, 1e-9f) : .5f * m12 / m3;
  float al;
  auto root = [](float p0, float q0) { const float s = sqrtf(fmaxf(-p0, 1e-12f)), th = acosf(fminf(fmaxf(q0 / (s * s * s), -1.f), 1.f)) * (1.f / 3); return s * (1.7320508f * sinf(th) - cosf(th)); };
  if (V < V1) al = cbrtf(p * V);
  else if (V < V2) al = .5f * (m1 + sqrtf(m1 * m1 + 8 * m2 * m3 * (V - V1)));
  else if (V < V3) { const float a0 = -(m1 * m1 * m1 + m2 * m2 * m2 - p * V), a1 = 3 * (m1 * m1 + m2 * m2), a2 = -3 * m12; al = root(a1 / 3 - a2 * a2 / 9, (a1 * a2 - 3 * a0) / 6 - a2 * a2 * a2 / 27) - a2 / 3; }
  else if (m3 < m12) { const float a0 = -.5f * (m1 * m1 * m1 + m2 * m2 * m2 + m3 * m3 * m3 - p * V), a1 = 1.5f * (m1 * m1 + m2 * m2 + m3 * m3), a2 = -1.5f; al = root(a1 / 3 - a2 * a2 / 9, (a1 * a2 - 3 * a0) / 6 - a2 * a2 * a2 / 27) - a2 / 3; }
  else al = m3 * V + .5f * m12;
  const float d = (al - .5f) * L; return V0 > .5f ? -d : d;
}

__global__ void kList(Vol v, int nb, int* sid, int* cells, int* count, int cap) {   // partly filled cells
  const int b = blockIdx.x, l = threadIdx.x, i = b * B3 + l; const u16 f = v.fill[i]; const bool is = f > 0 && f < 65535; sid[i] = -1;
  const u32 mask = __ballot_sync(0xffffffffu, is); if (!mask) return; const int lane = l & 31, first = __ffs(mask) - 1; int base = 0;
  if (lane == first) base = atomicAdd(count, __popc(mask)); base = __shfl_sync(0xffffffffu, base, first);
  if (is) { const int k = base + __popc(mask & ((1u << lane) - 1)); if (k < cap) { cells[k] = i; sid[i] = k; } }
}
DEV int3 cellPos(const Vol& v, int c) { const int b = c / B3, l = c % B3; return make_int3(8 * v.pos[3 * b] + (l & 7), 8 * v.pos[3 * b + 1] + ((l >> 3) & 7), 8 * v.pos[3 * b + 2] + (l >> 6)); }

__global__ void kNormals(Vol v, const int* cells, int n, Surfel* out) {
  const int i = blockIdx.x * blockDim.x + threadIdx.x; if (i >= n) return; const int3 c = cellPos(v, cells[i]); float3 g3 = make_float3(0, 0, 0), g5 = g3;
  for (int z = -2; z <= 2; z++) for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) { if (!(x | y | z)) continue;
    const float f = fillAt(v, c.x + x, c.y + y, c.z + z), r2 = x * x + y * y + z * z, w = expf(-r2 * .45f) * f; g5 = g5 - make_float3(x, y, z) * w;
    if (abs(x) < 2 && abs(y) < 2 && abs(z) < 2) g3 = g3 - make_float3(x, y, z) * (f * (r2 < 1.5f ? 4 : r2 < 2.5f ? 2 : 1)); }
  float3 k = dot(g5, g5) > 1e-4f ? unit(g5) : unit(g3); if (dot(k, k) < .5f) k = make_float3(0, 0, 1);
  const float d = planeOffset(v.fill[cells[i]] * (1.f / 65535), k); Surfel s{}; s.n = k; s.o = make_float3(c.x, c.y, c.z) + k * d; out[i] = s;
}

// Least-squares paraboloid through the planes whose foot is within h cells (smooth weights that end at h, so that neighbouring
// cells get neighbouring results). Where the surface bends less than 1/h0 allows, h grows up to hmax: h = bend / curvature.
__global__ void kFit(Vol v, const int* cells, int n, Surfel* out, float h, float hmax, float bend, bool last) {
  const int i = blockIdx.x * blockDim.x + threadIdx.x; if (i >= n) return; const int3 c = cellPos(v, cells[i]); const Surfel me = v.surf[i];
  if (hmax > h) { const float k = sqrtf(me.A * me.A + 2 * me.B * me.B + me.C * me.C); h = fminf(fmaxf(bend / fmaxf(k, 1e-3f), h), hmax); }
  const int reach = (int)(h + 1.37f);
  float3 e1, e2; frame(me.n, e1, e2); float M[21], b[6]; for (int k = 0; k < 21; k++) M[k] = 0; for (int k = 0; k < 6; k++) b[k] = 0;
  const float g = 1 / (h * h);
  for (int z = -reach; z <= reach; z++) for (int y = -reach; y <= reach; y++) for (int x = -reach; x <= reach; x++) {
    int l; const int q = find(v, c.x + x, c.y + y, c.z + z, l); if (q < 0) continue; const int j = v.sid[q * B3 + l]; if (j < 0) continue;
    const Surfel& t = v.surf[j]; const float cs = dot(t.n, me.n); if (cs < .2f) continue;
    const float3 p = t.o - me.o; const float k3 = 1 - dot(p, p) * g; if (k3 <= 0) continue; const float px = dot(p, e1), py = dot(p, e2), pz = dot(p, me.n);
    const float f = v.fill[q * B3 + l] * (1.f / 65535), w = (cs - .2f) * k3 * k3 * k3 * (fminf(1.f, 12 * f * (1 - f)) + .01f);
    const float u[6] = { 1, px, py, .5f * px * px, px * py, .5f * py * py }; int k = 0;
    for (int r = 0; r < 6; r++) { const float wu = w * u[r]; for (int h = 0; h <= r; h++) M[k++] += wu * u[h]; b[r] += wu * pz; }
  }
  const float ridge = 1e-3f * M[0] + 1e-6f; M[0] += 1e-7f; M[2] += ridge; M[5] += ridge; M[9] += ridge; M[14] += ridge; M[20] += ridge;
  for (int r = 0; r < 6; r++) for (int h = 0; h <= r; h++) { float q = M[r * (r + 1) / 2 + h]; for (int k = 0; k < h; k++) q -= M[r * (r + 1) / 2 + k] * M[h * (h + 1) / 2 + k]; M[r * (r + 1) / 2 + h] = r == h ? sqrtf(fmaxf(q, 1e-10f)) : q / M[h * (h + 1) / 2 + h]; }
  for (int r = 0; r < 6; r++) { for (int k = 0; k < r; k++) b[r] -= M[r * (r + 1) / 2 + k] * b[k]; b[r] /= M[r * (r + 1) / 2 + r]; }
  for (int r = 5; r >= 0; r--) { for (int k = r + 1; k < 6; k++) b[r] -= M[k * (k + 1) / 2 + r] * b[k]; b[r] /= M[r * (r + 1) / 2 + r]; }
  Surfel o; const float3 n2 = unit(me.n - e1 * b[1] - e2 * b[2]);
  if (last) { o = me; o.a = b[0]; o.bx = b[1]; o.by = b[2]; o.A = b[3]; o.B = b[4]; o.C = b[5]; }
  else { o.n = n2; o.o = make_float3(c.x, c.y, c.z) + n2 * planeOffset(v.fill[cells[i]] * (1.f / 65535), n2); o.a = o.bx = o.by = 0; o.A = b[3]; o.B = b[4]; o.C = b[5]; }
  out[i] = o;
}
__global__ void kSmooth(Vol v, int nb, float s, u16* out) {         // Gaussian of the fill level, for the topology
  const int b = blockIdx.x, l = threadIdx.x; const int3 c = cellPos(v, b * B3 + l); const float g = .5f / (s * s); const int R = s > .9f ? 3 : 2; float sum = 0, tot = 0;
  for (int z = -R; z <= R; z++) for (int y = -R; y <= R; y++) for (int x = -R; x <= R; x++) { const float w = expf(-g * (x * x + y * y + z * z)); sum += w * fillAt(v, c.x + x, c.y + y, c.z + z); tot += w; }
  out[b * B3 + l] = (u16)(sum / tot * 65535 + .5f);
}
DEV float smoothAt(const Vol& v, int x, int y, int z) { int l; const int b = find(v, x, y, z, l); return b >= 0 ? v.smooth[b * B3 + l] * (1.f / 65535) : b == FULL; }
DEV bool wet(float f) { return f > .5f; }
DEV float levelAt(const Vol& v, const u16* f, int x, int y, int z) { int l; const int b = find(v, x, y, z, l); return b >= 0 ? f[b * B3 + l] * (1.f / 65535) : b == FULL; }
DEV float levelTri(const Vol& v, const u16* f, float3 p) {
  const int x = (int)floorf(p.x), y = (int)floorf(p.y), z = (int)floorf(p.z); const float a = p.x - x, b = p.y - y, c = p.z - z; float r = 0;
  for (int k = 0; k < 8; k++) r += (k & 1 ? a : 1 - a) * (k & 2 ? b : 1 - b) * (k & 4 ? c : 1 - c) * levelAt(v, f, x + (k & 1), y + ((k >> 1) & 1), z + (k >> 2)); return r;
}
DEV float crest(const Vol& v, const u16* f, int3 c, float sg, float3& n, float& rest) {   // most negative second derivative of sg * f, its direction, and the sum of the other two
  auto S = [&](int x, int y, int z) { return sg * levelAt(v, f, c.x + x, c.y + y, c.z + z); }; const float m = 2 * S(0, 0, 0);
  const float H[6] = { S(1, 0, 0) + S(-1, 0, 0) - m, S(0, 1, 0) + S(0, -1, 0) - m, S(0, 0, 1) + S(0, 0, -1) - m, .25f * (S(1, 1, 0) + S(-1, -1, 0) - S(1, -1, 0) - S(-1, 1, 0)), .25f * (S(1, 0, 1) + S(-1, 0, -1) - S(1, 0, -1) - S(-1, 0, 1)), .25f * (S(0, 1, 1) + S(0, -1, -1) - S(0, 1, -1) - S(0, -1, 1)) };
  auto mul = [&](float3 n) { return make_float3(H[0] * n.x + H[3] * n.y + H[4] * n.z, H[3] * n.x + H[1] * n.y + H[5] * n.z, H[4] * n.x + H[5] * n.y + H[2] * n.z); };
  n = H[0] < H[1] && H[0] < H[2] ? make_float3(1, .13f, .07f) : H[1] < H[2] ? make_float3(.07f, 1, .13f) : make_float3(.13f, .07f, 1); for (int k = 0; k < 16; k++) n = unit(n * 1.5f - mul(n));
  const float l = dot(n, mul(n)); rest = H[0] + H[1] + H[2] - l; return l;
}
// Sheets of about one cell stay whole, also over holes of one cell, which are the grid's doing; gaps of one cell between two bodies stay open.
// A dry point is taken as wet if the wide average has a crest there that goes on in every direction of the sheet's plane.
__global__ void kThin(Vol v, const u16* wide, u16* out) {
  const int b = blockIdx.x, l = threadIdx.x; const int3 c = cellPos(v, b * B3 + l); const float f0 = v.smooth[b * B3 + l] * (1.f / 65535); float f = f0, rest; float3 n; const float3 p = make_float3(c.x, c.y, c.z);
  if (f0 < .5f) { const float w0 = wide[b * B3 + l] * (1.f / 65535);
    if (w0 > .15f && w0 < .6f) { const float k = crest(v, wide, c, 1, n, rest); const float s1 = levelTri(v, wide, p + n * 2.f), s2 = levelTri(v, wide, p - n * 2.f);
      if (k < -.06f && rest > .45f * k && s1 + s2 < 1.15f * w0 && fmaxf(s1, s2) < .95f * w0) {
        float3 e1, e2; frame(n, e1, e2); bool on = true; for (int j = 0; j < 8 && on; j++) on = levelTri(v, wide, p + e1 * (2 * cosf(j * .7853982f)) + e2 * (2 * sinf(j * .7853982f))) > .62f * w0; if (on) f = .55f; } }
  } else if (f0 < .8f) { const float k = crest(v, v.smooth, c, -1, n, rest); if (k < -.25f && rest > .45f * k && levelTri(v, v.smooth, p + n * 1.5f) - f0 > .08f && levelTri(v, v.smooth, p - n * 1.5f) - f0 > .08f) f = .45f; }
  out[b * B3 + l] = (u16)(f * 65535 + .5f);
}

__global__ void kVertices(Vol v, int* vid, float3* pos, float3* nrm, int* count, int cap) {   // one vertex for each cube of eight cell centres that the surface crosses
  const int b = blockIdx.x, l = threadIdx.x; const int3 c = cellPos(v, b * B3 + l); float f[8]; int in = 0;
  for (int k = 0; k < 8; k++) { f[k] = smoothAt(v, c.x + (k & 1), c.y + ((k >> 1) & 1), c.z + (k >> 2)); in += wet(f[k]); }
  const bool is = in > 0 && in < 8; vid[b * B3 + l] = -1;
  const u32 mask = __ballot_sync(0xffffffffu, is); if (!mask) return; const int lane = l & 31, first = __ffs(mask) - 1; int base = 0;
  if (lane == first) base = atomicAdd(count, __popc(mask)); base = __shfl_sync(0xffffffffu, base, first); if (!is) return;
  const int id = base + __popc(mask & ((1u << lane) - 1)); if (id >= cap) return; vid[b * B3 + l] = id;
  float3 p = make_float3(0, 0, 0), g = p; int m = 0;
  for (int k = 0; k < 8; k++) { const float3 q = make_float3(k & 1, (k >> 1) & 1, k >> 2); g = g - (q - make_float3(.5f, .5f, .5f)) * f[k];
    for (int a = 1; a < 8; a <<= 1) if (!(k & a) && wet(f[k]) != wet(f[k | a])) { const float t = (.5f - f[k]) / (f[k | a] - f[k]); p = p + q + make_float3(a == 1, a == 2, a == 4) * t; m++; } }
  pos[id] = make_float3(c.x, c.y, c.z) + p * (1.f / m); nrm[id] = unit(g);
}
__global__ void kTriangles(Vol v, int3* tri, int* count, int cap) {  // a quad around every edge between a wet and a dry cell centre
  const int b = blockIdx.x, l = threadIdx.x; const int3 c = cellPos(v, b * B3 + l); const bool w0 = wet(smoothAt(v, c.x, c.y, c.z));
  auto id = [&](int x, int y, int z) { int k; const int q = find(v, x, y, z, k); return q < 0 ? -1 : v.vid[q * B3 + k]; };
  for (int a = 0; a < 3; a++) { const int dx = a == 0, dy = a == 1, dz = a == 2; const bool w1 = wet(smoothAt(v, c.x + dx, c.y + dy, c.z + dz)); if (w0 == w1) continue;
    const int ux = a == 1, uy = a == 2, uz = a == 0, vx = a == 2, vy = a == 0, vz = a == 1;     // the two other axes, right-handed: u x v = axis...
    const int A = id(c.x, c.y, c.z), B = id(c.x - ux, c.y - uy, c.z - uz), C = id(c.x - ux - vx, c.y - uy - vy, c.z - uz - vz), D = id(c.x - vx, c.y - vy, c.z - vz);
    if (A < 0 || B < 0 || C < 0 || D < 0) continue; const int k = atomicAdd(count, 2); if (k + 2 > cap) continue;
    if (w0) { tri[k] = make_int3(A, C, B); tri[k + 1] = make_int3(A, D, C); } else { tri[k] = make_int3(A, B, C); tri[k + 1] = make_int3(A, C, D); } }
}
__global__ void kProject(Vol v, float3* pos, float3* nrm, float* curv, int n, float h, int iterations) {
  const int i = blockIdx.x * blockDim.x + threadIdx.x; if (i >= n) return; float3 p = pos[i], k = nrm[i]; const float3 p0 = p; const float g = 1 / (h * h); const int R = (int)(h + 1.37f); float K = 0, w0 = 0;
  for (int it = 0; it < iterations; it++) {
    const int cx = (int)rintf(p.x), cy = (int)rintf(p.y), cz = (int)rintf(p.z); float W = 0, D = 0; float3 N = make_float3(0, 0, 0); K = 0;
    for (int z = -R; z <= R; z++) for (int y = -R; y <= R; y++) for (int x = -R; x <= R; x++) { int l; const int q = find(v, cx + x, cy + y, cz + z, l); if (q < 0) continue; const int j = v.sid[q * B3 + l]; if (j < 0) continue;
      const Surfel& t = v.surf[j]; const float cs = dot(t.n, k); if (cs < .1f) continue; const float3 r = p - t.o; float w = 1 - dot(r, r) * g; if (w <= 0) continue;
      w = w * w * w * (cs - .1f) * (cs - .1f); float3 e1, e2; frame(t.n, e1, e2); const float a = dot(r, e1), b = dot(r, e2), c = dot(r, t.n);
      const float fu = t.bx + t.A * a + t.B * b, fv = t.by + t.B * a + t.C * b, h = t.a + a * (t.bx + .5f * t.A * a + t.B * b) + b * (t.by + .5f * t.C * b), q1 = rsqrtf(1 + fu * fu + fv * fv);
      W += w; D += w * (c - h) * q1; N = N + (t.n - e1 * fu - e2 * fv) * (w * q1); const float hd = .5f * (t.A - t.C); K += w * (fabsf(.5f * (t.A + t.C)) + sqrtf(hd * hd + t.B * t.B)); }
    if (W < 1e-4f) { w0 = 0; break; } const float3 nn = unit(N); float d = D / W; d = fminf(fmaxf(d, -.7f), .7f); p = p - nn * d; k = nn; K /= W; w0 = W;
  }
  const float3 mv = p - p0; const bool lone = w0 < .06f * h * h || dot(mv, mv) > 2.2f || dot(k, nrm[i]) < .35f;   // too few patches face this way (a flat sheet gives .55 h^2): finish() smooths these places
  if (!lone) { pos[i] = p; nrm[i] = k; } curv[i] = lone ? -1.f : K;
}

// ---------------------------------------------------------------------------------------------------- host
struct Mesh { std::vector<float3> pos, nrm; std::vector<float> curv; std::vector<u32> tri; };
struct Job { std::string name; float D, t, scale; double volume; Mesh m; float r0, r1; };
struct Options { float metres = 0.0105f, keep = 8.f, r0 = 2.6f, r1 = 2.95f, outer = 0.072f, topo = .6f, fit = 3.6f, fitmax = 7.f, bend = .35f, blend = 2.6f, sphere = 3.5f, crumb = 1.0f, finest = .35f, grade = .35f, turn = .45f; int target = 430000; bool raw = false; std::string out = "."; std::vector<std::array<float, 3>> pool; } O;   // pool: time, r0, r1

static void writeRtm(const std::string& path, const Mesh& m) {
  FILE* f = fopen(path.c_str(), "wb"); if (!f) { perror(path.c_str()); exit(1); } const u32 h[4] = { 0x314d5452u, (u32)m.pos.size(), (u32)(m.tri.size() / 3), 1 };
  fwrite(h, 4, 4, f); fwrite(m.pos.data(), 12, m.pos.size(), f); fwrite(m.nrm.data(), 12, m.nrm.size(), f); fwrite(m.tri.data(), 4, m.tri.size(), f); fclose(f);
}
static void addSphere(Mesh& m, float3 c, float r, int level) {      // geodesic sphere from an octahedron, 2^level edges a side
  const int n = 1 << level; std::map<std::array<int, 3>, u32> id;
  auto vert = [&](int x, int y, int z) { auto [it, fresh] = id.try_emplace(std::array<int, 3>{ x, y, z }, (u32)m.pos.size()); if (fresh) {
      float3 d = { sinf(1.5707963f * x / n), sinf(1.5707963f * y / n), sinf(1.5707963f * z / n) }; const float l = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z); d = { d.x / l, d.y / l, d.z / l }; m.pos.push_back({ c.x + d.x * r, c.y + d.y * r, c.z + d.z * r }); m.nrm.push_back(d); } return it->second; };
  for (int s = 0; s < 8; s++) { const int sx = s & 1 ? -1 : 1, sy = s & 2 ? -1 : 1, sz = s & 4 ? -1 : 1; const bool flip = sx * sy * sz < 0;
    for (int i = 0; i < n; i++) for (int j = 0; j < n - i; j++) { auto V = [&](int a, int b) { return vert(sx * (n - a - b), sy * a, sz * b); };
      u32 t[3] = { V(i, j), V(i + 1, j), V(i, j + 1) }; if (flip) std::swap(t[1], t[2]); m.tri.insert(m.tri.end(), t, t + 3);
      if (i + j < n - 1) { u32 q[3] = { V(i + 1, j), V(i + 1, j + 1), V(i, j + 1) }; if (flip) std::swap(q[1], q[2]); m.tri.insert(m.tri.end(), q, q + 3); } } }
}
static void finish(Job& J) {                                        // components, edge of the pool, simplification; positions come in as cells around the axis, z up
  Mesh& m = J.m; const size_t n = m.pos.size(); std::vector<u32> root(n); std::iota(root.begin(), root.end(), 0u);
  auto top = [&](u32 a) { while (root[a] != a) a = root[a] = root[root[a]]; return a; };
  for (size_t i = 0; i < m.tri.size(); i += 3) { const u32 a = top(m.tri[i]), b = top(m.tri[i + 1]), c = top(m.tri[i + 2]), r = std::min({ a, b, c }); root[a] = root[b] = root[c] = r; }
  struct Part { double v = 0; double x = 0, y = 0, z = 0; size_t tris = 0; }; std::map<u32, Part> parts;
  { std::vector<Part> acc(n); for (size_t i = 0; i < m.tri.size(); i += 3) { const u32 r = top(m.tri[i]); const float3 a = m.pos[m.tri[i]], b = m.pos[m.tri[i + 1]], c = m.pos[m.tri[i + 2]]; const float3 o = m.pos[r];
      const double ax = a.x - o.x, ay = a.y - o.y, az = a.z - o.z, bx = b.x - o.x, by = b.y - o.y, bz = b.z - o.z, cx = c.x - o.x, cy = c.y - o.y, cz = c.z - o.z;
      const double q = (ax * (by * cz - bz * cy) + ay * (bz * cx - bx * cz) + az * (bx * cy - by * cx)) / 6; Part& p = acc[r]; p.v += q; p.x += q * (ax + bx + cx) / 4; p.y += q * (ay + by + cy) / 4; p.z += q * (az + bz + cz) / 4; p.tris++; }
    for (u32 r = 0; r < n; r++) if (acc[r].tris) { Part p = acc[r]; if (p.v != 0) { p.x = p.x / p.v + m.pos[r].x; p.y = p.y / p.v + m.pos[r].y; p.z = p.z / p.v + m.pos[r].z; } parts[r] = p; } }
  u32 pool = 0; size_t most = 0; for (auto& [r, p] : parts) if (p.tris > most) { most = p.tris; pool = r; }
  Mesh balls; std::vector<char> keep(n, 0); int spheres = 0, bubbles = 0, drops = 0; const double mm = 1e3 * O.metres / J.D; FILE* list = fopen((O.out + "/" + J.name + ".parts").c_str(), "w");   // free drops: x, y, z (y up) in mm, radius of the same volume in mm
  for (auto& [r, p] : parts) { if (r == pool) { keep[r] = 1; continue; } const double req = cbrt(fabs(p.v) * 3 / (4 * M_PI)), rad = hypot(p.x, p.y);
    if (p.v <= 0) { bubbles++; continue; } if ((rad > J.r1 * J.D && p.z < 0) || hypot(rad, p.z) > O.keep * J.D) continue; if (list && req > O.crumb) fprintf(list, "%.4f %.4f %.4f %.4f\n", p.x * mm, p.z * mm, -p.y * mm, req * mm);
    if (req < O.sphere) { if (req > O.crumb) { addSphere(balls, { (float)p.x, (float)p.y, (float)p.z }, (float)req, 3); spheres++; } } else { keep[r] = 1; drops++; } }
  if (list) {                                                       // and of the main body: per 5 degrees its highest point and the widest point of what stands above 0.3 D; medians and extremes in mm
    std::vector<float> hi(72, 0.f), wide(72, 0.f); for (size_t i = 0; i < n; i++) if (top(i) == pool) { const float3 p = m.pos[i]; const float r = hypotf(p.x, p.y); const int a = std::min(71, (int)((atan2f(p.y, p.x) / 6.2831853f + .5f) * 72)); hi[a] = std::max(hi[a], p.z); if (p.z > .3f * J.D && r < J.r1 * J.D) wide[a] = std::max(wide[a], r); }
    std::sort(hi.begin(), hi.end()); std::sort(wide.begin(), wide.end()); fprintf(list, "body height %.3f max %.3f radius %.3f max %.3f\n", hi[36] * mm, hi[71] * mm, wide[36] * mm, wide[71] * mm); fclose(list); }
  // beyond r1 the pool is exactly flat (its height already fades out from r0 to r1, see main)
  const float R1 = J.r1 * J.D, edge = ceilf(R1) + 4.5f;
  for (size_t i = 0; i < n; i++) if (top(i) == pool) { float3 &p = m.pos[i], &k = m.nrm[i]; const float r = hypotf(p.x, p.y); if (r <= R1 - 5) continue; const float t = std::min((r - R1 + 5) / 6, 1.f), b = 1 - t * t * (3 - 2 * t); p.z *= b; k.x *= b; k.y *= b; const float l = sqrtf(k.x * k.x + k.y * k.y + k.z * k.z); k = { k.x / l, k.y / l, k.z / l }; if (t == 1) { p.z = 0; k = { 0, 0, 1 }; }
    if (std::max(fabsf(p.x), fabsf(p.y)) > edge - 2) { p.x = rintf(p.x * 2) / 2; p.y = rintf(p.y * 2) / 2; } }
  std::vector<u32> tri; tri.reserve(m.tri.size());                         // keep the square |x|, |y| <= edge
  for (size_t i = 0; i < m.tri.size(); i += 3) { const u32 r = top(m.tri[i]); if (!keep[r]) continue; bool in = true; if (r == pool) for (int k = 0; k < 3; k++) { const float3 p = m.pos[m.tri[i + k]]; in = in && fabsf(p.x) <= edge && fabsf(p.y) <= edge; } if (in) tri.insert(tri.end(), &m.tri[i], &m.tri[i] + 3); }
  // places no patch describes (a neck between two bodies that touch, the edge of a hole): smooth them like a membrane, three rings around included
  { std::vector<float3> sum(n, float3{ 0, 0, 0 }); for (size_t i = 0; i < tri.size(); i += 3) { const float3 a = m.pos[tri[i]], b = m.pos[tri[i + 1]], c = m.pos[tri[i + 2]]; const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z; const float3 f = { uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx }; for (int k = 0; k < 3; k++) { float3& s = sum[tri[i + k]]; s.x += f.x; s.y += f.y; s.z += f.z; } }
    for (size_t v = 0; v < n; v++) { const float3 f = sum[v], k = m.nrm[v]; const float l = f.x * f.x + f.y * f.y + f.z * f.z, d = f.x * k.x + f.y * k.y + f.z * k.z; if (l > 0 && d < .78f * sqrtf(l)) m.curv[v] = -1; } }   // nor does one whose normal isn't that of the triangles
  int lone = 0; { std::vector<u32> list; std::vector<int> at(n, -1); std::vector<char> ring; for (u32 v : tri) if (at[v] < 0 && m.curv[v] < 0) { at[v] = list.size(); list.push_back(v); } lone = list.size(); ring.assign(lone, 0);
    for (int k = 1; k <= 3 && lone; k++) { std::vector<u32> add; for (size_t i = 0; i < tri.size(); i += 3) { bool near = false; for (int a = 0; a < 3; a++) near = near || (at[tri[i + a]] >= 0 && ring[at[tri[i + a]]] < k); if (near) for (int a = 0; a < 3; a++) if (at[tri[i + a]] < 0) add.push_back(tri[i + a]); } for (u32 v : add) if (at[v] < 0) { at[v] = list.size(); list.push_back(v); ring.push_back(k); } }
    if (lone) { static const float W[4] = { 1, .75f, .4f, .12f }; std::vector<u32> t; for (size_t i = 0; i < tri.size(); i += 3) if (at[tri[i]] >= 0 || at[tri[i + 1]] >= 0 || at[tri[i + 2]] >= 0) t.insert(t.end(), &tri[i], &tri[i] + 3); std::vector<float3> sum(list.size()); std::vector<float> cnt(list.size());
      for (int it = 0; it < 200; it++) { std::fill(sum.begin(), sum.end(), float3{ 0, 0, 0 }); std::fill(cnt.begin(), cnt.end(), 0.f); for (size_t i = 0; i < t.size(); i += 3) for (int a = 0; a < 3; a++) { const int j = at[t[i + a]]; if (j < 0) continue; for (int b = 1; b < 3; b++) { const float3 q = m.pos[t[i + (a + b) % 3]]; sum[j].x += q.x; sum[j].y += q.y; sum[j].z += q.z; cnt[j]++; } }
        for (size_t j = 0; j < list.size(); j++) { float3& p = m.pos[list[j]]; const float w = .6f * W[(int)ring[j]], c = 1 / cnt[j]; p.x += w * (sum[j].x * c - p.x); p.y += w * (sum[j].y * c - p.y); p.z += w * (sum[j].z * c - p.z); } }
      std::fill(sum.begin(), sum.end(), float3{ 0, 0, 0 }); for (size_t i = 0; i < t.size(); i += 3) { const float3 a = m.pos[t[i]], b = m.pos[t[i + 1]], c = m.pos[t[i + 2]]; const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z; const float3 f = { uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx }; for (int k = 0; k < 3; k++) { const int j = at[t[i + k]]; if (j >= 0) { sum[j].x += f.x; sum[j].y += f.y; sum[j].z += f.z; } } }
      for (size_t j = 0; j < list.size(); j++) { float3& k = m.nrm[list[j]]; const float3 f = sum[j]; const float l = sqrtf(f.x * f.x + f.y * f.y + f.z * f.z), w = W[(int)ring[j]]; if (l > 1e-9f) { k = { k.x * (1 - w) + f.x / l * w, k.y * (1 - w) + f.y / l * w, k.z * (1 - w) + f.z / l * w }; const float q = sqrtf(k.x * k.x + k.y * k.y + k.z * k.z); if (q > 1e-6f) k = { k.x / q, k.y / q, k.z / q }; else k = { f.x / l, f.y / l, f.z / l }; }
        if (ring[j] < 2) m.curv[list[j]] = std::max(m.curv[list[j]], .35f); } } }
  std::vector<u32> map(n, ~0u); Coarsen k; std::vector<float> curv; auto put = [](float3 a) { return Coarsen::P3{ a.x, a.y, a.z }; };   // vertices in use
  for (u32& a : tri) { if (map[a] == ~0u) { map[a] = k.pos.size(); k.pos.push_back(put(m.pos[a])); k.nrm.push_back(put(m.nrm[a])); curv.push_back(m.curv[a]); } a = map[a]; } m = Mesh();
  const size_t fine = tri.size() / 3;
  // flat continuation: rings of ever longer edges from the square's border to an outer square
  std::vector<std::pair<u32, u32>> open; { std::vector<std::pair<u32, u32>> e; for (size_t i = 0; i < tri.size(); i += 3) for (int a = 0; a < 3; a++) { const u32 p = tri[i + a], q = tri[i + (a + 1) % 3]; const auto A = k.pos[p], B = k.pos[q]; if (std::max(fabsf(A.x), fabsf(A.y)) > edge - 2 && std::max(fabsf(B.x), fabsf(B.y)) > edge - 2) e.push_back({ p, q }); }
    std::sort(e.begin(), e.end()); for (auto& [p, q] : e) if (!std::binary_search(e.begin(), e.end(), std::make_pair(q, p))) open.push_back({ p, q }); }
  const float cell = O.metres / J.D, out = O.outer / cell; std::vector<u32> loop; { std::map<u32, u32> to(open.begin(), open.end()); u32 v = ~0u; float best = 1e9f; for (auto& [p, q] : open) { const float c = k.pos[p].x + k.pos[p].y; if (c < best) { best = c; v = p; } } for (size_t i = 0; i < open.size(); i++) { loop.push_back(v); v = to[v]; } if (loop.empty() || v != loop[0] || to.size() != open.size()) { fprintf(stderr, "%s: the pool's border is not one loop (%zu edges, %zu starts)\n", J.name.c_str(), open.size(), to.size()); if (getenv("DEBUG")) { std::map<u32, int> d; for (auto& [p, q] : open) { d[p]++; d[q]--; } int shown = 0; for (auto& [v2, c] : d) if (c && shown++ < 12) fprintf(stderr, "  odd at %.3f %.3f %.3f: %d\n", k.pos[v2].x, k.pos[v2].y, k.pos[v2].z, c); std::map<u32, int> e; for (auto& [p, q] : open) e[p]++; for (auto& [v2, c] : e) if (c > 1 && shown++ < 24) fprintf(stderr, "  double at %.3f %.3f %.3f\n", k.pos[v2].x, k.pos[v2].y, k.pos[v2].z); fprintf(stderr, "  loop from %.3f %.3f back at %.3f %.3f, edge %.3f\n", k.pos[loop[0]].x, k.pos[loop[0]].y, k.pos[v].x, k.pos[v].y, edge); } } }
  for (float E = edge, step = 1.6f; !loop.empty() && E < out;) {        // `loop` runs around the square anticlockwise from its low corner
    E = E + 2.6f * step > out ? out : E + step; step *= 1.6f; const int m = std::max(2, (int)(2 * E / step)); std::vector<u32> ring; for (int i = 0; i < 4 * m; i++) { const float t = 2.f * (i % m) / m - 1, c[4][2] = { {t, -1}, {1, t}, {-t, 1}, {-1, -t} }; ring.push_back(k.pos.size()); k.pos.push_back({ c[i / m][0] * E, c[i / m][1] * E, 0 }); k.nrm.push_back({ 0, 0, 1 }); curv.push_back(0); }
    auto d2 = [&](u32 a, u32 b) { const auto p = k.pos[a], q = k.pos[b]; return (p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y); }; const size_t nl = loop.size(), nr = ring.size(); size_t i = 0, j = 0;
    while (i < nl || j < nr) { const u32 a = loop[i % nl], b = ring[j % nr], a2 = loop[(i + 1) % nl], b2 = ring[(j + 1) % nr]; if (j >= nr || (i < nl && d2(a2, b) <= d2(a, b2))) { const u32 t[3] = { a, b, a2 }; tri.insert(tri.end(), t, t + 3); i++; } else { const u32 t[3] = { a, b, b2 }; tri.insert(tri.end(), t, t + 3); j++; } }
    loop.swap(ring); }
  k.tri.swap(tri); float off = 0; const long want = std::max<long>(1000, O.target - (long)balls.tri.size() / 3);
  static std::atomic<double> gain{ 1 };                             // how many triangles more or less to ask for: the last frame's answer is a good first guess
  if (!O.raw) { double ask = want * gain, last = 0; const Coarsen all = k;
    for (int it = 0; it < 12; it++) { if (it) k = all; off = k.plan(curv, O.finest, 1.5f * J.D, O.grade, O.turn, (size_t)ask); k.run(); const double got = k.tri.size() / 3;
      if (got > .96 * want && got < 1.02 * want) { gain = std::min(std::max(ask / want, .2), 5.); break; }
      if (got < want && (it > 5 || (it && got < 1.03 * last))) break;       // a surface this simple doesn't need more
      last = got; ask = std::min(ask * want / got, 50. * want); } }
  tri.swap(k.tri);
  const u32 base = k.pos.size(); for (size_t i = 0; i < balls.pos.size(); i++) { k.pos.push_back(put(balls.pos[i])); k.nrm.push_back(put(balls.nrm[i])); } for (u32 a : balls.tri) tri.push_back(a + base);
  // to metres, y up; drop unused vertices; order for the caches
  struct V6 { float3 p, n; }; std::vector<V6> vv(k.pos.size()), v2(k.pos.size()); size_t bad = 0; for (size_t i = 0; i < vv.size(); i++) { const auto p = k.pos[i], q = k.nrm[i]; vv[i] = { { p.x * cell, p.z * cell, -p.y * cell }, { q.x, q.z, -q.y } }; if (!std::isfinite(p.x + p.y + p.z + q.x + q.y + q.z)) bad++; }
  meshopt_optimizeVertexCache(tri.data(), tri.data(), tri.size(), vv.size()); v2.resize(meshopt_optimizeVertexFetch(v2.data(), tri.data(), tri.size(), vv.data(), vv.size(), sizeof(V6)));
  Mesh o; o.tri.swap(tri); o.pos.resize(v2.size()); o.nrm.resize(v2.size()); float hi = 0; for (size_t i = 0; i < v2.size(); i++) { o.pos[i] = v2[i].p; o.nrm[i] = v2[i].n; hi = std::max(hi, v2[i].p.y); }
  writeRtm(O.out + "/" + J.name + ".rtm", o);
  char line[400]; snprintf(line, sizeof line, "%s t* %.3f: fine %zu, kept %zu triangles %zu vertices, stands off by %.4f cells, %d drops, %d spheres, %d bubbles dropped, %d vertices smoothed, top %.4f m%s\n", J.name.c_str(), J.t, fine, o.tri.size() / 3, o.pos.size(), off, drops, spheres, bubbles, lone, hi, bad ? " BAD VERTICES" : ""); fputs(line, stdout); fflush(stdout);
}

int main(int argc, char** argv) {
  std::vector<std::string> in; int workers = 6;
  for (int i = 1; i < argc; i++) { const std::string a = argv[i]; if (a[0] != '-') { in.push_back(a); continue; } if (a == "-raw") { O.raw = true; continue; } const char* v = i + 1 < argc ? argv[++i] : "0"; const float f = atof(v);
    if (a == "-o") O.out = v; else if (a == "-metres") O.metres = f; else if (a == "-keep") O.keep = f; else if (a == "-r0") O.r0 = f; else if (a == "-r1") O.r1 = f; else if (a == "-pool") { std::stringstream l(v); for (std::string w; std::getline(l, w, ',');) { std::array<float, 3> q; if (sscanf(w.c_str(), "%f:%f:%f", &q[0], &q[1], &q[2]) != 3) { fprintf(stderr, "-pool: %s?\n", w.c_str()); return 1; } O.pool.push_back(q); } } else if (a == "-outer") O.outer = f; else if (a == "-topo") O.topo = f; else if (a == "-fit") O.fit = f; else if (a == "-fitmax") O.fitmax = f; else if (a == "-bend") O.bend = f; else if (a == "-blend") O.blend = f;
    else if (a == "-sphere") O.sphere = f; else if (a == "-crumb") O.crumb = f; else if (a == "-finest") O.finest = f; else if (a == "-grade") O.grade = f; else if (a == "-turn") O.turn = f; else if (a == "-target") O.target = f; else if (a == "-j") workers = f; else { fprintf(stderr, "unknown option %s\n", a.c_str()); return 1; } }
  std::vector<std::thread> pool; std::mutex mx; std::condition_variable cv; std::vector<Job*> queue; bool done = false; int busy = 0;
  for (int i = 0; i < workers; i++) pool.emplace_back([&] { for (;;) { Job* j; { std::unique_lock<std::mutex> l(mx); cv.wait(l, [&] { return done || !queue.empty(); }); if (queue.empty()) return; j = queue.front(); queue.erase(queue.begin()); busy++; } finish(*j); delete j; { std::lock_guard<std::mutex> l(mx); busy--; } cv.notify_all(); } });
  for (const std::string& path : in) {
    { std::unique_lock<std::mutex> l(mx); cv.wait(l, [&] { return (int)queue.size() + busy < workers + 1; }); }
    FILE* f = fopen(path.c_str(), "rb"); if (!f) { perror(path.c_str()); _exit(1); } u32 h[5]; float hd[6]; if (fread(h, 4, 5, f) != 5 || h[0] != 0x32464f56u || fread(hd, 4, 6, f) != 6) { fprintf(stderr, "%s: not a frame\n", path.c_str()); _exit(1); }
    std::vector<u8> z(h[4]), raw(h[3]); if (fread(z.data(), 1, z.size(), f) != z.size()) _exit(1); fclose(f); ZSTD_decompress(raw.data(), raw.size(), z.data(), z.size());
    const float D = hd[0], H = hd[1], ax = hd[2], ay = hd[3]; const u32 nS = h[1], nF = h[2]; float r0 = O.r0, r1 = O.r1; for (size_t i = 0; i < O.pool.size(); i++) { const auto &q = O.pool[i], &o = O.pool[i ? i - 1 : 0]; if (i && hd[4] <= o[0]) break; const float w = i && q[0] > o[0] ? std::min((hd[4] - o[0]) / (q[0] - o[0]), 1.f) : 1.f; r0 = o[1] + w * (q[1] - o[1]); r1 = o[2] + w * (q[2] - o[2]); }
    const short *ps = (short*)raw.data(), *pf = ps + 3 * nS; const u8* lo = (u8*)(pf + 3 * nF);
    // brick grid; bricks at the low side of a stored one are added, since a cube of cell centres belongs to its lowest corner
    int nx = 0, ny = 0, nz = 0; for (u32 i = 0; i < nS + nF; i++) { nx = std::max(nx, ps[3 * i] + 2); ny = std::max(ny, ps[3 * i + 1] + 2); nz = std::max(nz, ps[3 * i + 2] + 2); }
    std::vector<int> grid((size_t)nx * ny * nz, EMPTY); auto at = [&](int x, int y, int z) -> int& { return grid[x + (size_t)nx * (y + (size_t)ny * z)]; };
    for (u32 i = 0; i < nF; i++) at(pf[3 * i], pf[3 * i + 1], pf[3 * i + 2]) = FULL;
    const float far = (r1 + .35f) * D; std::vector<short> pos; std::vector<u16> fill; auto add = [&](int x, int y, int z) { at(x, y, z) = pos.size() / 3; pos.push_back(x); pos.push_back(y); pos.push_back(z); };
    std::vector<int> src; for (u32 i = 0; i < nS; i++) { const short* p = ps + 3 * i; add(p[0], p[1], p[2]); src.push_back(i); }
    std::vector<int> value; for (u32 i = 0; i < nS; i++) for (int k = 1; k < 8; k++) { const int x = ps[3 * i] - (k & 1), y = ps[3 * i + 1] - ((k >> 1) & 1), q = ps[3 * i + 2] - (k >> 2); if (x < 0 || y < 0 || q < 0) continue; const int c = at(x, y, q); if (c >= 0) continue; value.push_back(c == FULL ? 65535 : 0); add(x, y, q); }
    // beyond the disc the pool is still: bricks there get the exact flat film, up to the corners of the square
    const float edge = ceilf(r1 * D) + 4.5f; const int bz = (int)(H + .5f) / 8; std::vector<int> flat;
    for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++) { const float dx = std::max({ 0.f, ax - 8 * x - 7, 8 * x - ax }), dy = std::max({ 0.f, ay - 8 * y - 7, 8 * y - ay }), dmin = hypotf(dx, dy); if (dmin <= r1 * D + 1 || dx > edge + 6 || dy > edge + 6) continue;
      for (int q = 0; q < nz; q++) { const int c = at(x, y, q); if (q > bz + 1) continue; if (q < bz && c < 0) { at(x, y, q) = FULL; continue; } if (c < 0) { value.push_back(0); add(x, y, q); } flat.push_back(at(x, y, q)); } }
    // between r0 and r1 the pool's height over the rest level fades out, column by column (what floats above it stays)
    const float R0 = r0 * D, R1 = r1 * D; struct Column { int x, y; float to[64]; int clear[64]; }; std::vector<Column> cols;
    for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++) { const float fx = std::max(fabsf(8 * x - ax), fabsf(8 * x + 7 - ax)), fy = std::max(fabsf(8 * y - ay), fabsf(8 * y + 7 - ay)), dx = std::max({ 0.f, ax - 8 * x - 7, 8 * x - ax }), dy = std::max({ 0.f, ay - 8 * y - 7, 8 * y - ay });
      if (hypotf(fx, fy) <= R0 || hypotf(dx, dy) > r1 * D + 1) continue; Column c{ x, y, {}, {} }; float lo_ = H, hi_ = H;
      for (int l = 0; l < 64; l++) { const float r = hypotf(8 * x + (l & 7) - ax, 8 * y + (l >> 3) - ay); c.to[l] = -1; if (r <= R0) continue; float h = 0; bool on = true; int z = 0;
        for (int q = 0; q < nz && on; q++) { const int b = at(x, y, q); if (b == FULL) { h += 8; z += 8; continue; } if (b == EMPTY) break; for (int k = 0; k < 8 && on; k++, z++) { const size_t i = (size_t)b * B3 + l + 64 * k; const float f = b < (int)nS ? (lo[i] | (lo[(size_t)nS * B3 + i] << 8)) / 65535.f : value[b - nS] ? 1.f : 0.f; h += f; on = f > .002f; } }
        const float t = std::min((r - R0) / (R1 - R0), 1.f), b = 1 - t * t * t * (10 - 15 * t + 6 * t * t), L = h - .5f; c.to[l] = H + b * (L - H); c.clear[l] = z; lo_ = std::min(lo_, c.to[l]); hi_ = std::max(hi_, c.to[l]); }
      for (int q = std::max(0, (int)(lo_ - 2) / 8); q <= (int)(hi_ + 3) / 8 && q < nz; q++) { const int b = at(x, y, q); if (b < 0) { value.push_back(b == FULL ? 65535 : 0); add(x, y, q); } } cols.push_back(c); }
    const int nb = pos.size() / 3; fill.assign((size_t)nb * B3, 0); const size_t nn = (size_t)nS * B3; for (size_t i = 0; i < nn; i++) fill[i] = lo[i] | (lo[nn + i] << 8); for (int i = nS; i < nb; i++) if (value[i - nS]) std::fill_n(&fill[(size_t)i * B3], B3, (u16)65535);
    for (int b : flat) for (int l = 0; l < B3; l++) { const float s = std::min(std::max(H + .5f - (8 * pos[3 * b + 2] + (l >> 6)), 0.f), 1.f); fill[(size_t)b * B3 + l] = (u16)(s * 65535 + .5f); }
    for (const Column& c : cols) for (int l = 0; l < 64; l++) if (c.to[l] >= 0) for (int q = 0; q < nz; q++) { const int b = at(c.x, c.y, q); if (b < 0) continue; for (int k = 0; k < 8; k++) { const int z = 8 * q + k; if (z > std::max(c.clear[l], (int)c.to[l] + 2)) break; fill[(size_t)b * B3 + l + 64 * k] = (u16)(std::min(std::max(c.to[l] + .5f - z, 0.f), 1.f) * 65535 + .5f); } }
    Vol v{}; v.nx = nx; v.ny = ny; v.nz = nz; v.ax = ax; v.ay = ay; v.H = H; v.Rflat = far; std::vector<void*> mem;
    auto dev = [&](size_t bytes, const void* from) { void* p; cudaError_t e; for (int k = 0; (e = cudaMalloc(&p, bytes)) == cudaErrorMemoryAllocation && k < 600; k++) usleep(1000000); CK(e);   // the card is shared: wait for room
      mem.push_back(p); if (from) CK(cudaMemcpy(p, from, bytes, cudaMemcpyHostToDevice)); return p; };
    v.grid = (int*)dev(grid.size() * 4, grid.data()); v.fill = (u16*)dev(fill.size() * 2, fill.data()); v.pos = (short*)dev(pos.size() * 2, pos.data());
    int* count = (int*)dev(4, nullptr); int* sid = (int*)dev((size_t)nb * B3 * 4, nullptr); int* cells = (int*)dev((size_t)nb * 200 * 4, nullptr); int n = 0;
    CK(cudaMemset(count, 0, 4)); kList<<<nb, B3>>>(v, nb, sid, cells, count, nb * 200); CK(cudaMemcpy(&n, count, 4, cudaMemcpyDeviceToHost)); if (n > nb * 200) { fprintf(stderr, "too many cells\n"); _exit(1); } v.sid = sid;
    Surfel *s0 = (Surfel*)dev(sizeof(Surfel) * (size_t)n, nullptr), *s1 = (Surfel*)dev(sizeof(Surfel) * (size_t)n, nullptr); const int g = (n + 127) / 128;
    kNormals<<<g, 128>>>(v, cells, n, s0); v.surf = s0; kFit<<<g, 128>>>(v, cells, n, s1, 2.6f, 0, 0, false); v.surf = s1; kFit<<<g, 128>>>(v, cells, n, s0, 3.6f, 0, 0, false); v.surf = s0; kFit<<<g, 128>>>(v, cells, n, s1, O.fit, O.fitmax, O.bend, true); v.surf = s1;
    u16* sm = (u16*)dev((size_t)nb * B3 * 2, nullptr); kSmooth<<<nb, B3>>>(v, nb, O.topo, sm); v.smooth = sm; u16 *wide = (u16*)dev((size_t)nb * B3 * 2, nullptr), *thin = (u16*)dev((size_t)nb * B3 * 2, nullptr); kSmooth<<<nb, B3>>>(v, nb, 1.2f, wide); kThin<<<nb, B3>>>(v, wide, thin); v.smooth = thin;
    int* vid = (int*)dev((size_t)nb * B3 * 4, nullptr); const int vcap = n * 2 + nb * 80 + 1000; float3 *pp = (float3*)dev((size_t)vcap * 12, nullptr), *pn = (float3*)dev((size_t)vcap * 12, nullptr); float* pc = (float*)dev((size_t)vcap * 4, nullptr); int nv = 0, nt = 0;
    CK(cudaMemset(count, 0, 4)); kVertices<<<nb, B3>>>(v, vid, pp, pn, count, vcap); CK(cudaMemcpy(&nv, count, 4, cudaMemcpyDeviceToHost)); if (nv > vcap) { fprintf(stderr, "too many vertices\n"); _exit(1); } v.vid = vid;
    int3* pt = (int3*)dev((size_t)vcap * 2 * 12, nullptr); CK(cudaMemset(count, 0, 4)); kTriangles<<<nb, B3>>>(v, pt, count, vcap * 2); CK(cudaMemcpy(&nt, count, 4, cudaMemcpyDeviceToHost)); if (nt > vcap * 2) { fprintf(stderr, "too many triangles\n"); _exit(1); }
    kProject<<<(nv + 127) / 128, 128>>>(v, pp, pn, pc, nv, O.blend, 4);
    Job* j = new Job; std::string name = path.substr(path.find_last_of('/') + 1); j->name = name.substr(0, name.find_last_of('.')); j->D = D; j->t = hd[4]; j->r0 = r0; j->r1 = r1; j->m.pos.resize(nv); j->m.nrm.resize(nv); j->m.curv.resize(nv); CK(cudaMemcpy(j->m.curv.data(), pc, (size_t)nv * 4, cudaMemcpyDeviceToHost)); j->m.tri.resize((size_t)nt * 3);
    CK(cudaMemcpy(j->m.pos.data(), pp, (size_t)nv * 12, cudaMemcpyDeviceToHost)); CK(cudaMemcpy(j->m.nrm.data(), pn, (size_t)nv * 12, cudaMemcpyDeviceToHost)); CK(cudaMemcpy(j->m.tri.data(), pt, (size_t)nt * 12, cudaMemcpyDeviceToHost)); for (void* p : mem) CK(cudaFree(p));
    for (float3& p : j->m.pos) { p.x -= ax; p.y -= ay; p.z -= H; }
    { std::lock_guard<std::mutex> l(mx); queue.push_back(j); } cv.notify_all();
  }
  { std::lock_guard<std::mutex> l(mx); done = true; } cv.notify_all(); for (auto& t : pool) t.join();
}
