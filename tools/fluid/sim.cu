// Sparse free-surface lattice Boltzmann solver for a drop falling into water (one GPU, liquid only, air = constant pressure).
//
//   bulk       D3Q27, cumulant collision (all cumulants above second order relaxed fully), in-place streaming, populations in fp16
//   surface    volume of fluid. Every interface cell holds a plane (PLIC); mass crosses a link in proportion to the wet part of
//              that link's cross-section, taken from the donor cell's plane. A least-squares paraboloid through the planes of the
//              5x5x5 neighbourhood gives curvature (surface tension) and a refined normal; what the paraboloid can't follow is grid
//              noise and is levelled out by a small conservative mass exchange between interface cells (kf).
//   memory     8x8x8 bricks, allocated where there is liquid: 55 bytes a cell, plus 24 bytes near the surface
//   -then T:D:R:side:top:gb,...   from time T on (or when the memory is used up) the run goes on with larger cells (D cells per drop, at least a fifth
//              fewer than before) in a wider pool: the late, slow waves need room, not detail
//   -save P    writes the state at every change of stage to P1.bin, P2.bin, ...; the same command with -load P1.bin goes on from there
//
// Lengths are cells and times steps inside; the command line uses drop diameters D and D/U. z is up.
#include <cuda_runtime.h>
#include <cuda_fp16.h>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#include <zstd.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long long u64;
#define HD __host__ __device__ __forceinline__
#define DEV __device__ __forceinline__
#define CK(x) do { cudaError_t e_ = (x); if (e_ != cudaSuccess) { fprintf(stderr, "CUDA: %s at %s:%d\n", cudaGetErrorString(e_), __FILE__, __LINE__); exit(1); } } while (0)

// ---------------------------------------------------------------------------------------------------- lattice
constexpr int Q = 27, B3 = 512, MARGIN = 1;                 // every cell within MARGIN of an interface cell has its brick (looked at after each step)
enum Type : u8 { G, F, I, S, IF, IG, GI, FI };             // gas, fluid, interface, solid; and changes under way (from, to)
constexpr int DC[Q][3] = { {0,0,0}, {1,0,0},{-1,0,0}, {0,1,0},{0,-1,0}, {0,0,1},{0,0,-1}, {1,1,0},{-1,-1,0}, {1,0,1},{-1,0,-1}, {0,1,1},{0,-1,-1},
  {1,-1,0},{-1,1,0}, {1,0,-1},{-1,0,1}, {0,1,-1},{0,-1,1}, {1,1,1},{-1,-1,-1}, {1,1,-1},{-1,-1,1}, {1,-1,1},{-1,1,-1}, {-1,1,1},{1,-1,-1} };
constexpr u64 packDirs(int a) { u64 r = 0; for (int i = 0; i < Q; i++) r |= u64(DC[i][a] + 1) << (2 * i); return r; }
constexpr u64 DX = packDirs(0), DY = packDirs(1), DZ = packDirs(2);
HD constexpr int cx(int i) { return int((DX >> (2 * i)) & 3) - 1; }
HD constexpr int cy(int i) { return int((DY >> (2 * i)) & 3) - 1; }
HD constexpr int cz(int i) { return int((DZ >> (2 * i)) & 3) - 1; }
HD constexpr int opp(int i) { return i == 0 ? 0 : (i & 1) ? i + 1 : i - 1; }
HD constexpr float wq(int i) { const int n = (cx(i) != 0) + (cy(i) != 0) + (cz(i) != 0); return n == 0 ? 8.f / 27 : n == 1 ? 2.f / 27 : n == 2 ? 1.f / 54 : 1.f / 216; }
HD constexpr int dirOf(int a, int b, int c) { for (int i = 0; i < Q; i++) if (cx(i) == a && cy(i) == b && cz(i) == c) return i; return -1; }
template<class Fn, int... K> HD void forImpl(std::integer_sequence<int, K...>, Fn&& fn) { (fn(std::integral_constant<int, K>{}), ...); }
template<int N, class Fn> HD void forN(Fn&& fn) { forImpl(std::make_integer_sequence<int, N>{}, fn); }

struct Params {
  __half* f; u8* t; int *nb, *ss; short* pos;                       // per brick slot (0: the missing brick): populations, types, 27 neighbours, surface slot, position
  float* m; u16* phi; __half *ex, *d, *d2, *kap, *res; u32 *n, *n2;  // per surface slot (0: none): mass, fill level, excess mass, planes, curvature, roughness
  float om, gz, sig, kf, eps, umax;
  float ax, ay, Rw, zw, zsink, ztop, sponge;                        // axis, inner radius and top of the ring wall, level below which water outside is removed
  float *lost;
};
__constant__ Params P;

struct Cell { int s, l; };
DEV Cell at(const int* nb, int s, int x, int y, int z) {            // the cell at local position x, y, z in [-8, 15]
  const int b = ((x + 8) >> 3) + 3 * ((y + 8) >> 3) + 9 * ((z + 8) >> 3);
  return { b == 13 ? s : nb[b], (x & 7) | ((y & 7) << 3) | ((z & 7) << 6) };
}
DEV __half* pop(int s, int i, int l) { return P.f + (size_t)s * (Q * B3) + (i * B3 + l); }
DEV float getf(const __half* p) { return __half2float(*p) * (1.f / 32768); }
DEV void putf(__half* p, float v) { *p = __float2half(v * 32768.f); }
DEV u8 typeAt(Cell c) { return P.t[c.s * B3 + c.l]; }

// populations are stored as f - w. "in": what streams into the cell in step t; "out": what left it in the last collision
template<int ODD> DEV void loadIn(const int* nb, int s, int l, float* f) {
  const int x = l & 7, y = (l >> 3) & 7, z = l >> 6; f[0] = getf(pop(s, 0, l));
  forN<13>([&](auto K) { constexpr int i = 2 * K + 1; const Cell c = at(nb, s, x + cx(i), y + cy(i), z + cz(i));
    f[i] = getf(pop(s, ODD ? i : i + 1, l)); f[i + 1] = getf(pop(c.s, ODD ? i + 1 : i, c.l)); });
}
template<int ODD> DEV void loadOut(const int* nb, int s, int l, float* f) {
  const int x = l & 7, y = (l >> 3) & 7, z = l >> 6; f[0] = getf(pop(s, 0, l));
  forN<13>([&](auto K) { constexpr int i = 2 * K + 1; const Cell c = at(nb, s, x + cx(i), y + cy(i), z + cz(i));
    f[i] = getf(pop(c.s, ODD ? i : i + 1, c.l)); f[i + 1] = getf(pop(s, ODD ? i + 1 : i, l)); });
}
template<int ODD> DEV void store(const int* nb, int s, int l, const float* f) {
  const int x = l & 7, y = (l >> 3) & 7, z = l >> 6; putf(pop(s, 0, l), f[0]);
  forN<13>([&](auto K) { constexpr int i = 2 * K + 1; const Cell c = at(nb, s, x + cx(i), y + cy(i), z + cz(i));
    putf(pop(c.s, ODD ? i + 1 : i, c.l), f[i]); putf(pop(s, ODD ? i : i + 1, l), f[i + 1]); });
}
struct Mac { float r, x, y, z; };                                   // density and momentum
DEV Mac macro(const float* f) {
  Mac m = { 0, 0, 0, 0 };
  forN<Q>([&](auto K) { constexpr int i = K; m.r += f[i];
    if constexpr (cx(i) != 0) m.x += cx(i) > 0 ? f[i] : -f[i];
    if constexpr (cy(i) != 0) m.y += cy(i) > 0 ? f[i] : -f[i];
    if constexpr (cz(i) != 0) m.z += cz(i) > 0 ? f[i] : -f[i]; });
  m.r += 1.f; return m;
}
DEV void equilibrium(float r, float u, float v, float w, float* f) {
  const float a[3] = { .5f * (u * u - u + 1.f / 3), 2.f / 3 - u * u, .5f * (u * u + u + 1.f / 3) };
  const float b[3] = { .5f * (v * v - v + 1.f / 3), 2.f / 3 - v * v, .5f * (v * v + v + 1.f / 3) };
  const float c[3] = { .5f * (w * w - w + 1.f / 3), 2.f / 3 - w * w, .5f * (w * w + w + 1.f / 3) };
  forN<Q>([&](auto K) { constexpr int i = K; f[i] = r * a[cx(i) + 1] * b[cy(i) + 1] * c[cz(i) + 1] - wq(i); });
}

DEV void gauss(float r, float u, float v, float w, float kxx, float kyy, float kzz, float kxy, float kxz, float kyz, float* f) {   // populations of a Gaussian of this covariance around the mean velocity
  const float ir = 1.f / r;
  float k[3][3][3];                                                 // [z][y][x]: central moments, turned into populations axis by axis
  const float u2 = u * u, v2 = v * v, w2 = w * w;
  auto even = [&](float (&o)[3], float k0, float k2) { const float s = k0 * u2 + k2, d = k0 * u; o[0] = .5f * (s - d); o[1] = k0 - s; o[2] = .5f * (s + d); };
  auto odd = [&](float (&o)[3], float k1) { const float s = 2 * u * k1; o[0] = .5f * (s - k1); o[1] = -s; o[2] = .5f * (s + k1); };
  even(k[0][0], r, kxx); odd(k[0][1], kxy); odd(k[1][0], kxz);
  even(k[0][2], kyy, (kxx * kyy + 2 * kxy * kxy) * ir); even(k[2][0], kzz, (kxx * kzz + 2 * kxz * kxz) * ir);
  even(k[1][1], kyz, (kxx * kyz + 2 * kxy * kxz) * ir);
  odd(k[1][2], (kyy * kxz + 2 * kxy * kyz) * ir); odd(k[2][1], (kzz * kxy + 2 * kxz * kyz) * ir);
  even(k[2][2], (kyy * kzz + 2 * kyz * kyz) * ir, (kxx * kyy * kzz + 2 * (kxx * kyz * kyz + kyy * kxz * kxz + kzz * kxy * kxy) + 8 * kxy * kxz * kyz) * ir * ir);
  auto gen = [](float& a, float& b, float& c, float v, float v2) { const float s = a * v2 + 2 * v * b + c, d = a * v + b, k0 = a; a = .5f * (s - d); b = k0 - s; c = .5f * (s + d); };
  forN<3>([&](auto Z) { forN<3>([&](auto X) { gen(k[Z][0][X], k[Z][1][X], k[Z][2][X], v, v2); }); });
  forN<3>([&](auto Y) { forN<3>([&](auto X) { gen(k[0][Y][X], k[1][Y][X], k[2][Y][X], w, w2); }); });
  forN<Q>([&](auto K) { constexpr int i = K; f[i] = k[cz(i) + 1][cy(i) + 1][cx(i) + 1] - wq(i); });
}

DEV void collide(float* f, float om, float damp) {
  Mac m = macro(f);
  float xx = 1.f / 3, yy = 1.f / 3, zz = 1.f / 3, xy = 0, xz = 0, yz = 0;
  forN<Q>([&](auto K) { constexpr int i = K; constexpr int a = cx(i), b = cy(i), c = cz(i);
    if constexpr (a != 0) xx += f[i];
    if constexpr (b != 0) yy += f[i];
    if constexpr (c != 0) zz += f[i];
    if constexpr (a * b != 0) xy += a * b > 0 ? f[i] : -f[i];
    if constexpr (a * c != 0) xz += a * c > 0 ? f[i] : -f[i];
    if constexpr (b * c != 0) yz += b * c > 0 ? f[i] : -f[i]; });
  float r = m.r; bool bad = !(r > .6f && r < 1.7f); if (bad) r = r < .6f ? .6f : 1.7f;
  const float ir = 1.f / r; float u = m.x * ir, v = m.y * ir, w = m.z * ir + .5f * P.gz;
  const float s2 = u * u + v * v + w * w;
  if (!(s2 < P.umax * P.umax)) { const float k = s2 > 0 ? P.umax * rsqrtf(s2) : 0; u *= k; v *= k; w *= k; bad = true; if (!(s2 < 1e6f)) u = v = w = 0; }
  const float jx = r * u, jy = r * v, jz = bad ? r * w : m.z;
  float kxx, kyy, kzz, kxy, kxz, kyz;                               // second central moments
  if (bad) { kxx = kyy = kzz = r / 3; kxy = kxz = kyz = 0; }
  else {
    kxx = xx - 2 * u * jx + r * u * u; kyy = yy - 2 * v * jy + r * v * v; kzz = zz - 2 * w * jz + r * w * w;
    kxy = xy - u * jy - v * jx + r * u * v; kxz = xz - u * jz - w * jx + r * u * w; kyz = yz - v * jz - w * jy + r * v * w;
  }
  // relax: deviator with om, trace fully; the terms with dx.. repair the lattice's missing third order (Geier et al. 2015)
  const float T = kxx + kyy + kzz, D1 = kxx - kyy, D2 = kxx - kzz;
  const float dx = -.5f * om * ir * (D1 + D2) - .5f * ir * (T - r), dy = dx + 1.5f * om * ir * D1, dz = dx + 1.5f * om * ir * D2;
  const float ex = u * u * dx, ey = v * v * dy, ez = w * w * dz, q = 3 * r * (1 - .5f * om);
  const float d1 = (1 - om) * D1 - q * (ex - ey), d2 = (1 - om) * D2 - q * (ex - ez), tr = r - 1.5f * r * (ex + ey + ez);
  kxx = (tr + d1 + d2) * (1.f / 3); kyy = kxx - d1; kzz = kxx - d2; kxy *= 1 - om; kxz *= 1 - om; kyz *= 1 - om;
  u = u * damp; v = v * damp; w = (w + .5f * P.gz) * damp; gauss(r, u, v, w, kxx, kyy, kzz, kxy, kxz, kyz, f);
}

template<int ODD> __global__ void kCollide(const int* list) {
  __shared__ int nb[27];
  const int s = list[blockIdx.x], l = threadIdx.x;
  if (l < 27) nb[l] = P.nb[27 * s + l];
  __syncthreads();
  const u8 ty = P.t[s * B3 + l]; if (ty != F && ty != I) return;
  const int x = l & 7, y = (l >> 3) & 7, z = l >> 6;
  float damp = 1;
  if (P.sponge > 0 && 8 * P.pos[4 * s + 2] + z < P.zw) { const float gx = 8 * P.pos[4 * s] + x - P.ax, gy = 8 * P.pos[4 * s + 1] + y - P.ay, q = fminf((sqrtf(gx * gx + gy * gy) - (P.Rw - P.sponge)) / P.sponge, 1.f); if (q > 0) damp = 1 - .02f * q * q; }   // the waves in the pool's outermost ring; drops above it fly on
  __half *a[13], *b[13]; float f[Q]; f[0] = getf(pop(s, 0, l));
  forN<13>([&](auto K) { constexpr int i = 2 * K + 1; const Cell c = at(nb, s, x + cx(i), y + cy(i), z + cz(i));
    a[K] = pop(s, ODD ? i : i + 1, l); b[K] = pop(c.s, ODD ? i + 1 : i, c.l); f[i] = getf(a[K]); f[i + 1] = getf(b[K]); });
  collide(f, P.om, damp);
  putf(pop(s, 0, l), f[0]);
  forN<13>([&](auto K) { constexpr int i = 2 * K + 1; putf(b[K], f[i]); putf(a[K], f[i + 1]); });
}

// ---------------------------------------------------------------------------------------------------- planes in cells
HD float volumeBelow(double al, double m1, double m2, double m3) {  // part of the unit cube with m.x < al; m >= 0, sum 1. Differences of third powers: needs doubles where a component is small
  auto c = [](double v) { return v > 0 ? v * v * v : 0.; }; m1 = fmax(m1, 1e-4); m2 = fmax(m2, 1e-4); m3 = fmax(m3, 1e-4);
  return (float)((c(al) - c(al - m1) - c(al - m2) - c(al - m3) + c(al - m1 - m2) + c(al - m1 - m3) + c(al - m2 - m3)) / (6 * m1 * m2 * m3));
}
DEV float planeOffset(float V0, float3 n) {                        // d of the plane n.r = d (r from the cell's centre, liquid below) that cuts off the volume V0 (Scardovelli & Zaleski 2000)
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
DEV u32 packN(float3 n) {
  const float s = 1.f / (fabsf(n.x) + fabsf(n.y) + fabsf(n.z)); float x = n.x * s, y = n.y * s;
  if (n.z < 0) { const float a = (1 - fabsf(y)) * (x < 0 ? -1.f : 1.f), b = (1 - fabsf(x)) * (y < 0 ? -1.f : 1.f); x = a; y = b; }
  return (u32)(int)rintf((x * .5f + .5f) * 65534) | ((u32)(int)rintf((y * .5f + .5f) * 65534) << 16);
}
DEV float3 unit(float3 n) { const float s = rsqrtf(fmaxf(n.x * n.x + n.y * n.y + n.z * n.z, 1e-20f)); return make_float3(n.x * s, n.y * s, n.z * s); }
DEV float3 unpackN(u32 p) {
  float x = (p & 65535) * (2.f / 65534) - 1, y = (p >> 16) * (2.f / 65534) - 1; const float z = 1 - fabsf(x) - fabsf(y);
  if (z < 0) { const float a = (1 - fabsf(y)) * (x < 0 ? -1.f : 1.f), b = (1 - fabsf(x)) * (y < 0 ? -1.f : 1.f); x = a; y = b; }
  return unit(make_float3(x, y, z));
}
DEV float dot3(float3 a, float3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
DEV float fillAt(Cell c, float own) { const u8 t = typeAt(c); return t == F ? 1.f : t == I ? P.phi[P.ss[c.s] * B3 + c.l] * (1.f / 65535) : t == S ? own : 0.f; }

__global__ void kPlanes(const int* cells, int n) {                  // first normals and planes, from the fill levels
  const int i = blockIdx.x * blockDim.x + threadIdx.x; if (i >= n) return;
  const int s = cells[i] >> 9, l = cells[i] & 511, x = l & 7, y = (l >> 3) & 7, z = l >> 6, o = P.ss[s] * B3 + l; const int* nb = P.nb + 27 * s;
  const float own = P.phi[o] * (1.f / 65535); float3 g = make_float3(0, 0, 0);
  forN<26>([&](auto K) { constexpr int i = K + 1, m = (cx(i) != 0) + (cy(i) != 0) + (cz(i) != 0); constexpr float w = m == 1 ? 4 : m == 2 ? 2 : 1;
    const float v = w * fillAt(at(nb, s, x + cx(i), y + cy(i), z + cz(i)), own); g.x -= cx(i) * v; g.y -= cy(i) * v; g.z -= cz(i) * v; });
  if (dot3(g, g) < 1e-6f) g = make_float3(.05f, .03f, 1);
  g = unit(g); P.n[o] = packN(g); P.d[o] = __float2half(planeOffset(own, g));
}

__global__ void kFit(const int* cells, int n) {                     // paraboloid through the planes around: curvature, better normal, roughness
  const int i = blockIdx.x * blockDim.x + threadIdx.x; if (i >= n) return;
  const int s = cells[i] >> 9, l = cells[i] & 511, x = l & 7, y = (l >> 3) & 7, z = l >> 6, o = P.ss[s] * B3 + l; const int* nb = P.nb + 27 * s;
  const float3 e3 = unpackN(P.n[o]); const float d = __half2float(P.d[o]);
  const float3 e1 = unit(fabsf(e3.x) > .6f ? make_float3(-e3.z, 0, e3.x) : make_float3(0, e3.z, -e3.y));
  const float3 e2 = make_float3(e3.y * e1.z - e3.z * e1.y, e3.z * e1.x - e3.x * e1.z, e3.x * e1.y - e3.y * e1.x);
  float M[21], b[6]; for (int k = 0; k < 21; k++) M[k] = 0; for (int k = 0; k < 6; k++) b[k] = 0;
  auto add = [&](float px, float py, float pz, float w) {
    const float q[6] = { 1, px, py, .5f * px * px, px * py, .5f * py * py }; int k = 0;
    for (int r = 0; r < 6; r++) { const float wq = w * q[r]; for (int c = 0; c <= r; c++) M[k++] += wq * q[c]; b[r] += wq * pz; }
  };
  auto weight = [](float v) { return fminf(1.f, 12 * v * (1 - v)) + .02f; };
  add(0, 0, 0, weight(P.phi[o] * (1.f / 65535)));
  for (int c = -2; c <= 2; c++) for (int bb = -2; bb <= 2; bb++) for (int a = -2; a <= 2; a++) {
    const int r2 = a * a + bb * bb + c * c; if (r2 == 0 || r2 > 6) continue;
    const Cell q = at(nb, s, x + a, y + bb, z + c); if (typeAt(q) != I) continue;
    const int oj = P.ss[q.s] * B3 + q.l; const float3 nj = unpackN(P.n[oj]); const float cs = dot3(nj, e3); if (cs < .3f) continue;
    const float dj = __half2float(P.d[oj]); const float3 p = make_float3(a + dj * nj.x - d * e3.x, bb + dj * nj.y - d * e3.y, c + dj * nj.z - d * e3.z);
    const float px = dot3(p, e1), py = dot3(p, e2), pz = dot3(p, e3); if (fabsf(pz) > 1.8f) continue;
    add(px, py, pz, cs * expf(-.28f * (px * px + py * py)) * weight(P.phi[oj] * (1.f / 65535)));
  }
  const float ridge = 1e-3f; M[0] += 1e-6f; M[2] += ridge; M[5] += ridge; M[9] += ridge; M[14] += ridge; M[20] += ridge;
  for (int r = 0; r < 6; r++) for (int c = 0; c <= r; c++) {        // Cholesky, packed lower triangle
    float v = M[r * (r + 1) / 2 + c]; for (int k = 0; k < c; k++) v -= M[r * (r + 1) / 2 + k] * M[c * (c + 1) / 2 + k];
    M[r * (r + 1) / 2 + c] = r == c ? sqrtf(fmaxf(v, 1e-9f)) : v / M[c * (c + 1) / 2 + c];
  }
  for (int r = 0; r < 6; r++) { for (int k = 0; k < r; k++) b[r] -= M[r * (r + 1) / 2 + k] * b[k]; b[r] /= M[r * (r + 1) / 2 + r]; }
  for (int r = 5; r >= 0; r--) { for (int k = r + 1; k < 6; k++) b[r] -= M[k * (k + 1) / 2 + r] * b[k]; b[r] /= M[r * (r + 1) / 2 + r]; }
  const float bx = b[1], by = b[2], q = 1 + bx * bx + by * by, k = -((1 + by * by) * b[3] - 2 * bx * by * b[4] + (1 + bx * bx) * b[5]) / (q * sqrtf(q));
  const float3 n2 = unit(make_float3(e3.x - bx * e1.x - by * e2.x, e3.y - bx * e1.y - by * e2.y, e3.z - bx * e1.z - by * e2.z));
  P.n2[o] = packN(n2); P.d2[o] = __float2half(planeOffset(P.phi[o] * (1.f / 65535), n2));
  P.kap[o] = __float2half(fminf(fmaxf(k, -1.f), 1.f)); P.res[o] = __float2half(fminf(fmaxf(b[0], -.5f), .5f));
}

template<int ODD> __global__ void kExchange(const int* cells, int n) {   // mass through the links, and populations coming from the gas
  const int i0 = blockIdx.x * blockDim.x + threadIdx.x; if (i0 >= n) return;
  const int s = cells[i0] >> 9, l = cells[i0] & 511, x = l & 7, y = (l >> 3) & 7, z = l >> 6, o = P.ss[s] * B3 + l; const int* nb = P.nb + 27 * s;
  float in[Q], out[Q]; loadIn<ODD>(nb, s, l, in); loadOut<ODD>(nb, s, l, out);
  const Mac mc = macro(out); const float ir = 1.f / mc.r; float u = mc.x * ir, v = mc.y * ir, w = mc.z * ir;
  const float s2 = u * u + v * v + w * w; if (s2 > P.umax * P.umax) { const float k = P.umax * rsqrtf(s2); u *= k; v *= k; w *= k; }
  float feq[Q]; equilibrium(1 + 3 * P.sig * __half2float(P.kap[o]), u, v, w, feq);
  const float3 e = unpackN(P.n2[o]); const float d = __half2float(P.d2[o]), rough = __half2float(P.res[o]), own = P.phi[o] * (1.f / 65535);
  float m = P.m[o];
  forN<26>([&](auto K) { constexpr int i = K + 1; const Cell c = at(nb, s, x + cx(i), y + cy(i), z + cz(i)); const u8 t = typeAt(c);
    if (t == S) return;
    const int oj = P.ss[c.s] * B3 + c.l; m += __half2float(P.ex[oj]);
    if (t == G) { // population opp(i) comes from there: anti-bounce-back at gas pressure plus surface tension
      const float v = feq[i] + feq[opp(i)] - out[i];
      if constexpr (i & 1) putf(pop(c.s, ODD ? i + 1 : i, c.l), v); else putf(pop(s, ODD ? i - 1 : i, l), v);
      return;
    }
    const float df = in[opp(i)] - out[i]; if (t == F) { m += df; return; }
    const float3 ej = unpackN(P.n2[oj]); const bool donor = df > 0; const float3 a = donor ? ej : e;
    const float depth = donor ? __half2float(P.d2[oj]) + .5f * (cx(i) * a.x + cy(i) * a.y + cz(i) * a.z) : d - .5f * (cx(i) * a.x + cy(i) * a.y + cz(i) * a.z);
    constexpr float lx = cx(i) ? 1.f / 9 : 4.f / 9, ly = cy(i) ? 1.f / 9 : 4.f / 9, lz = cz(i) ? 1.f / 9 : 4.f / 9;
    float q = depth * .7746f * rsqrtf(a.x * a.x * lx + a.y * a.y * ly + a.z * a.z * lz) + .5f; q = fminf(fmaxf(q, 0.f), 1.f);
    const float vj = P.phi[oj] * (1.f / 65535), wj = 16 * own * (1 - own) * vj * (1 - vj) * fmaxf(dot3(e, ej), 0.f);
    m += q * q * (3 - 2 * q) * df + P.kf * wj * 6 * wq(i) * (rough - __half2float(P.res[oj]));
  });
  P.m[o] = m;
}

// ---------------------------------------------------------------------------------------------------- cells that change type
template<int ODD> __global__ void kDecide(const int* cells, int n) {    // after the collision of step ODD: which interface cells filled up or ran dry?
  const int i0 = blockIdx.x * blockDim.x + threadIdx.x; if (i0 >= n) return;
  const int s = cells[i0] >> 9, l = cells[i0] & 511, x = l & 7, y = (l >> 3) & 7, z = l >> 6, o = P.ss[s] * B3 + l; const int* nb = P.nb + 27 * s;
  float f[Q]; loadOut<!ODD>(nb, s, l, f); const float r = macro(f).r; float m = P.m[o];
  bool noF = true, noG = true; forN<26>([&](auto K) { constexpr int i = K + 1; const u8 t = typeAt(at(nb, s, x + cx(i), y + cy(i), z + cz(i))); noF = noF && t != F; noG = noG && t != G; });
  const float gx = 8 * P.pos[4 * s] + x - P.ax, gy = 8 * P.pos[4 * s + 1] + y - P.ay, gz = 8 * P.pos[4 * s + 2] + z;
  if (gz > P.ztop || (gz < P.zsink && gx * gx + gy * gy > (P.Rw + 3) * (P.Rw + 3))) { P.m[o] = 0; P.phi[o] = 0; P.t[s * B3 + l] = IG; return; }
  const float v = fminf(fmaxf(m / r, 0.f), 1.f); P.phi[o] = (u16)(v * 65535 + .5f);
  if (m > (1 + P.eps) * r || (noG && v > .5f)) { P.t[s * B3 + l] = IF; P.m[o] = m - r; }
  else if (m < -P.eps * r || (noF && v < .5f)) P.t[s * B3 + l] = IG;
}
__global__ void kFilled(const int* cells, int n) {                  // a cell that became fluid needs interface cells around it
  const int i0 = blockIdx.x * blockDim.x + threadIdx.x; if (i0 >= n) return;
  const int s = cells[i0] >> 9, l = cells[i0] & 511, x = l & 7, y = (l >> 3) & 7, z = l >> 6; if (P.t[s * B3 + l] != IF) return;
  forN<26>([&](auto K) { constexpr int i = K + 1; const Cell c = at(P.nb + 27 * s, s, x + cx(i), y + cy(i), z + cz(i)); if (!c.s) return;
    u8& t = P.t[c.s * B3 + c.l]; if (t == IG) t = I; else if (t == G) t = GI; });
}
__global__ void kDried(const int* cells, int n) {                   // a cell that became gas: fluid next to it becomes interface
  const int i0 = blockIdx.x * blockDim.x + threadIdx.x; if (i0 >= n) return;
  const int s = cells[i0] >> 9, l = cells[i0] & 511, x = l & 7, y = (l >> 3) & 7, z = l >> 6; if (P.t[s * B3 + l] != IG) return;
  forN<26>([&](auto K) { constexpr int i = K + 1; const Cell c = at(P.nb + 27 * s, s, x + cx(i), y + cy(i), z + cz(i)); u8& t = P.t[c.s * B3 + c.l]; if (t == F) t = FI; });
}
template<int ODD> __global__ void kNew(const int* bricks) {         // new interface cells start with the mean state of their wet neighbours
  const int s = bricks[blockIdx.x], l = threadIdx.x; if (P.t[s * B3 + l] != GI) return;
  const int x = l & 7, y = (l >> 3) & 7, z = l >> 6; const int* nb = P.nb + 27 * s; float r = 0, u = 0, v = 0, w = 0, n = 0;
  for (int i = 1; i < Q; i++) { const Cell c = at(nb, s, x + cx(i), y + cy(i), z + cz(i)); const u8 t = typeAt(c); if (t != F && t != I && t != IF && t != FI) continue;
    float f[Q]; loadOut<!ODD>(P.nb + 27 * c.s, c.s, c.l, f); const Mac m = macro(f); r += m.r; u += m.x / m.r; v += m.y / m.r; w += m.z / m.r; n += 1; }
  n = 1 / fmaxf(n, 1.f); float f[Q]; equilibrium(r > 0 ? r * n : 1.f, u * n, v * n, w * n, f); store<ODD>(nb, s, l, f);
}
template<int ODD> __global__ void kFinish(const int* bricks, int* cells, int* count) {   // settle types, hand on excess mass, list the interface cells
  const int s = bricks[blockIdx.x], l = threadIdx.x, x = l & 7, y = (l >> 3) & 7, z = l >> 6, o = P.ss[s] * B3 + l; const int* nb = P.nb + 27 * s;
  u8& ty = P.t[s * B3 + l]; const u8 t = ty; float ex = 0;
  if (t == IF || t == IG) {
    int n = 0; forN<26>([&](auto K) { constexpr int i = K + 1; const u8 q = typeAt(at(nb, s, x + cx(i), y + cy(i), z + cz(i))); n += q == I || q == GI || q == FI; });
    if (n) ex = P.m[o] / n; else atomicAdd(P.lost, P.m[o]);
    P.m[o] = 0; ty = t == IF ? F : G;
  } else if (t == GI) { P.m[o] = 0; P.phi[o] = 0; ty = I; }
  else if (t == FI) { float f[Q]; loadOut<!ODD>(nb, s, l, f); P.m[o] = macro(f).r; P.phi[o] = 65535; ty = I; }
  if (ex != 0 || __half2float(P.ex[o]) != 0) P.ex[o] = __float2half(ex);
  const bool is = t == I || t == GI || t == FI; const u32 mask = __ballot_sync(0xffffffffu, is); if (!mask) return;
  int base = 0; const int lane = threadIdx.x & 31, first = __ffs(mask) - 1;
  if (lane == first) base = atomicAdd(count, __popc(mask));
  base = __shfl_sync(0xffffffffu, base, first);
  if (is) cells[base + __popc(mask & ((1u << lane) - 1))] = s * B3 + l;
}
__global__ void kScan(const int* bricks, u32* out) {                // which neighbours does a brick need? bits 0-26 by direction, 27 interface, 28 fluid, 29 gas
  __shared__ u32 acc[16]; const int s = bricks[blockIdx.x], l = threadIdx.x, x = l & 7, y = (l >> 3) & 7, z = l >> 6; const u8 t = P.t[s * B3 + l];
  u32 m = t == F ? 1u << 28 : t == G ? 1u << 29 : 0;
  if (t == I) { m = 1u << 27; const int a = x < MARGIN ? 0 : x >= 8 - MARGIN ? 2 : 1, b = y < MARGIN ? 0 : y >= 8 - MARGIN ? 2 : 1, c = z < MARGIN ? 0 : z >= 8 - MARGIN ? 2 : 1;
    for (int k = 0; k < 8; k++) m |= 1u << ((k & 1 ? a : 1) + 3 * (k & 2 ? b : 1) + 9 * (k & 4 ? c : 1)); }
  for (int k = 16; k; k >>= 1) m |= __shfl_xor_sync(0xffffffffu, m, k);
  if ((l & 31) == 0) acc[l >> 5] = m;
  __syncthreads();
  if (l == 0) { for (int k = 1; k < 16; k++) m |= acc[k]; out[blockIdx.x] = m; }
}

// ---------------------------------------------------------------------------------------------------- start, bricks, output
struct Mode { float kx, ky, kz, ph, ax, ay, az; };
struct Start { float H, R, cx, cy, cz, U, amp, D, near_; int modes; const Mode* mode; float tx, ty, tz; };   // film level, drop, impact speed, disturbance around the point of contact; tx..tz: uniform motion (tests)
DEV bool solidAt(float x, float y, float z) { const float r = sqrtf((x - P.ax) * (x - P.ax) + (y - P.ay) * (y - P.ay)); return z < .5f || (P.Rw > 0 && r > P.Rw && r < P.Rw + 3 && z < P.zw); }
__global__ void kClear(const int* bricks, int n) {                  // new bricks: gas or wall, populations at rest
  const int s = bricks[blockIdx.x], l = threadIdx.x; if ((int)blockIdx.x >= n) return;
  P.t[s * B3 + l] = solidAt(8 * P.pos[4 * s] + (l & 7), 8 * P.pos[4 * s + 1] + ((l >> 3) & 7), 8 * P.pos[4 * s + 2] + (l >> 6)) ? S : G;
  for (int i = 0; i < Q; i++) *pop(s, i, l) = __float2half(0.f);
}
__global__ void kClearSurface(const int* slots) { const int o = slots[blockIdx.x] * B3 + threadIdx.x; P.m[o] = 0; P.phi[o] = 0; P.ex[o] = __float2half(0.f); P.kap[o] = P.res[o] = P.d[o] = P.d2[o] = __float2half(0.f); P.n[o] = P.n2[o] = packN(make_float3(0, 0, 1)); }
__global__ void kRows(const int* rows, int n) { const int i = blockIdx.x * blockDim.x + threadIdx.x; if (i >= n) return; const int* r = rows + 33 * i; for (int k = 0; k < 27; k++) P.nb[27 * r[0] + k] = r[1 + k]; P.ss[r[0]] = r[28]; for (int k = 0; k < 4; k++) P.pos[4 * r[0] + k] = r[29 + k]; }
__global__ void kStart(const int* bricks, Start a) {                // fill levels and populations of film and drop
  const int s = bricks[blockIdx.x], l = threadIdx.x, o = P.ss[s] * B3 + l; if (P.t[s * B3 + l] == S) return;
  const float x = 8 * P.pos[4 * s] + (l & 7), y = 8 * P.pos[4 * s + 1] + ((l >> 3) & 7), z = 8 * P.pos[4 * s + 2] + (l >> 6);
  const float dx = x - a.cx, dy = y - a.cy, dz = z - a.cz, rr = sqrtf(dx * dx + dy * dy + dz * dz), sd = a.R > 0 ? rr - a.R : 1e9f;
  const float rw = sqrtf((x - P.ax) * (x - P.ax) + (y - P.ay) * (y - P.ay)); const bool film = P.Rw <= 0 || rw <= P.Rw; const float fd = film ? z - a.H : 1e9f;
  const bool drop = sd < fd; const float3 n = drop ? unit(make_float3(dx, dy, dz + 1e-6f)) : make_float3(0, 0, 1);
  const float A = fabsf(n.x), B = fabsf(n.y), C = fabsf(n.z), L = A + B + C, al = .5f - (drop ? sd : fd) / L;
  const float V = al <= 0 ? 0 : al >= 1 ? 1 : volumeBelow(al, A / L, B / L, C / L);
  if (V < 1e-4f) { P.t[s * B3 + l] = G; return; }
  const u8 t = V > 1 - 1e-4f ? F : I; P.t[s * B3 + l] = t;
  float u = a.tx, v = a.ty, w = a.tz + (drop ? -a.U : 0); const float qx = (x - a.cx) / a.D, qy = (y - a.cy) / a.D, qz = (z - a.H) / a.D, am = a.amp * a.U * expf(-(qx * qx + qy * qy + qz * qz) / (a.near_ * a.near_));
  for (int k = 0; k < a.modes; k++) { const Mode& q = a.mode[k]; const float c = am * sinf(q.kx * qx + q.ky * qy + q.kz * qz + q.ph); u += q.ax * c; v += q.ay * c; w += q.az * c; }
  const float r = 1 + (drop ? 6 * P.sig / a.R : -3 * P.gz * fmaxf(a.H - z, 0.f)); float f[Q]; equilibrium(r, u, v, w, f); store<1>(P.nb + 27 * s, s, l, f);
  P.m[o] = V * r; P.phi[o] = (u16)(V * 65535 + .5f);
}
constexpr int SUM = 13, NEAR = 512;                                  // sums over the fine cells in a coarse one: volume of full cells, mass, weight, and weighted density, velocity, second moments off equilibrium
struct Regrid { float q, ax, ay; };                                  // coarse cells per fine cell; where the axis lies on the coarse grid. The bottom wall is at .5 on both
DEV float3 lowCorner(const Regrid& g, float x, float y, float z) { return make_float3((x - .5f - P.ax) * g.q + g.ax + .5f, (y - .5f - P.ay) * g.q + g.ay + .5f, (z - 1) * g.q + 1); }   // of a fine cell; coarse cell i covers [i, i + 1)
template<int ODD> __global__ void kReduce(const int* bricks, float* out, Regrid g) {   // a fine cell lies in one or two coarse ones per axis; a brick keeps sums for the 8x8x8 coarse cells from its low corner on
  const int s = bricks[blockIdx.x], l = threadIdx.x, x = l & 7, y = (l >> 3) & 7, z = l >> 6; const u8 t = P.t[s * B3 + l]; if (t != F && t != I) return;
  const float gx = 8 * P.pos[4 * s] + x - P.ax, gy = 8 * P.pos[4 * s + 1] + y - P.ay; if (gx * gx + gy * gy > (P.Rw - 2) * (P.Rw - 2) && 8 * P.pos[4 * s + 2] + z < P.zw) return;
  float f[Q]; loadOut<ODD>(P.nb + 27 * s, s, l, f); const Mac m = macro(f); const float ir = 1 / m.r, u = m.x * ir, v = m.y * ir, w = m.z * ir;
  float a[SUM] = { t == F ? 1.f : 0.f, t == F ? m.r : P.m[P.ss[s] * B3 + l], 0, m.r, u, v, w, 1.f / 3, 1.f / 3, 1.f / 3, 0, 0, 0 };
  forN<Q>([&](auto K) { constexpr int i = K; constexpr int A = cx(i), B = cy(i), C = cz(i); if constexpr (A != 0) a[7] += f[i]; if constexpr (B != 0) a[8] += f[i]; if constexpr (C != 0) a[9] += f[i];
    if constexpr (A * B != 0) a[10] += A * B * f[i]; if constexpr (A * C != 0) a[11] += A * C * f[i]; if constexpr (B * C != 0) a[12] += B * C * f[i]; });
  a[7] = a[7] * ir - u * u - 1.f / 3; a[8] = a[8] * ir - v * v - 1.f / 3; a[9] = a[9] * ir - w * w - 1.f / 3; a[10] = a[10] * ir - u * v; a[11] = a[11] * ir - u * w; a[12] = a[12] * ir - v * w;
  const float3 b = lowCorner(g, 8 * P.pos[4 * s], 8 * P.pos[4 * s + 1], 8 * P.pos[4 * s + 2]), c = lowCorner(g, 8 * P.pos[4 * s] + x, 8 * P.pos[4 * s + 1] + y, 8 * P.pos[4 * s + 2] + z); const float lo[3] = { c.x, c.y, c.z }, base[3] = { b.x, b.y, b.z }; int at[3]; float part[3][2];
  for (int k = 0; k < 3; k++) { const int i = (int)floorf(lo[k] + 1e-3f); at[k] = i - (int)floorf(base[k] + 1e-3f); const float over = (lo[k] + g.q - (i + 1)) / g.q; part[k][1] = over > 2e-3f ? over : 0; part[k][0] = 1 - part[k][1]; }
  for (int k = 0; k < 8; k++) { const float w3 = part[0][k & 1] * part[1][(k >> 1) & 1] * part[2][k >> 2] * g.q * g.q * g.q; if (w3 <= 0) continue; float* o = out + ((size_t)blockIdx.x * NEAR + at[0] + (k & 1) + 8 * (at[1] + ((k >> 1) & 1)) + 64 * (at[2] + (k >> 2))) * SUM;
    const float q = fmaxf(a[1], 1e-3f) * w3; atomicAdd(o, a[0] * w3); atomicAdd(o + 1, a[1] * w3); atomicAdd(o + 2, q); for (int j = 3; j < SUM; j++) atomicAdd(o + j, q * a[j]); }
}
__global__ void kImport(const int* bricks, const float* data, float rIn, float H, float stress) {   // start from those sums; the film beyond rIn is at rest
  const int s = bricks[blockIdx.x], l = threadIdx.x, o = P.ss[s] * B3 + l; if (P.t[s * B3 + l] == S) return;
  const float x = 8 * P.pos[4 * s] + (l & 7) - P.ax, y = 8 * P.pos[4 * s + 1] + ((l >> 3) & 7) - P.ay, z = 8 * P.pos[4 * s + 2] + (l >> 6), rr = sqrtf(x * x + y * y); float f[Q], V, r;
  if (rr > rIn && z < P.zw) { V = rr > P.Rw ? 0 : fminf(fmaxf(H + .5f - z, 0.f), 1.f); r = 1 - 3 * P.gz * fmaxf(H - z, 0.f); equilibrium(r, 0, 0, 0, f); }
  else { const float* a = data + ((size_t)blockIdx.x * B3 + l) * SUM; if (!(a[1] > 2e-4f)) return; const float q = 1 / a[2]; r = a[3] * q; V = a[0] > .995f ? 1.f : a[1] / r; const float k = r * stress * q;
    gauss(r, a[4] * q, a[5] * q, a[6] * q, r / 3 + k * a[7], r / 3 + k * a[8], r / 3 + k * a[9], k * a[10], k * a[11], k * a[12], f); }
  if (V < 1e-4f) return; P.t[s * B3 + l] = V > 1 - 1e-4f ? F : I; store<1>(P.nb + 27 * s, s, l, f); P.m[o] = V * r; P.phi[o] = (u16)(fminf(V, 1.f) * 65535 + .5f);
}
__global__ void kClose(const int* bricks) {                         // fluid that touches gas becomes a full interface cell
  const int s = bricks[blockIdx.x], l = threadIdx.x, x = l & 7, y = (l >> 3) & 7, z = l >> 6; if (P.t[s * B3 + l] != F) return;
  bool g = false; forN<26>([&](auto K) { constexpr int i = K + 1; g = g || typeAt(at(P.nb + 27 * s, s, x + cx(i), y + cy(i), z + cz(i))) == G; }); if (g) P.t[s * B3 + l] = FI;
}
__global__ void kOutput(const int* bricks, u16* out) { const int s = bricks[blockIdx.x], l = threadIdx.x; const u8 t = P.t[s * B3 + l]; out[blockIdx.x * B3 + l] = t == G ? 0 : t == I ? P.phi[P.ss[s] * B3 + l] : 65535; }
template<int ODD> __global__ void kMeasure(const int* bricks, double* sum) {   // mass, momentum z, max speed, volume
  __shared__ double acc[4]; const int s = bricks[blockIdx.x], l = threadIdx.x; if (l < 4) acc[l] = 0; __syncthreads();
  const u8 t = P.t[s * B3 + l]; if (t == F || t == I) { float f[Q]; loadOut<ODD>(P.nb + 27 * s, s, l, f); const Mac m = macro(f); const int o = P.ss[s] * B3 + l; const double q = t == I ? P.m[o] : m.r;
    atomicAdd(&acc[0], q); atomicAdd(&acc[1], q * m.z / m.r); atomicMax((u64*)&acc[2], (u64)(1e9 * sqrt((double)(m.x * m.x + m.y * m.y + m.z * m.z)) / m.r)); atomicAdd(&acc[3], t == I ? q / m.r : 1.0); }
  __syncthreads(); if (l < 4 && l != 2) atomicAdd(&sum[l], acc[l]); if (l == 2) atomicMax((u64*)&sum[2], *(u64*)&acc[2]);
}

template<class T> static T* grab(size_t n) { T* q; cudaError_t e; for (int k = 0; (e = cudaMalloc(&q, n * sizeof(T))) == cudaErrorMemoryAllocation && k < 1800; k++) usleep(1000000); CK(e); return q; }   // the card is shared: wait for room

struct Solver {
  int NX, NY, NZ, cap, scap; std::vector<int> grid; Params p{};       // brick grid: slot or 0
  struct Slot { int x, y, z, ss; int need; bool dirty; }; std::vector<Slot> slots; std::vector<int> nb, freeS, freeSS, act, surf, dirty, fresh, freshSS;
  std::vector<int> surfIdx, actIdx; int *dAct, *dSurf, *dCells, *dCount, *dRows, *dTmp; u32* dScan; std::vector<u32> scan; int nAct = 0, nSurf = 0, nCells = 0, tick = 0; u64 t = 0; int peakAct = 0, peakSurf = 0;

  std::vector<void*> owned; ~Solver() { for (void* q : owned) cudaFree(q); }
  template<class T> T* alloc(size_t n) { T* q = grab<T>(n); CK(cudaMemset(q, 0, n * sizeof(T))); owned.push_back(q); return q; }
  void init(int nx, int ny, int nz, int capacity, int surfaceCapacity) {
    NX = nx; NY = ny; NZ = nz; cap = capacity; scap = surfaceCapacity; grid.assign((size_t)nx * ny * nz, 0); slots.assign(cap, {0, 0, 0, 0, 0, false}); nb.assign((size_t)cap * 27, 0);
    for (int i = cap - 1; i > 0; i--) freeS.push_back(i); for (int i = scap - 1; i > 0; i--) freeSS.push_back(i);
    surfIdx.assign(cap, -1); actIdx.assign(cap, -1);
    p.f = alloc<__half>((size_t)cap * Q * B3); p.t = alloc<u8>((size_t)cap * B3); p.nb = alloc<int>((size_t)cap * 27); p.ss = alloc<int>(cap); p.pos = alloc<short>((size_t)cap * 4);
    const size_t n = (size_t)scap * B3; p.m = alloc<float>(n); p.phi = alloc<u16>(n); p.ex = alloc<__half>(n); p.d = alloc<__half>(n); p.d2 = alloc<__half>(n); p.kap = alloc<__half>(n); p.res = alloc<__half>(n); p.n = alloc<u32>(n); p.n2 = alloc<u32>(n);
    p.lost = alloc<float>(1); dAct = alloc<int>(cap); dSurf = alloc<int>(scap); dCells = alloc<int>((size_t)scap * 128); dCount = alloc<int>(1); dRows = alloc<int>((size_t)65536 * 33); dTmp = alloc<int>(cap); dScan = alloc<u32>(scap); scan.resize(scap);
  }
  int& at_(int x, int y, int z) { return grid[x + (size_t)NX * (y + (size_t)NY * z)]; }
  bool inside(int x, int y, int z) const { return x >= 0 && y >= 0 && z >= 0 && x < NX && y < NY && z < NZ; }
  void mark(int s) { if (!slots[s].dirty) { slots[s].dirty = true; dirty.push_back(s); } }
  void link(int s, int v) { const Slot& a = slots[s]; for (int k = 0; k < 27; k++) { const int x = a.x + k % 3 - 1, y = a.y + k / 3 % 3 - 1, z = a.z + k / 9 - 1; const int o = inside(x, y, z) ? at_(x, y, z) : 0; if (v) nb[27 * (size_t)s + k] = o; if (o) { nb[27 * (size_t)o + 26 - k] = v; mark(o); } } mark(s); }
  int addBrick(int x, int y, int z) {
    if (freeS.empty()) { fprintf(stderr, "out of bricks (%d)\n", cap); exit(2); }
    const int s = freeS.back(); freeS.pop_back(); slots[s] = {x, y, z, 0, tick, false}; at_(x, y, z) = s; link(s, s); fresh.push_back(s); actIdx[s] = act.size(); act.push_back(s); return s;
  }
  void addSurface(int s) { if (freeSS.empty()) { fprintf(stderr, "out of surface bricks (%d)\n", scap); exit(2); } const int q = freeSS.back(); freeSS.pop_back(); slots[s].ss = q; freshSS.push_back(q); surfIdx[s] = surf.size(); surf.push_back(s); mark(s); }
  void dropSurface(int s) { freeSS.push_back(slots[s].ss); slots[s].ss = 0; const int i = surfIdx[s]; surf[i] = surf.back(); surfIdx[surf[i]] = i; surf.pop_back(); surfIdx[s] = -1; mark(s); }
  void dropBrick(int s) { const Slot a = slots[s]; at_(a.x, a.y, a.z) = 0; link(s, 0); for (int k = 0; k < 27; k++) nb[27 * (size_t)s + k] = 0; freeS.push_back(s); const int i = actIdx[s]; act[i] = act.back(); actIdx[act[i]] = i; act.pop_back(); actIdx[s] = -1; }
  void upload() {                                                   // bring the card up to date with the lists above
    CK(cudaMemcpyToSymbol(P, &p, sizeof p));
    std::vector<int> rows; rows.reserve(dirty.size() * 33);
    for (int s : dirty) { slots[s].dirty = false; rows.push_back(s); for (int k = 0; k < 27; k++) rows.push_back(nb[27 * (size_t)s + k]); const Slot& a = slots[s]; rows.push_back(a.ss); rows.push_back(a.x); rows.push_back(a.y); rows.push_back(a.z); rows.push_back(0); }
    for (size_t o = 0; o < dirty.size(); o += 65536) { const int n = std::min<size_t>(65536, dirty.size() - o); CK(cudaMemcpy(dRows, rows.data() + o * 33, (size_t)n * 33 * 4, cudaMemcpyHostToDevice)); kRows<<<(n + 255) / 256, 256>>>(dRows, n); }
    if (!fresh.empty()) { CK(cudaMemcpy(dTmp, fresh.data(), fresh.size() * 4, cudaMemcpyHostToDevice)); kClear<<<(int)fresh.size(), B3>>>(dTmp, (int)fresh.size()); }
    if (!freshSS.empty()) { CK(cudaDeviceSynchronize()); CK(cudaMemcpy(dTmp, freshSS.data(), freshSS.size() * 4, cudaMemcpyHostToDevice)); kClearSurface<<<(int)freshSS.size(), B3>>>(dTmp); }
    nAct = act.size(); nSurf = surf.size(); peakAct = std::max(peakAct, nAct); peakSurf = std::max(peakSurf, nSurf);
    CK(cudaMemcpy(dAct, act.data(), nAct * 4, cudaMemcpyHostToDevice)); CK(cudaMemcpy(dSurf, surf.data(), nSurf * 4, cudaMemcpyHostToDevice)); CK(cudaDeviceSynchronize());
    dirty.clear(); fresh.clear(); freshSS.clear();
  }
  void manage(int patience) {                                       // allocate bricks the surface comes near to, free those it left
    kScan<<<nSurf, B3>>>(dSurf, dScan); CK(cudaMemcpy(scan.data(), dScan, nSurf * 4, cudaMemcpyDeviceToHost)); tick++;
    const int n = nSurf; const std::vector<int> old(surf.begin(), surf.begin() + n);
    for (int i = 0; i < n; i++) { const u32 m = scan[i]; if (!(m >> 27 & 1)) continue; const Slot a = slots[old[i]]; slots[old[i]].need = tick;
      for (int k = 0; k < 27; k++) if (m >> k & 1) { const int x = a.x + k % 3 - 1, y = a.y + k / 3 % 3 - 1, z = a.z + k / 9 - 1; if (!inside(x, y, z)) continue;
        int s = at_(x, y, z); if (!s) s = addBrick(x, y, z); if (!slots[s].ss) addSurface(s); slots[s].need = tick; } }
    for (int i = 0; i < n; i++) { const int s = old[i]; const u32 m = scan[i]; if (tick - slots[s].need < patience || (m >> 27 & 1)) continue;
      if (!(m >> 28 & 1)) { dropSurface(s); dropBrick(s); } else if (!(m >> 29 & 1)) dropSurface(s); }
    if (!dirty.empty()) upload();
  }
  template<int ODD> void step_() {
    const int nb_ = (nCells + 255) / 256;
    kPlanes<<<nb_, 256>>>(dCells, nCells); kFit<<<nb_, 256>>>(dCells, nCells); kExchange<ODD><<<nb_, 256>>>(dCells, nCells);
    kCollide<ODD><<<nAct, B3>>>(dAct);
    kDecide<ODD><<<nb_, 256>>>(dCells, nCells); kFilled<<<nb_, 256>>>(dCells, nCells); kDried<<<nb_, 256>>>(dCells, nCells); kNew<ODD><<<nSurf, B3>>>(dSurf);
    CK(cudaMemset(dCount, 0, 4)); kFinish<ODD><<<nSurf, B3>>>(dSurf, dCells, dCount); CK(cudaMemcpy(&nCells, dCount, 4, cudaMemcpyDeviceToHost));
    if (nCells > scap * 128) { fprintf(stderr, "too many interface cells\n"); exit(2); }
  }
  void step() { if (t & 1) step_<1>(); else step_<0>(); t++; manage(16); }
  void listCells() { CK(cudaMemset(dCount, 0, 4)); kFinish<1><<<nSurf, B3>>>(dSurf, dCells, dCount); CK(cudaMemcpy(&nCells, dCount, 4, cudaMemcpyDeviceToHost)); }
  void measure(double* out) { double* d = alloc<double>(4); if (t & 1) kMeasure<1><<<nAct, B3>>>(dAct, d); else kMeasure<0><<<nAct, B3>>>(dAct, d); CK(cudaMemcpy(out, d, 32, cudaMemcpyDeviceToHost)); CK(cudaFree(d)); owned.pop_back(); out[2] = *(u64*)&out[2] * 1e-9; }
  // the state on larger cells, brick by brick
  typedef std::array<int, 3> Key; typedef std::map<Key, std::vector<float>> Coarse;
  struct Mark { double from, q[4]; float om, R, D, H; u32 stage, bricks; };   // checkpoint: what the next stage needs besides the state
  static void save(const char* name, Mark m, const Coarse& c) { FILE* f = fopen(name, "wb"); if (!f) { perror(name); return; } m.bricks = c.size(); fwrite(&m, sizeof m, 1, f); for (auto& [k, v] : c) { fwrite(k.data(), 4, 3, f); fwrite(v.data(), 4, v.size(), f); } fclose(f); }
  static bool load(const char* name, Mark& m, Coarse& c) { FILE* f = fopen(name, "rb"); if (!f || fread(&m, sizeof m, 1, f) != 1) { perror(name); return false; } for (u32 i = 0; i < m.bricks; i++) { Key k; if (fread(k.data(), 4, 3, f) != 3) return false; auto& v = c[k]; v.resize((size_t)B3 * SUM); if (fread(v.data(), 4, v.size(), f) != v.size()) return false; } fclose(f); return true; }
  Coarse reduce(const Regrid& g) {
    Coarse c; const int N = 4096; float* d = grab<float>((size_t)N * NEAR * SUM); std::vector<float> h((size_t)N * NEAR * SUM); int* list = grab<int>(N);
    for (int o = 0; o < nAct; o += N) { const int n = std::min(N, nAct - o); CK(cudaMemset(d, 0, h.size() * 4)); CK(cudaMemcpy(list, act.data() + o, n * 4, cudaMemcpyHostToDevice)); if (t & 1) kReduce<1><<<n, B3>>>(list, d, g); else kReduce<0><<<n, B3>>>(list, d, g);
      CK(cudaMemcpy(h.data(), d, (size_t)n * NEAR * SUM * 4, cudaMemcpyDeviceToHost));
      for (int i = 0; i < n; i++) { const Slot& a = slots[act[o + i]]; std::vector<float>* to = nullptr; Key last = { -1, -1, -1 };
        const int X0 = (int)floorf((8 * a.x - .5f - p.ax) * g.q + g.ax + .5f + 1e-3f), Y0 = (int)floorf((8 * a.y - .5f - p.ay) * g.q + g.ay + .5f + 1e-3f), Z0 = (int)floorf((8 * a.z - 1) * g.q + 1 + 1e-3f);
        for (int k = 0; k < NEAR; k++) { const float* q = &h[((size_t)i * NEAR + k) * SUM]; if (q[2] == 0) continue;
          const int X = X0 + (k & 7), Y = Y0 + ((k >> 3) & 7), Z = Z0 + (k >> 6); const Key b = { X >> 3, Y >> 3, Z >> 3 }; if (!to || b != last) { to = &c[b]; last = b; if (to->empty()) to->assign((size_t)B3 * SUM, 0.f); }
          float* w = &(*to)[((X & 7) + 8 * (Y & 7) + 64 * (Z & 7)) * (size_t)SUM]; for (int j = 0; j < SUM; j++) w[j] += q[j]; } } }
    CK(cudaFree(d)); CK(cudaFree(list)); return c;
  }
  // one frame: "VOF2", then nSurface, nBulk, raw and packed size, floats {D, H, axis x, y, tstar, U}, then zstd{ short3 of surface bricks, short3 of bulk bricks, low bytes, high bytes }
  void write(const char* name, const float* head) {
    u16* d = grab<u16>((size_t)nSurf * B3); kOutput<<<nSurf, B3>>>(dSurf, d); std::vector<u16> v((size_t)nSurf * B3); CK(cudaMemcpy(v.data(), d, v.size() * 2, cudaMemcpyDeviceToHost)); CK(cudaFree(d));
    std::vector<u8> raw; std::vector<short> ps, pb; for (int s : act) { auto& w = slots[s].ss ? ps : pb; if (slots[s].ss) continue; w.push_back(slots[s].x); w.push_back(slots[s].y); w.push_back(slots[s].z); }
    std::vector<int> keep; for (int i = 0; i < nSurf; i++) { bool mixed = false; const u16* q = &v[(size_t)i * B3]; for (int k = 1; k < B3 && !mixed; k++) mixed = q[k] != q[0]; const Slot& a = slots[surf[i]]; if (mixed || (q[0] != 0 && q[0] != 65535)) keep.push_back(i); else if (q[0]) { pb.push_back(a.x); pb.push_back(a.y); pb.push_back(a.z); } }
    std::sort(keep.begin(), keep.end(), [&](int a, int b) { const Slot &p = slots[surf[a]], &q = slots[surf[b]]; return std::make_tuple(p.z, p.y, p.x) < std::make_tuple(q.z, q.y, q.x); });
    for (int i : keep) { const Slot& a = slots[surf[i]]; ps.push_back(a.x); ps.push_back(a.y); ps.push_back(a.z); }
    const size_t n = keep.size() * B3; raw.resize(ps.size() * 2 + pb.size() * 2 + n * 2); memcpy(raw.data(), ps.data(), ps.size() * 2); memcpy(raw.data() + ps.size() * 2, pb.data(), pb.size() * 2);
    u8* o = raw.data() + ps.size() * 2 + pb.size() * 2; size_t j = 0; for (int i : keep) for (int k = 0; k < B3; k++, j++) { const u16 q = v[(size_t)i * B3 + k]; o[j] = q & 255; o[n + j] = q >> 8; }
    std::vector<u8> z(ZSTD_compressBound(raw.size())); const size_t c = ZSTD_compress(z.data(), z.size(), raw.data(), raw.size(), 3);
    FILE* f = fopen(name, "wb"); if (!f) { perror(name); exit(1); } const u32 h[5] = { 0x32464f56u, (u32)keep.size(), (u32)(pb.size() / 3), (u32)raw.size(), (u32)c }; fwrite(h, 4, 5, f); fwrite(head, 4, 6, f); fwrite(z.data(), 1, c, f); fclose(f);
  }
};

int main(int argc, char** argv) {
  std::map<std::string, std::string> arg; for (int i = 1; i + 1 < argc; i += 2) arg[argv[i]] = argv[i + 1];
  auto num = [&](const char* k, double d) { return arg.count(k) ? atof(arg[k].c_str()) : d; };
  const float D = num("-D", 96), We = num("-We", 500), Re = num("-Re", 1500), Fr = num("-Fr", 100), h = num("-h", .4), U = num("-U", .06), R = num("-R", 3.2);   // -R: radius of the pool
  const float top = num("-top", 6), side = num("-side", 1.5), gap = num("-gap", 3), noise = num("-noise", .02), tEnd = num("-end", 20), every = num("-every", 1);
  const std::string out = arg.count("-o") ? arg["-o"] : ".", test = arg.count("-test") ? arg["-test"] : ""; const char* list = arg.count("-times") ? arg["-times"].c_str() : nullptr;
  const float H = floorf(h * D) + .3f;                               // rest level (cell centres are at whole numbers; the bottom wall ends at .5)
  struct Stage { double from; float D, R, side, top, gb; }; std::vector<Stage> next; if (arg.count("-then")) { std::stringstream in(arg["-then"]); for (std::string w; std::getline(in, w, ',');) { Stage a{}; if (sscanf(w.c_str(), "%lf:%f:%f:%f:%f:%f", &a.from, &a.D, &a.R, &a.side, &a.top, &a.gb) != 6) { fprintf(stderr, "-then: %s?\n", w.c_str()); return 1; } next.push_back(a); } }
  auto setup = [&](Params& p, float D, float H, float R, int nx, int nz) { p.om = 1 / (3 * U * D / Re + .5f); p.gz = -U * U / (Fr * D); p.sig = U * U * D / We; p.kf = num("-kf", .05); p.eps = .002f; p.umax = .35f;
    p.ax = p.ay = 4 * nx - .5f; p.Rw = R * D; p.zw = H + .12f * D; p.zsink = H - 10; p.ztop = nz * 8 - 6; p.sponge = num("-sponge", .3) * D; };
  std::unique_ptr<Solver> run(new Solver); Solver* s = run.get(); int nx = ((int)ceilf(2 * ((R + side) * D + 8) / 8) + 1) & ~1; const int nz = (int)ceilf((H + top * D) / 8); Params& p = s->p; setup(p, D, H, R, nx, nz);
  Start a{}; a.H = H; a.R = .5f * D; a.cx = p.ax + .31f; a.cy = p.ay - .17f; a.cz = H + a.R + gap; a.U = U; a.amp = noise; a.D = D; a.near_ = num("-near", .7);
  if (!test.empty()) { p.Rw = 0; p.sponge = 0; p.gz = 0; p.zsink = -1; a.H = -10; a.U = 0; a.cz = nz * 4; if (test == "move") { a.tx = U * .7f; a.ty = U * .55f; a.tz = U * .457f; a.cx -= 1.5f * D * .7f; a.cy -= 1.5f * D * .55f; a.cz -= 1.5f * D * .457f; p.sig *= num("-tension", 1); } }
  std::vector<Mode> modes((int)num("-modes", 64)); { std::mt19937 g((u32)num("-seed", 1)); std::normal_distribution<float> N; std::uniform_real_distribution<float> V; const float l0 = num("-lmin", .12), l1 = num("-lmax", .5); float sum = 0;
    for (Mode& q : modes) { float d[3] = {N(g), N(g), N(g)}, b[3] = {N(g), N(g), N(g)}; const float l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), k = 6.2831853f / (l0 * powf(l1 / l0, V(g))); for (float& v : d) v /= l;
      q = { k * d[0], k * d[1], k * d[2], 6.2831853f * V(g), b[1] * d[2] - b[2] * d[1], b[2] * d[0] - b[0] * d[2], b[0] * d[1] - b[1] * d[0] }; sum += (q.ax * q.ax + q.ay * q.ay + q.az * q.az) / 6; }
    for (Mode& q : modes) { q.ax /= sqrtf(sum); q.ay /= sqrtf(sum); q.az /= sqrtf(sum); } }
  // -lock FILE: compute only while holding this lock, and let others have it for a moment every -slice seconds
  const int lock = arg.count("-lock") ? open(arg["-lock"].c_str(), O_RDWR | O_CREAT, 0666) : -1; const double slice = num("-slice", 240); typedef std::chrono::steady_clock Clock; auto since = [](Clock::time_point a) { return std::chrono::duration<double>(Clock::now() - a).count(); };
  double idle = 0; auto take = [&] { if (lock < 0) return Clock::now(); const auto a = Clock::now(); flock(lock, LOCK_EX); idle += since(a); return Clock::now(); };
  auto held = take(); Solver::Mark mark{}; Solver::Coarse c; const bool resumed = arg.count("-load"); if (resumed && !Solver::load(arg["-load"].c_str(), mark, c)) return 1;   // -save FILE: a checkpoint at every change of stage; -load FILE goes on from it
  const double gb = num("-gb", 7.0); const double share = num("-surface", .30);   // memory for the bricks; part of the bricks that may touch the surface
  if (!resumed) {
  const int cap = (int)(gb * 1e9 / (B3 * (Q * 2 + 1) + 140 + share * B3 * 25)); s->init(nx, nx, nz, cap, std::max(4096, (int)(cap * share)));
  for (int z = 0; z < nz; z++) for (int y = 0; y < nx; y++) for (int x = 0; x < nx; x++) {
    auto gapTo = [](float c, int b) { return fmaxf(0.f, fmaxf(8 * b - c, c - 8 * b - 7)); }; auto farTo = [](float c, int b) { return fmaxf(fabsf(8 * b - c), fabsf(8 * b + 7 - c)); };
    const float r = hypotf(gapTo(p.ax, x), gapTo(p.ay, y)), q = sqrtf(powf(gapTo(a.cx, x), 2) + powf(gapTo(a.cy, y), 2) + powf(gapTo(a.cz, z), 2));
    if ((test.empty() && r < p.Rw + 4 && 8 * z < H + 5) || q < a.R + 5) { const int b = s->addBrick(x, y, z); if (q < a.R + 5 || 8 * z + 8 > H - 5) s->addSurface(b); }
  }
  Mode* dm = s->alloc<Mode>(modes.size() + 1); CK(cudaMemcpy(dm, modes.data(), modes.size() * sizeof(Mode), cudaMemcpyHostToDevice)); a.mode = dm; a.modes = modes.size();
  s->upload(); kStart<<<s->nAct, B3>>>(s->dAct, a); kClose<<<s->nSurf, B3>>>(s->dSurf); s->listCells(); s->manage(1);
  CK(cudaDeviceSynchronize());
  printf("D %.0f We %.0f Re %.0f Fr %.0f h %.2f U %.3f | omega %.4f sigma %.3g g %.3g | bricks %d of %d, surface %d of %d, interface cells %d, grid %dx%dx%d\n", D, We, Re, Fr, h, U, p.om, p.sig, p.gz, s->nAct, cap, s->nSurf, s->scap, s->nCells, 8 * nx, 8 * nx, 8 * nz); fflush(stdout);
  }
  std::vector<double> times; if (list) { FILE* f = fopen(list, "r"); double v; while (f && fscanf(f, "%lf", &v) == 1) times.push_back(v); if (f) fclose(f); } else for (int i = 0; i * every <= tEnd + 1e-6; i++) times.push_back(i * every);
  const auto t0 = Clock::now(); u64 cells = 0; idle = 0;
  double from = 0; float Dn = D, Hn = H, Rn = R; size_t stage = 0;     // start time and sizes of the stage that runs
  if (resumed) { from = mark.from; Dn = mark.D; Hn = mark.H; Rn = mark.R; stage = mark.stage; }  bool first = resumed;
  auto full = [&] { return s->freeS.size() < (size_t)s->cap / 60 || s->freeSS.size() < (size_t)s->scap / 60; };
  auto advance = [&](double tstar) { const u64 goal = (u64)llround((tstar - from) * Dn / U); while (s->t < goal && !(stage < next.size() && full())) { s->step(); cells += (u64)s->nAct * B3; if (lock >= 0 && since(held) > slice) { CK(cudaDeviceSynchronize()); flock(lock, LOCK_UN); usleep(1500000); idle += 1.5; held = take(); } } };
  for (size_t i = 0; i < times.size(); i++) {
    while (stage < next.size()) {
      if (!first) advance(std::min(times[i], next[stage].from)); if (first) next[stage].from = from; else if (full()) next[stage].from = from + s->t * U / Dn; if (times[i] <= next[stage].from) break;
      const Stage S = next[stage]; const Regrid g0{ S.D / Dn, 0, 0 }; double q1[4]; const float Hc = (Hn - .5f) * g0.q + .5f; const int cn = ((int)ceilf(2 * ((S.R + S.side) * S.D + 8) / 8) + 1) & ~1, cz = (int)ceilf((Hc + S.top * S.D) / 8); const Regrid g{ g0.q, 4 * cn - .5f, 4 * cn - .5f };   // go on with larger cells in a wider pool, at the latest when the memory is used up
      if (!first) { printf("peak bricks %d surface %d\n", s->peakAct, s->peakSurf); s->measure(mark.q); mark.from = S.from; mark.om = s->p.om; mark.R = Rn; mark.D = Dn; mark.H = Hn; mark.stage = stage; c = s->reduce(g); if (arg.count("-save")) Solver::save((arg["-save"] + std::to_string(stage + 1) + ".bin").c_str(), mark, c); }
      first = false; stage++; const float om = mark.om; const double* q0 = mark.q; run.reset(new Solver); s = run.get(); setup(s->p, S.D, Hc, S.R, cn, cz); const float rIn = Rn * S.D - 4;
      auto gapTo = [](float c, int b) { return fmaxf(0.f, fmaxf(8 * b - c, c - 8 * b - 7)); }; auto farTo = [](float c, int b) { return fmaxf(fabsf(8 * b - c), fabsf(8 * b + 7 - c)); }; std::map<Solver::Key, bool> need; auto want = [&](int x, int y, int z, bool surface) { if (x >= 0 && y >= 0 && z >= 0 && x < cn && y < cn && z < cz) need[{ x, y, z }] |= surface; };
      for (int z = 0; z < cz; z++) for (int y = 0; y < cn; y++) for (int x = 0; x < cn; x++) if (hypotf(gapTo(s->p.ax, x), gapTo(s->p.ay, y)) < s->p.Rw + 4 && 8 * z < Hc + 2.5f && (z == 0 || hypotf(farTo(s->p.ax, x), farTo(s->p.ay, y)) > rIn - 2)) want(x, y, z, 8 * z + 7 > Hc - 2);   // the film at rest; further in, the bricks saved know better (a crown's floor is nearly dry)
      std::map<Solver::Key, char> plain; for (auto& [k, v] : c) { bool f = true; for (int l = 0; l < B3 && f; l++) f = v[(size_t)l * SUM] > .995f || (k[2] == 0 && l < 64); plain[k] = f; }
      for (auto& [k, v] : c) {                                       // bricks for the liquid, and those that an interface cell (partly filled, or full beside gas) comes near to
        want(k[0], k[1], k[2], false); bool deep = true; for (int n = 0; n < 27 && deep; n++) { const Solver::Key q = { k[0] + n % 3 - 1, k[1] + n / 3 % 3 - 1, k[2] + n / 9 - 1 }; if (q[2] < 0) continue; auto it = plain.find(q); deep = it != plain.end() && it->second; } if (deep) continue;
        const std::vector<float>* by[27]; for (int n = 0; n < 27; n++) { auto it = c.find({ k[0] + n % 3 - 1, k[1] + n / 3 % 3 - 1, k[2] + n / 9 - 1 }); by[n] = it == c.end() ? nullptr : &it->second; }
        auto still = [&](int X, int Y, int Z) { return Z < 1 || (Z < Hc - 1 && hypotf(X - g.ax, Y - g.ay) > rIn - 1); };   // floor, or the film at rest further out
        auto wet = [&](int x, int y, int z) { const int n = (x < 0 ? 0 : x > 7 ? 2 : 1) + 3 * (y < 0 ? 0 : y > 7 ? 2 : 1) + 9 * (z < 0 ? 0 : z > 7 ? 2 : 1); return still(8 * k[0] + x, 8 * k[1] + y, 8 * k[2] + z) || (by[n] && (*by[n])[((x & 7) + 8 * (y & 7) + 64 * (z & 7)) * (size_t)SUM + 1] > 2e-4f); };
        u32 near = 0; for (int l = 0; l < B3; l++) { const float* q = &v[(size_t)l * SUM]; const int x = l & 7, y = (l >> 3) & 7, z = l >> 6; if (!(q[1] > 2e-4f) || still(8 * k[0] + x, 8 * k[1] + y, 8 * k[2] + z)) continue;
          bool face = q[0] <= .995f; for (int n = 0; n < 27 && !face; n++) face = !wet(x + n % 3 - 1, y + n / 3 % 3 - 1, z + n / 9 - 1); if (!face) continue;
          for (int n = 0; n < 27; n++) { const int o[3] = { x, y, z }, d[3] = { n % 3 - 1, n / 3 % 3 - 1, n / 9 - 1 }; bool in = true; for (int j = 0; j < 3; j++) in = in && (d[j] == 0 || o[j] == (d[j] < 0 ? 0 : 7)); if (in) near |= 1u << n; } }
        for (int n = 0; n < 27; n++) if (near >> n & 1) want(k[0] + n % 3 - 1, k[1] + n / 3 % 3 - 1, k[2] + n / 9 - 1, true); }
      int most = 0; for (auto& [k, surface] : need) most += surface; const int scap = std::max(4096, (int)(1.35f * most)), cap = (int)((S.gb * 1e9 - scap * (B3 * 25.)) / (B3 * (Q * 2 + 1) + 140)); if ((int)need.size() > cap - cap / 40) { int in = 0; for (auto& [k, surface] : need) in += hypotf(gapTo(s->p.ax, k[0]), gapTo(s->p.ay, k[1])) < s->p.Rw + 4 && 8 * k[2] < Hc + 2.5f;
        fprintf(stderr, "stage %zu needs %zu bricks (%d in the pool), %d of them at the surface; %.2f GB hold %d\n", stage + 1, need.size(), in, most, S.gb, cap); return 4; }
      s->init(cn, cn, cz, cap, scap);   // room for more surface, the rest for bricks
      for (auto& [k, surface] : need) { const int b = s->addBrick(k[0], k[1], k[2]); if (surface) s->addSurface(b); }
      s->upload(); const std::vector<int> all = s->act; const int N = 8192; float* d = grab<float>((size_t)N * B3 * SUM); int* list = grab<int>(N); std::vector<float> v; const float tf = 1 / om, tc = 1 / s->p.om, stress = (1 - s->p.om) * tc / ((1 - om) * tf) / g.q;
      for (size_t o = 0; o < all.size(); o += N) { const int n = std::min<size_t>(N, all.size() - o); v.assign((size_t)n * B3 * SUM, 0.f); for (int j = 0; j < n; j++) { const auto& b = s->slots[all[o + j]]; auto it = c.find({ b.x, b.y, b.z }); if (it != c.end()) std::copy(it->second.begin(), it->second.end(), &v[(size_t)j * B3 * SUM]); }
        CK(cudaMemcpy(d, v.data(), v.size() * 4, cudaMemcpyHostToDevice)); CK(cudaMemcpy(list, all.data() + o, n * 4, cudaMemcpyHostToDevice)); kImport<<<n, B3>>>(list, d, rIn, Hc, stress); }
      CK(cudaFree(d)); CK(cudaFree(list)); kClose<<<s->nSurf, B3>>>(s->dSurf); s->listCells(); s->manage(1); s->measure(q1);
      printf("t* %.3f: on with D %.0f, pool radius %.1f D | bricks %d of %d, surface %d of %d | volume %.5f -> %.5f D3, momentum %.5f -> %.5f\n", S.from, S.D, S.R, s->nAct, cap, s->nSurf, s->scap, q0[3] / pow(Dn, 3), q1[3] / pow(S.D, 3), q0[1] / pow(Dn, 3) / U, q1[1] / pow(S.D, 3) / U); fflush(stdout);
      c.clear(); from = S.from; Dn = S.D; Hn = Hc; Rn = S.R;
    }
    if (first || times[i] < from) continue; advance(times[i]);
    double q[4]; s->measure(q); float lost; CK(cudaMemcpy(&lost, s->p.lost, 4, cudaMemcpyDeviceToHost)); const double sec = since(t0) - idle;
    const float head[6] = { Dn, Hn, s->p.ax, s->p.ay, (float)times[i], U }; char name[600]; snprintf(name, sizeof name, "%s/v_%04zu.vof", out.c_str(), i); if (out != "none") s->write(name, head);
    printf("%4zu t* %7.3f step %7llu bricks %6d surface %6d cells %7d | volume %.6f D3 mass %.6f lost %.1e pz %.4f umax %.2f U | %.0f s, %.2f G cells/s\n", i, times[i], s->t, s->nAct, s->nSurf, s->nCells, q[3] / Dn / Dn / Dn, q[0] / Dn / Dn / Dn, lost / Dn / Dn / Dn, q[1] / Dn / Dn / Dn / U, q[2] / U, sec, cells * 1e-9 / fmax(sec, 1e-3)); fflush(stdout);
    if (!(q[0] == q[0])) { fprintf(stderr, "not a number\n"); return 3; }
  }
  printf("peak bricks %d surface %d\n", s->peakAct, s->peakSurf);
}
