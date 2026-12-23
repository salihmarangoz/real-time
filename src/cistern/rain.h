// Rain through the well: where every drop is at a moment, and which drops touch which screen tile (shaders/cistern/rain.glsl).
#pragma once
#include "hall.h"
#include <algorithm>

struct Rain {
  static const int MAXI = 400000; static int tile(int h) { return 32 * ((h + 1079) / 1080); }      // side of a tile in pixels: a larger picture has no more of them than one of 1080 lines, or their lists would not fit
  struct Seed { f3 p; float r, v, v0, ph; int kind; };                                       // kind 0: rain from the sky, 1: drips from the rim of the well, 2: spray over the water, 3: droplets of one splash at 'hit'
  std::vector<Seed> seeds; gpu::Buf buf; u64 slotBytes = 0; double mEnd = 0, hit = 1e9; bool clear = false; int splashAt = 0; std::vector<int> count, order; std::vector<std::array<int, 4>> box;
  void load(double matterEnd) {                                                                // matterEnd: matter's time when everything hangs still; drop 0 is then at 1.6 m on the axis
    mEnd = matterEnd; u32 s = 77; auto rnd = [&] { s = s * 1664525u + 1013904223u; u32 x = s; x ^= x >> 15; x *= 0x2c1b3c6du; x ^= x >> 12; return float(x >> 8) / 16777216.f; };
    seeds.push_back({{0, 0, 0}, .00225f, 7.f, 0, 0, 0});
    for (int i = 0; i < 4600; i++) { float a = rnd() * 2 * kPi, r = std::sqrt(rnd()) * .57f, q = .00050f + .0011f * -std::log(1 - .95f * rnd()) * .5f; q = std::min(q, .0021f); if (r < .035f) r += .035f; seeds.push_back({{r * std::cos(a), 0, r * std::sin(a)}, q, 9.65f - 10.3f * std::exp(-1200 * q), 0, rnd() * 40, 0}); }
    for (int i = 0; i < 90; i++) { float a = rnd() * 2 * kPi, r = .03f + .30f * rnd() * rnd(), v = 6.2f + 3 * rnd(), y = 1.55f + 1.9f * rnd() * rnd(); seeds.push_back({{r * std::cos(a), 0, r * std::sin(a)}, .0012f + .0012f * rnd(), v, 0, float((15.2 - y - std::fmod(v * mEnd, 15.4) + 30.8) / 5), 0}); }      // some big ones that end up near drop 0
    for (int i = 0; i < 420; i++) { f3 way = mix(f3(-.72f, 1.05f, .20f), f3(-.25f, 1.15f, .10f), rnd() * 1.2f - .1f); float h = .035f + .9f * rnd() * rnd(), a = rnd() * 2 * kPi, r = std::sqrt(rnd()) * h * 1.25f, v = 6.2f + 3 * rnd(); f3 p = way + f3(r * std::cos(a) + h * .45f, h, r * std::sin(a)); if (std::hypot(p.x, p.z) > .60f || std::hypot(p.x, p.z) < .03f) continue; seeds.push_back({{p.x, 0, p.z}, .0011f + .0017f * rnd(), v, 0, float((15.2 - p.y - std::fmod(v * mEnd, 15.4) + 30.8) / 5), 4}); }      // 4: and big ones over the camera's way through the standing rain; 'clear' takes them away when it has left
    for (int i = 0; i < 300; i++) { float a = rnd() * 2 * kPi, r = .60f - .03f * rnd(); seeds.push_back({{r * std::cos(a), 10.5f, r * std::sin(a)}, .0014f + .0010f * rnd(), 0, 0, rnd() * 40, 1}); }
    for (int i = 0; i < 1000; i++) { float a = rnd() * 2 * kPi, r = std::sqrt(rnd()) * .60f; seeds.push_back({{r * std::cos(a), 0, r * std::sin(a)}, .00018f + .0006f * rnd() * rnd(), (rnd() - .5f) * .7f, .5f + 1.2f * rnd(), rnd() * 40, 2}); }
    splashAt = int(seeds.size()); for (int i = 0; i < 34; i++) { float a = rnd() * 2 * kPi, v = .25f + .55f * rnd(); seeds.push_back({{std::cos(a), 0, std::sin(a)}, .00035f + .0007f * rnd() * rnd(), v, .7f + 1.1f * rnd(), 0, 3}); }
    slotBytes = 16 * 4 * (seeds.size() + 4) + 4 * (2 * 4096 + MAXI); buf = gpu::buffer(slotBytes * 2, gpu::UPLOAD);
  }
  f3 at(const Seed& s, double m, size_t i) const {
    if (i == 0) return {0, float(1.6 + s.v * (mEnd - m)), 0};
    if (s.kind == 0 || s.kind == 4) { double H = 15.4; double y = std::fmod(s.v * m + s.ph * 5, H); return {s.p.x, float(15.2 - y), s.p.z}; }
    if (s.kind == 1) { double T = 1.55, a = std::fmod(m + s.ph, T); return {s.p.x, float(s.p.y - .5 * 9.81 * a * a), s.p.z}; }
    if (s.kind == 3) { double a = m - hit; return a < 0 ? f3(0, -1, 0) : f3(s.p.x * float(.004 + s.v * a), float(.002 + s.v0 * a - .5 * 9.81 * a * a), s.p.z * float(.004 + s.v * a)); }
    double T = 2 * s.v0 / 9.81 * 1.3, a = std::fmod(m + s.ph, T); return {s.p.x + float(s.v * a), float(s.v0 * a - .5 * 9.81 * a * a), s.p.z + float(std::sin(s.ph * 9) * .35 * a)};
  }
  // way: the lens on its way out of the standing rain. A drop that hangs nearer to it than this would be a bar across the picture, for one picture only: there are none
  void keepOff(const std::vector<f3>& way, float near) {
    for (int i = splashAt; i-- > 1;) { const f3 p = at(seeds[i], mEnd, i); if (std::any_of(way.begin(), way.end(), [&](f3 q) { return len(p - q) < near; })) { seeds.erase(seeds.begin() + i); splashAt--; } }
  }
  // m0, m: matter's time when the shutter opened and closed. set: 0 the rain, 1 only the droplets of the splash
  void frame(int slot, Params& p, const View& v, double m0, double m, int set = 0, bool hideFirst = false) {
    int W = p.w, H = p.h, TILE = tile(H), tw = (W + TILE - 1) / TILE, th = (H + TILE - 1) / TILE, nt = tw * th; const Seed* sd = seeds.data() + (set ? splashAt : 0); size_t n = set ? seeds.size() - splashAt : splashAt; u8* base = (u8*)buf.p + slotBytes * slot; f4* d = (f4*)base; u32* tiles = (u32*)(base + 16 * 4 * (seeds.size() + 4));
    struct Ax { f3 r, u, f, o; }; Ax A{v.cam0.right(), v.cam0.upv(), v.cam0.fwd(), v.cam0.pos}, B{v.cam.right(), v.cam.upv(), v.cam.fwd(), v.cam.pos}; auto tr = [](const Ax& x, f3 q) { q = q - x.o; return f3(dot(q, x.r), dot(q, x.u), dot(q, x.f)); };
    order.resize(n); std::vector<std::array<f3, 4>> q(n); std::vector<float> z(n);
    for (size_t i = 0; i < n; i++) { f3 a = at(sd[i], m0, set ? 1 : i), b = at(sd[i], m, set ? 1 : i); if (std::abs(b.y - a.y) > 1) a = b; bool off = b.y <= 0 || a.y <= 0 || (i == 0 && hideFirst && !set) || (sd[i].kind == 4 && clear); if (off) a = b = {0, -1e4f, 0}; f3 am = a, bm = b; am.y = -a.y; bm.y = -b.y; q[i] = {tr(A, a), tr(B, b), tr(A, am), tr(B, bm)}; z[i] = off ? 1e9f : q[i][1].z; order[i] = int(i); }
    std::sort(order.begin(), order.end(), [&](int a, int b) { return z[a] < z[b]; }); float px = 2 * p.ty / H; std::vector<u32> idx; count.assign(2 * (nt + 1), 0); box.assign(2 * n, {0, -1, 0, -1});
    for (size_t k = 0; k < n; k++) { int i = order[k]; d[2 * k] = {q[i][0].x, q[i][0].y, q[i][0].z, sd[i].r}; d[2 * k + 1] = {q[i][1].x, q[i][1].y, q[i][1].z, 0}; d[2 * (k + n)] = {q[i][2].x, q[i][2].y, q[i][2].z, sd[i].r}; d[2 * (k + n) + 1] = {q[i][3].x, q[i][3].y, q[i][3].z, 0}; if (z[i] > 1e8f) continue;
      for (int l = 0; l < 2; l++) { f3 a = q[i][2 * l], b = q[i][2 * l + 1]; if (a.z < .004f || b.z < .004f) continue; float zc = std::min(a.z, b.z), zm = std::max(a.z, b.z), coc = p.lensR * std::max(std::abs(zc - p.lensF), std::abs(zm - p.lensF)) / std::max(p.lensF, .001f), w = std::sqrt(sqr(zm * px * .55f * std::max(1.f, H / 1080.f)) + sqr(coc)), R = (sd[i].r + w) / zc / px * 1.05f + 1; if (l) R += std::min(.12f * 2 * 3.f / zc / px, 60.f); R = std::min(R, 700.f);
        auto X = [&](f3 c) { return (c.x / c.z / p.tx * .5f + .5f) * W; }; auto Y = [&](f3 c) { return (.5f - c.y / c.z / p.ty * .5f) * H; }; float x0 = std::min(X(a), X(b)) - R, x1 = std::max(X(a), X(b)) + R, y0 = std::min(Y(a), Y(b)) - R, y1 = std::max(Y(a), Y(b)) + R; if (x1 < 0 || y1 < 0 || x0 >= W || y0 >= H) continue;
        auto& bx = box[l * n + k]; bx = {std::max(int(x0) / TILE, 0), std::min(int(x1) / TILE, tw - 1), std::max(int(y0) / TILE, 0), std::min(int(y1) / TILE, th - 1)}; for (int y = bx[2]; y <= bx[3]; y++) for (int x = bx[0]; x <= bx[1]; x++) count[l * (nt + 1) + y * tw + x]++; } }
    u32 at0 = u32(2 * (nt + 1)), sum = at0; std::vector<u32> pos(2 * (nt + 1)); for (int i = 0; i < 2 * (nt + 1); i++) { tiles[i] = sum; pos[i] = sum; sum += count[i]; } if (sum > u32(2 * 4096 + MAXI)) { static bool once; if (!once) fprintf(stderr, "rain: tile lists too long (%u)\n", sum); once = true; for (int i = 0; i < 2 * (nt + 1); i++) tiles[i] = at0; sum = at0; }
    else for (int l = 0; l < 2; l++) for (size_t k = 0; k < n; k++) { auto& bx = box[l * n + k]; for (int y = bx[2]; y <= bx[3]; y++) for (int x = bx[0]; x <= bx[1]; x++) tiles[pos[l * (nt + 1) + y * tw + x]++] = u32(k); }
    p.drips = buf.a + slotBytes * slot; p.tiles = p.drips + 16 * 4 * (seeds.size() + 4); p.nDrips = int(n);
  }
  static float sqr(float x) { return x * x; }
};
