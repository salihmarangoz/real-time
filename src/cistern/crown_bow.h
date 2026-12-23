// The rainbow in one drop. A round drop and a point source are symmetric about the line through both, so the light in and around the
// drop is a function of two numbers: z along that line and rho across it, in radii of the drop. For every order of reflection there is
// one table: how much light (against the light that arrives, per colour) and, in alpha, how much longer than the straight way it took, times
// that light: at the edge of a bright cone the way jumps, and where cells are mixed the way of the brighter one has to win.
//   layers 0-2: inside, before the 1st, 2nd, 3rd reflection; 3-5: outside, after passing with 0, 1 (the rainbow), 2 (the second rainbow)
// Rays are traced in the plane, for both polarisations, and leave their light in the rings of space they pass. The refractive index
// spreads 2.5 times as far over the spectrum as in real water: the rainbow is a little wider than nature's.
#pragma once
#include "hall.h"
#include <thread>
struct Bow {
  static const int W = 1664, H = 832, LAYERS = 6; static constexpr float Z0 = -17, SIZE = 26; gpu::Img tab;          // as in bowGlow() (crown_field.glsl)
  static f3 colour(float l) {                          // linear sRGB of a wavelength in nm
    auto g = [&](float m, float a, float b) { float t = (l - m) / (l < m ? a : b); return std::exp(-.5f * t * t); };
    float X = 1.056f * g(599.8f, 37.9f, 31) + .362f * g(442, 16, 26.7f) - .065f * g(501.1f, 20.4f, 26.2f), Y = .821f * g(568.8f, 46.9f, 40.5f) + .286f * g(530.9f, 16.3f, 31.1f), Z = 1.217f * g(437, 11.8f, 36) + .681f * g(459, 26, 13.8f);
    return {std::max(0.f, 3.2406f * X - 1.5372f * Y - .4986f * Z), std::max(0.f, -.9689f * X + 1.8758f * Y + .0415f * Z), std::max(0.f, .0557f * X - .2040f * Y + 1.0570f * Z)}; }
  // dist: distance of the source from the drop's centre, in radii
  void load(float dist, const std::string& cache) {
    gpu::ImgDesc d; d.w = W; d.h = H; d.layers = LAYERS; d.f = VK_FORMAT_R16G16B16A16_SFLOAT; d.mips = 5; tab = gpu::image(d);
    const size_t N = size_t(W) * H; std::vector<u16> t(N * LAYERS * 4); FILE* f = fopen(cache.c_str(), "rb"); bool ok = f && fread(t.data(), 2, t.size(), f) == t.size(); if (f) fclose(f);
    if (!ok) { std::vector<float> v(t.size()); trace(dist, v); for (size_t i = 0; i < t.size(); i++) t[i] = half(v[i]); f = fopen(cache.c_str(), "wb"); if (f) { fwrite(t.data(), 2, t.size(), f); fclose(f); } }
    for (int l = 0; l < LAYERS; l++) gpu::write(tab, &t[l * N * 4], N * 8, l); gpu::genMips(tab);
  }
  static u16 half(float v) { u32 x; memcpy(&x, &v, 4); int e = int(x >> 23 & 255) - 112; if (e <= 0) return u16(std::lround(v * 16777216)); if (e > 30) return 0x7bff; return u16((x >> 16 & 0x8000) | e << 10 | (x >> 13 & 1023)); }
  static void trace(float D, std::vector<float>& out) {
    const int NL = 32, NR = 5000, T = 16; const size_t N = size_t(W) * H * LAYERS; const double cell = double(SIZE) / W; std::vector<std::vector<float>> sum(T, std::vector<float>(N * 4)); f3 white; for (int k = 0; k < NL; k++) white += colour(mix(690.f, 410.f, (k + .5f) / NL));
    auto work = [&](int th) {
      auto& S = sum[th];
      for (int k = th; k < NL * 4; k += T) for (int i = 0; i < NR; i++) {                    // four interleaved sets of rays per band of the spectrum, each ray a wavelength of its own in it: with one per band the bow shows stripes
        float nm = mix(690.f, 410.f, (k / 4 + float(std::fmod(i * .6180339887 + k % 4 * .25, 1.))) / NL); f3 c = colour(nm); c = {c.x / white.x, c.y / white.y, c.z / white.z}; double n = 1.333 + 2.5 * (1.3239 + 3090. / (nm * nm) - 1.333);
        double u = (i + (k % 4 + .5) / 4) / NR, q = 1 - (1 - u) * (1 - u), top = std::asin(1 / D), th0 = top * q, w = 2 * kPi * std::sin(th0) * top * 2 * (1 - u) / NR / 4 * D * D;      // light in this ring of directions, against the light per area at the centre; rays are denser towards the edge
        double x = -D, y = 0, dx = std::cos(th0), dy = std::sin(th0), h = x * dx, s = -h - std::sqrt(std::max(h * h - (D * D - 1), 0.)); x += dx * s; y += dy * s; double way0 = s, ci = std::max(-(x * dx + y * dy), 1e-6), ct = std::sqrt(1 - (1 - ci * ci) / (n * n)), rs = (ci - n * ct) / (ci + n * ct), rp = (n * ci - ct) / (n * ci + ct), Rs = rs * rs, Rp = rp * rp, ws = w * .5 * (1 - Rs), wp = w * .5 * (1 - Rp);
        double e = 1 / n, tx = e * dx + (e * ci - ct) * x, ty = e * dy + (e * ci - ct) * y;
        auto lay = [&](int layer, double px, double py, double vx, double vy, double len, double start, double idx, double weight) {
          double ds = cell * .5; for (double t = ds * .5; t < len; t += ds) { double X = px + vx * t, Y = std::abs(py + vy * t), gx = (X - Z0) / cell - .5, gy = Y / cell - .5; int ix = int(std::floor(gx)), iy = int(std::floor(gy)); if (ix < 0 || ix >= W - 1 || iy >= H - 1) { if (t > 3) break; else continue; }
            double fx = gx - ix, fy = gy - iy, det = start + t * idx - std::hypot(X + D, Y); for (int m = 0; m < 4; m++) { int jy = iy + (m >> 1); double g = ((m & 1) ? fx : 1 - fx) * ((m >> 1) ? fy : 1 - fy); if (jy < 0) jy = 0; double E = weight * g * ds / (2 * kPi * (jy + .5) * cell * cell * cell); size_t o = 4 * (size_t(layer) * W * H + size_t(jy) * W + ix + (m & 1)); float* r = &S[o]; r[0] += float(E * c.x); r[1] += float(E * c.y); r[2] += float(E * c.z); r[3] += float(E * (c.x + c.y + c.z) * det); } } };
        double path = way0; for (int p = 0; p < 3; p++) {
          double len = -2 * (x * tx + y * ty); lay(p, x, y, tx, ty, len, path, n, ws + wp); x += tx * len; y += ty * len; path += n * len; double co = x * tx + y * ty;       // co = ct: the angle to the normal is the same at every bounce
          double ox = n * tx - (n * co - ci) * x, oy = n * ty - (n * co - ci) * y; lay(3 + p, x, y, ox, oy, 24, path, 1, ws * (1 - Rs) + wp * (1 - Rp)); ws *= Rs; wp *= Rp; tx -= 2 * co * x; ty -= 2 * co * y; } } };
    std::vector<std::thread> pool; for (int t = 0; t < T; t++) pool.emplace_back(work, t); for (auto& t : pool) t.join(); for (int t = 1; t < T; t++) for (size_t i = 0; i < N * 4; i++) sum[0][i] += sum[t][i];
    for (size_t i = 0; i < N; i++) { float *r = &sum[0][4 * i], L = r[0] + r[1] + r[2]; // what is reflected inside is a few per cent of what passes; it is drawn as the eye sees it once the bright light is gone, and bundles of light stand out
      const float GAIN[LAYERS] = {.55f, 5, 8, 1, 34, 50}, EVEN[LAYERS] = {.12f, 2, 7, .3f, 3, 8}, POWER[LAYERS] = {1.2f, .6f, .6f, .4f, .6f, .6f}; int l = int(i / (size_t(W) * H)); float g = GAIN[l] * std::pow(std::min(L * EVEN[l], 4.f), POWER[l]); for (int c = 0; c < 4; c++) out[4 * i + c] = r[c] * g; }
  }
};
