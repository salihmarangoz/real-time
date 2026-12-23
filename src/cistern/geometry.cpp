#include "geometry.h"
#include <thread>

namespace cis {
u32 packNormal(f3 n) {
  float s = std::abs(n.x) + std::abs(n.y) + std::abs(n.z); n = n / s; float x = n.x, y = n.y; if (n.z < 0) { x = (1 - std::abs(n.y)) * (n.x >= 0 ? 1 : -1); y = (1 - std::abs(n.x)) * (n.y >= 0 ? 1 : -1); }
  auto q = [](float v) { return u32(u16(int16_t(std::lround(std::max(-1.f, std::min(1.f, v)) * 32767)))); }; return q(x) | q(y) << 16;
}
static const float CELL[3] = {.015f, .05f, .2f}, LMCELL = .23f;
static const float DEPTH[4] = {.030f, .026f, .006f, .01f};      // relief in metres
struct S { f3 p, n, t; f2 uv; };                                // a point of a smooth base surface

static float height(const Heights& H, int m, f2 uv) {
  if (H.h[m].empty()) return .5f; const int N = 2048; float x = uv.x / H.tile[m], y = uv.y / H.tile[m]; x = (x - std::floor(x)) * N - .5f; y = (y - std::floor(y)) * N - .5f; int ix = int(std::floor(x)), iy = int(std::floor(y)); float fx = x - ix, fy = y - iy;
  auto g = [&](int a, int b) { return H.h[m][size_t(b & (N - 1)) * N + (a & (N - 1))] / 65535.f; }; return mix(mix(g(ix, iy), g(ix + 1, iy), fx), mix(g(ix, iy + 1), g(ix + 1, iy + 1), fx), fy);
}
// A patch over (s, t) in [0,1]^2 of roughly ls x lt metres: three levels of detail with real relief, and a chart in the light map
struct Shelf { int x = 0, y = 0, h = 0; };
template <class F> static void patch(Module& M, Shelf& sh, const Heights& H, int mat, float ls, float lt, float relief, F f, bool cull = false, float fine = 1, u32 flags = 0) {
  int w = std::max(2, int(std::lround(ls / LMCELL)) + 1), h = std::max(2, int(std::lround(lt / LMCELL)) + 1); w = std::min(w, M.lmW);
  if (sh.x + w > M.lmW) { sh.x = 0; sh.y += sh.h; sh.h = 0; } int cx = sh.x, cy = sh.y; sh.x += w; sh.h = std::max(sh.h, h); M.lmH = std::max(M.lmH, cy + h);
  if (M.lm.size() < size_t(M.lmW) * M.lmH) M.lm.resize(size_t(M.lmW) * M.lmH, {f3(), f3(0, 1, 0), ~0u});
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { S q = f(float(x) / (w - 1), float(y) / (h - 1)); M.lm[size_t(cy + y) * M.lmW + cx + x] = {q.p + q.n * .02f, q.n, u32(mat)}; }
  u32 hand = 0; { S a = f(.5f, .5f), b = f(.503f, .5f), c = f(.5f, .503f); f3 e1 = b.p - a.p, e2 = c.p - a.p; float u1 = b.uv.x - a.uv.x, v1 = b.uv.y - a.uv.y, u2 = c.uv.x - a.uv.x, v2 = c.uv.y - a.uv.y, det = u1 * v2 - u2 * v1; f3 B = (e2 * u1 - e1 * u2) * (det < 0 ? -1.f : 1.f); if (dot(cross(a.n, a.t), B) < 0) hand = 256; } hand |= flags;
  for (int l = 0; l < 3; l++) {
    float cell = CELL[l] * (l ? 1 : fine); int ns = std::max(1, int(ls / cell)), nt = std::max(1, int(lt / cell)); auto& L = M.lod[l]; u32 b = L.v.size(); L.v.resize(b + size_t(ns + 1) * (nt + 1)); std::vector<f3> nrm(size_t(ns + 1) * (nt + 1));
    for (int j = 0; j <= nt; j++) for (int i = 0; i <= ns; i++) {
      float s = float(i) / ns, t = float(j) / nt; S q = f(s, t); float d = l < 2 ? (height(H, mat, q.uv) - .62f) * DEPTH[mat] * relief : -.1f * DEPTH[mat] * relief;
      nrm[size_t(j) * (ns + 1) + i] = q.n; L.v[b + size_t(j) * (ns + 1) + i] = {q.p + q.n * d, packNormal(q.n), packNormal(q.t), q.uv, {cx + .5f + s * (w - 1), cy + .5f + t * (h - 1)}, u32(mat) | hand}; }
    // every cell is split along the diagonal whose ends face more alike: it follows an edge of the shape instead of cutting it into teeth
    for (int j = 0; j < nt; j++) for (int i = 0; i < ns; i++) { u32 o = j * (ns + 1) + i, a = b + o, w = ns + 1; const bool other = dot(nrm[o + 1], nrm[o + w]) > dot(nrm[o], nrm[o + w + 1]); u32 k[6] = {a, a + 1, a + w + 1, a, a + w + 1, a + w}; if (other) { k[2] = a + w; k[3] = a + 1; }
      if (cull) { f3 c = (L.v[a].p + L.v[a + w + 1].p) * .5f; if (c.x * c.x + c.z * c.z < WELLR * WELLR) continue; } L.i.insert(L.i.end(), k, k + 6); }
  }
}
// position function -> S, by finite differences; the normal is turned towards 'in'
template <class P> static S surf(P p, float s, float t, f3 in, f2 uv, bool tangentAlongS) {
  const float e = 1e-3f; float s0 = std::max(0.f, s - e), s1 = std::min(1.f, s + e), t0 = std::max(0.f, t - e), t1 = std::min(1.f, t + e); S q; q.p = p(s, t); f3 ds = p(s1, t) - p(s0, t), dt = p(s, t1) - p(s, t0);
  if (len(ds) < 1e-7f) ds = p(s1, std::min(1.f, t + .01f)) - p(s0, std::max(0.f, t - .01f)); q.n = norm(cross(ds, dt)); if (dot(q.n, in - q.p) < 0) q.n = -q.n; q.t = norm(tangentAlongS ? ds : dt); q.uv = uv; return q;
}

static void web(Module& M, const Heights& H, f2 off, bool well) {                 // groin vault: two barrels, slightly domed
  Shelf sh; const float A = HALF + .06f;
  for (int k = 0; k < 4; k++) {
    float c = k == 0 ? 1 : k == 2 ? -1 : 0, s_ = k == 1 ? 1 : k == 3 ? -1 : 0;
    auto P = [=](float s, float t) { float u = A * s, v = u * (t * 2 - 1), x = u / HALF, z = v / HALF, y = SPRING + std::sqrt(R1 * R1 - v * v) + .38f * std::max(0.f, 1 - x * x) * std::max(0.f, 1 - z * z) - .02f; return f3(u * c - v * s_, y, u * s_ + v * c); };
    patch(M, sh, H, BRICK, A, 2 * A, 1, [&](float s, float t) { float u = A * s, v = u * (t * 2 - 1); S q = surf(P, std::max(s, .002f), t, {0, 5, 0}, {u + off.x + k * .31f, R1 * std::asin(v / R1) + off.y + k * .47f}, true); q.p = P(s, t); return q; }, well);      // the normal from a hair beside the crown, the place from the crown itself
  }
  if (well) patch(M, sh, H, WALLBRICK, 2 * kPi * WELLR, WELLTOP - 10.55f, .7f, [&](float s, float t) { float a = s * 2 * kPi, y = mix(10.55f, WELLTOP, t); S q; q.p = {WELLR * std::cos(a), y, WELLR * std::sin(a)}; q.n = {-std::cos(a), 0, -std::sin(a)}; q.t = {-std::sin(a), 0, std::cos(a)}; q.uv = {a * WELLR, y}; return q; });
}
static void rib(Module& M, const Heights& H, f2 off) {                            // brick arch along x, span between two columns
  Shelf sh; const float arc = kPi * R0;
  patch(M, sh, H, WALLBRICK, 2 * RIBW, arc, 1, [&](float s, float t) { float a = t * kPi, z = mix(-RIBW, RIBW, s); float e = .02f * sat((std::abs(z) - RIBW + .03f) / .03f), r = R0 + e; S q; q.p = {-std::cos(a) * r, SPRING + std::sin(a) * r, z}; q.n = {std::cos(a), -std::sin(a), 0}; q.t = {0, 0, 1}; q.uv = {z + off.x, a * R0 + off.y}; return q; });
  for (int k = -1; k <= 1; k += 2) patch(M, sh, H, WALLBRICK, R1 - R0 + .02f, arc, .8f, [&](float s, float t) { float a = t * kPi, r = mix(R0 + .015f, R1 + .03f, s); S q; q.p = {-std::cos(a) * r, SPRING + std::sin(a) * r, k * RIBW}; q.n = {0, 0, float(k)}; q.t = {-std::cos(a), std::sin(a), 0}; q.uv = {r + off.x + 1.7f * k, a * R0 + off.y + .9f}; return q; });
}

// ---- columns: one loft from the floor to the arches, the section goes from a circle to a square
struct Ring { float y, r, e; };                                                  // e: superellipse exponent, 2 is a circle
static float superR(float a, float r, float e) { return r / std::pow(std::pow(std::abs(std::cos(a)), e) + std::pow(std::abs(std::sin(a)), e), 1 / e); }
// The Column of Tears: peacock's eyes in the shape of drops, each on its stem, slanted barbs between them. a: angle, y: height; metres of relief. The same formula stands in carve.glsl, which shades it
static float tears(float a, float y) {
  const int N = 10; const float PY = .34f, W = 2 * kPi * .455f / N, R = .062f, TIP = .165f; float h = 0, near = 1; int j0 = int(std::floor(y / PY));
  auto drop = [&](float x, float v) { x = std::abs(x); float r2 = .003f, b = (R - r2) / TIP, c = std::sqrt(1 - b * b), k = -b * x + c * v; return k < 0 ? std::hypot(x, v) - R : k > c * TIP ? std::hypot(x, v - TIP) - r2 : c * x + b * v - R; };
  for (int j = j0 - 2; j <= j0 + 1; j++) { float fx = a / (2 * kPi) * N + (j & 1 ? .5f : 0); fx -= std::floor(fx + .5f); float x = fx * W, v = y - j * PY, d = drop(x, v); near = std::min(near, d);
    float e = .013f * std::exp(-d * d / (.010f * .010f)) + .015f * smooth(.018f, .042f, -d) - .012f * smooth(.017f, .007f, std::hypot(x, v)), st = v > TIP && v < 2 * PY - R ? .009f * std::exp(-x * x / (.008f * .008f)) * smooth(0, .03f, v - TIP + .02f) : 0; if (d > .03f) e = 0; h = std::max(h, std::max(e, st)); if (d < -.018f) h = e; }
  float g = a / (2 * kPi) * 2 * N; g -= std::floor(g + .5f); float x = std::abs(g) * W * .5f; return (h + .0042f * std::cos(2 * kPi * (y - x * 1.15f) / .036f) * smooth(.012f, .026f, near) * smooth(.008f, .018f, x)) * smooth(.14f, .30f, y) * smooth(6.38f, 6.2f, y);
}
static void column(Module& M, const Heights& H, int kind, f2 off) {
  Shelf sh; std::vector<Ring> pr; auto add = [&](float y, float r, float e = 2) { pr.push_back({y, r, e}); };
  auto torus = [&](float y0, float y1, float r, float out, float e = 2) { for (int i = 0; i <= 10; i++) { float a = i * kPi / 10; add(mix(y0, y1, .5f - .5f * std::cos(a)), r + out * std::sin(a), e); } };
  add(FLOOR, .62f, 12); add(-.32f, .62f, 12); add(-.31f, .60f, 12); torus(-.30f, -.16f, .50f, .10f); add(-.12f, .49f); torus(-.10f, -.02f, .48f, .055f); add(0.f, .475f);
  for (int i = 0; i <= 30; i++) { float u = i / 30.f; add(mix(.03f, 6.42f, u), .465f - .055f * u * u - .01f * std::exp(-u * 30)); }
  add(6.44f, .415f); torus(6.45f, 6.53f, .415f, .035f); add(6.55f, .41f);
  if (kind == 0) { for (int i = 0; i <= 20; i++) { float u = i / 20.f; add(6.57f + .82f * u, .41f + .035f * u + .15f * std::pow(u, 4.f), 2 + 1.5f * u * u); } add(7.41f, .60f, 5); add(7.42f, .655f, 7); add(7.50f, .67f, 8); add(7.51f, .69f, 9); add(7.57f, .69f, 9); add(7.58f, .60f, 9); }   // bell for the leaves
  if (kind == 1) { add(6.75f, .41f); torus(6.78f, 6.85f, .412f, .025f); for (int i = 0; i <= 14; i++) { float a = i * kPi / 28; add(6.88f + .26f * std::sin(a), .42f + .2f * (1 - std::cos(a)), 2 + 2 * i / 14.f); } add(7.16f, .63f, 8); add(7.17f, .66f, 12); add(7.42f, .66f, 12); add(7.43f, .60f, 12); }                  // plain
  if (kind == 2) { for (int i = 0; i <= 26; i++) { float u = i / 26.f; add(6.58f + .84f * u, .42f + .21f * std::sin(u * kPi / 2) * u, 2 + 7 * u * u); } add(7.43f, .655f, 10); add(7.52f, .655f, 10); add(7.53f, .60f, 10); }               // basket
  add(pr.back().y + .01f, .50f, 12); for (int i = 0; i <= 8; i++) { float u = i / 8.f; add(mix(pr.back().y, SPRING - .02f, i ? 1.f / (9 - i) : .01f), .50f + .055f * u * u, 14); } add(SPRING + .35f, .47f, 16);
  std::vector<float> L(pr.size(), 0); for (size_t i = 1; i < pr.size(); i++) L[i] = L[i - 1] + std::hypot(pr[i].y - pr[i - 1].y, pr[i].r - pr[i - 1].r); float T = L.back();
  auto at = [&](float t) { float l = t * T; size_t i = std::min<size_t>(std::max<size_t>(std::upper_bound(L.begin(), L.end(), l) - L.begin(), 1), pr.size() - 1); float f = L[i] > L[i - 1] ? sat((l - L[i - 1]) / (L[i] - L[i - 1])) : 0; Ring a = pr[i - 1], b = pr[i]; return Ring{mix(a.y, b.y, f), mix(a.r, b.r, f), mix(a.e, b.e, f)}; };
  auto P = [&](float s, float t) {
    float a = s * 2 * kPi; Ring q = at(sat(t)); float r = superR(a, q.r, q.e);
    if (kind == 2 && q.y > 6.62f && q.y < 7.4f) { float u = (q.y - 6.62f) / .78f, w = std::sin(u * kPi), g = std::cos(a * 12 + u * 9) * std::cos(a * 12 - u * 9); r -= .022f * w * smooth(.05f, .35f, g); }        // drilled lattice
    if (kind == 3 && q.y > .1f && q.y < 6.4f) r += tears(a, q.y);
    return f3(r * std::cos(a), q.y, r * std::sin(a)); };
  patch(M, sh, H, STONE, 3.f, T, 1, [&](float s, float t) { f3 p = P(s, t); return surf(P, s, t, p * 2.f + f3(0, 0, 0) - f3(0, p.y, 0), {s * 3.f + off.x, t * T + off.y}, true); }, false, kind == 3 ? .38f : 1, kind == 3 ? 512 : 0);
  patch(M, sh, H, STONE, .94f, .94f, .3f, [&](float s, float t) { S q; q.p = {(s - .5f) * .94f, SPRING + .35f, (t - .5f) * .94f}; q.n = {0, 1, 0}; q.t = {1, 0, 0}; q.uv = {q.p.x + off.y, q.p.z + off.x}; return q; });   // top, only seen through transparent vaults
  if (kind == 0) {                                                               // acanthus: two rows of eight leaves, four corner scrolls
    auto leaf = [&](float az, float y0, float hgt, float wid, float curl, float rIn) {
      auto Q = [=](float s, float t) { float x = s * 2 - 1, u = t, lobes = 1 + .16f * std::sin(u * 26.f) * smooth(0, .2f, u), w = wid * lobes * (.55f + .75f * std::sin(std::min(1.f, u * 1.05f) * kPi * .72f)) * std::sqrt(std::max(.02f, 1 - std::pow(u, 5.f)));
        float bend = std::max(0.f, u - .58f) / .42f, an = bend * bend * 2.7f, out = rIn + .012f + .03f * u + curl * std::sin(std::min(an, kPi * .5f)) + (an > kPi * .5f ? curl * .45f * (std::sin(an) - 1) : 0), y = y0 + hgt * std::min(u, .58f + .42f * std::sin(std::min(an, kPi)) / 2.2f + (u - .58f) * .35f) - (an > kPi * .5f ? curl * .8f * (1 - std::sin(an)) : 0);
        float rel = .017f * std::cos(x * 9.4f) * (1 - x * x) - .05f * x * x * (1 - .5f * u) + .012f * std::exp(-x * x * 60); out += rel; float a = az + x * w / std::max(.2f, out); return f3(out * std::cos(a), y, out * std::sin(a)); };
      patch(M, sh, H, STONE, wid * 2.4f, hgt * 1.35f, .25f, [&](float s, float t) { f3 p = Q(s, t); return surf(Q, s, t, {p.x * 3, p.y + .2f, p.z * 3}, {az * .5f + s * wid * 2, y0 + t * hgt}, true); }); };
    for (int i = 0; i < 8; i++) leaf((i + .5f) * kPi / 4, 6.57f, .40f, .155f, .085f, .41f);
    for (int i = 0; i < 8; i++) leaf(i * kPi / 4, 6.60f, .66f, .150f, .10f, .418f);
    for (int i = 0; i < 4; i++) { float az = (i + .5f) * kPi / 2;                // scrolls under the corners of the abacus
      auto Q = [=](float s, float t) { float a = t * 9.5f, rr = .085f * std::exp(-a * .16f), x = (s * 2 - 1) * .038f * (1 + .15f * std::cos(a)), cx = .70f, cy = 7.31f; float o = cx + rr * std::cos(a + 1.2f), y = cy + rr * std::sin(a + 1.2f); return f3(o * std::cos(az) - x * std::sin(az), y, o * std::sin(az) + x * std::cos(az)); };
      patch(M, sh, H, STONE, .1f, .5f, .1f, [&](float s, float t) { f3 p = Q(s, t); float a = t * 9.5f + 1.2f; return surf(Q, s, t, p + f3(std::cos(a) * std::cos(az), std::sin(a), std::cos(a) * std::sin(az)), {s * .1f, t * .5f}, true); }); }
  }
}
static void wall(Module& M, const Heights& H, f2 off) {                            // faces +z, origin at its foot line
  Shelf sh; patch(M, sh, H, WALLBRICK, PITCH, 11.4f, 1, [&](float s, float t) { S q; q.p = {(s - .5f) * PITCH, FLOOR + t * 11.4f, 0}; q.n = {0, 0, 1}; q.t = {1, 0, 0}; q.uv = {q.p.x + off.x, q.p.y + off.y}; return q; }); }
static void ground(Module& M, const Heights& H) { Shelf sh; patch(M, sh, H, FLOORMAT, PITCH, PITCH, 1, [&](float s, float t) { S q; q.p = {(s - .5f) * PITCH, FLOOR, (t - .5f) * PITCH}; q.n = {0, 1, 0}; q.t = {1, 0, 0}; q.uv = {q.p.x, q.p.z}; return q; }); }

void build(Scene& sc, const Heights& H) {
  enum { WEB = 0, WELL = 3, RIB = 4, COL = 7, WALL = 13, GROUND = 15, COUNT = 16 }; sc.mod.assign(COUNT, {}); for (int i = 0; i < COUNT; i++) sc.mod[i].lmW = i < RIB ? 40 : i < COL ? 12 : i < WALL ? 16 : 23;
  const int kinds[6] = {0, 0, 1, 1, 2, 3}; std::vector<std::thread> th; auto go = [&](auto f) { th.emplace_back(f); };
  for (int i = 0; i < 3; i++) { go([&, i] { web(sc.mod[WEB + i], H, {i * .733f, i * .391f}, false); }); go([&, i] { rib(sc.mod[RIB + i], H, {i * .611f, i * .877f}); }); }
  go([&] { web(sc.mod[WELL], H, {.2f, .1f}, true); }); for (int i = 0; i < 6; i++) go([&, i] { column(sc.mod[COL + i], H, kinds[i], {i * .37f, i * .59f}); });
  for (int i = 0; i < 2; i++) go([&, i] { wall(sc.mod[WALL + i], H, {i * .77f, i * 1.13f}); }); go([&] { ground(sc.mod[GROUND], H); }); for (auto& t : th) t.join();
  u32 s = 11; auto pick = [&](int n) { return int(hash1(s++) * n) % n; }; auto put = [&](int m, float yaw, f3 p) { sc.inst.push_back({m, yaw, p}); };
  float X = NX * .5f * PITCH + PITCH * .5f, Z = NZ * .5f * PITCH + PITCH * .5f;     // walls stand one bay beyond the last columns
  for (int j = 0; j <= NZ; j++) for (int i = 0; i <= NX; i++) { float x = (i - NX / 2) * PITCH, z = (j - NZ / 2) * PITCH; bool c = i == NX / 2 && j == NZ / 2; put(c ? WELL : WEB + pick(3), c ? 0 : pick(4), {x, 0, z}); put(GROUND, 0, {x, 0, z}); }
  for (int j = 0; j <= NZ + 1; j++) for (int i = 0; i <= NX; i++) put(RIB + pick(3), pick(2) * 2, {(i - NX / 2) * PITCH, 0, (j - NZ / 2 - .5f) * PITCH});
  for (int j = 0; j <= NZ; j++) for (int i = 0; i <= NX + 1; i++) put(RIB + pick(3), 1 + pick(2) * 2, {(i - NX / 2 - .5f) * PITCH, 0, (j - NZ / 2) * PITCH});
  for (int j = 0; j < NZ; j++) for (int i = 0; i < NX; i++) { int k = pick(100); if (i == NX / 2 + 1 && j == NZ / 2) k = 99; put(COL + (k < 20 ? 0 : k < 38 ? 1 : k < 62 ? 2 : k < 84 ? 3 : k < 98 ? 4 : 5), pick(4), {(i - NX / 2 + .5f) * PITCH, 0, (j - NZ / 2 + .5f) * PITCH}); }
  for (int i = 0; i <= NX; i++) { float x = (i - NX / 2) * PITCH; put(WALL + pick(2), 0, {x, 0, -Z}); put(WALL + pick(2), 2, {x, 0, Z}); }
  for (int j = 0; j <= NZ; j++) { float z = (j - NZ / 2) * PITCH; put(WALL + pick(2), 3, {-X, 0, z}); put(WALL + pick(2), 1, {X, 0, z}); }
  // columns let half into the walls carry the last arches
  for (int i = 0; i <= NX + 1; i++) for (int k = -1; k <= 1; k += 2) put(COL + pick(4), pick(4), {(i - NX / 2 - .5f) * PITCH, 0, k * Z}); for (int j = 1; j <= NZ; j++) for (int k = -1; k <= 1; k += 2) put(COL + pick(4), pick(4), {k * X, 0, (j - NZ / 2 - .5f) * PITCH});
}
}  // namespace cis
