#include "tops.h"
using namespace gpu;

namespace {
const float MAP = 960, FIBRE = 256; const int NLIT = 12;                    // sizes of the maps, km; flashes that can glow at the same time
const f2 WIND(.53f, .85f);                                                  // the ice streams to the north-east
struct Cell { f2 at; float r, top, thick, plume, dome, high; };             // matches shaders/space/tops_map.comp
struct Lit { f3 lo; int tex; f3 inv; float pad; };
struct Data { f3 pos, fwd, right, up; float tx, ty, px; int w, h, tHigh, tLow, tFibre, tNoise, tCity; float sizeMap, sizeFibre; f2 mid; f4 region; f3 sky; float city, smear; int nRed; f4 red[8], redAt[8]; int nLit; Lit lit[NLIT]; int nFar; f4 far[4], farAt[4]; };      // matches shaders/space/tops.glsl
static_assert(sizeof(Data) <= 2048);
}

void Tops::load(const std::vector<Flash>& flashes, int w, int h) {
  flash = flashes; std::vector<Cell> c;
  for (Cell k : {Cell{{16, -8}, 21, 12.7f, 4.5f, 1.7f, 1.8f, 1}, {{6, 24}, 14, 12.1f, 4, 1.6f, 1.2f, 1}, {{58, -6}, 24, 12.9f, 5, 1.7f, 2.f, 1}, {{58, 44}, 18, 12.4f, 5, 1.7f, 1.5f, 1}, {{80, -58}, 22, 12.8f, 5, 1.7f, 1.7f, 1}, {{112, 12}, 24, 13, 5, 1.8f, 2, 1},
    {{12, -36}, 15, 7.4f, 3, 1.5f, .8f, 0}, {{34, 24}, 15, 7.8f, 3, 1.5f, .8f, 0}, {{-14, -20}, 13, 7, 3, 1.5f, .7f, 0}, {{40, -34}, 17, 7.6f, 3, 1.5f, .9f, 0}, {{-26, 30}, 14, 7.2f, 3, 1.5f, .7f, 0}, {{-9, 13}, 8, 11.8f, 0, 1.9f, 0, 1}}) c.push_back(k);      // the last one: only a veil of ice, over a part of the city
  u32 s = 7; for (int i = 0; i < 190; i++) { float a = 2 * kPi * hash1(s++), r = 90 + 380 * std::sqrt(hash1(s++)), k = hash1(s++), high = hash1(s++) < .55f; c.push_back({{r * std::cos(a), r * std::sin(a)}, 20 + 26 * k, high ? 12 + 1.1f * hash1(s++) : 7 + 1.2f * hash1(s++), 3 + 2.5f * k, 1.4f + .8f * hash1(s++), .5f + 1.8f * k * hash1(s++), high}); }
  cells = buffer(c); buf = buffer(2048 * 2, UPLOAD); ImgDesc d; d.w = d.h = d.d = 128; d.mips = 7; d.f = VK_FORMAT_R8G8B8A8_UNORM; grain = image(d); d.mips = 1; d.f = VK_FORMAT_R16G16B16A16_SFLOAT; const int noise = grain.s, M = 2048, F = 4096; high = image2(M, M, d.f, mipCount(M, M)); low = image2(M, M, d.f, mipCount(M, M)); flow = image2(1024, 1024, VK_FORMAT_R16G16_SFLOAT); fibre = image2(F, F, VK_FORMAT_R8G8B8A8_UNORM, mipCount(F, F));
  struct { u64 c; int n, dst, noise, mode, high; float size; f2 wind; } m = {cells.a, int(c.size()), flow.u[0], noise, 0, 0, FIBRE, WIND}; Img half = image2(F, F, VK_FORMAT_R8G8B8A8_UNORM); struct { int dst, src, flow, noise; float size; } fp = {half.u[0], -1, flow.s, noise, FIBRE};
  now([&](VkCommandBuffer q) { struct { int d, n; } np = {grain.u[0], 128}; run(q, comp("space/tops_noise.comp"), np, 32, 32, 32); barrier(q); genMips(q, grain); Pipe* p = comp("space/tops_map.comp"); runPx(q, p, m, 1024, 1024); m.mode = 1; m.size = MAP; for (int i = 0; i < 2; i++) { m.high = i; m.dst = (i ? high : low).u[0]; runPx(q, p, m, M, M); } barrier(q); p = comp("space/tops_fibre.comp"); runPx(q, p, fp, F, F); barrier(q); fp.dst = fibre.u[0]; fp.src = half.s; runPx(q, p, fp, F, F); barrier(q); genMips(q, high); genMips(q, low); genMips(q, fibre); }); free(half);
  Data k{}; k.tHigh = high.s; k.tLow = low.s; k.tNoise = grain.s; k.sizeMap = MAP; memcpy(buf.p, &k, sizeof k); d.w = d.h = 96; d.d = 40;
  for (auto& a : flash) { float r = 20 + 6 * a.wide; Box b{{a.e - r, a.n - r, 1.6f}, {2 * r, 2 * r, 14}, {}, image(d)}; for (int i = 0; i < 3; i++) { float s = a.run * .5f * i, an = (a.dir + (i == 2 ? 25 : 0)) * kPi / 180; b.lamp[i] = {a.e + s * std::sin(an), a.n + s * std::cos(an), a.z + .4f * i}; } box.push_back(b); }
  const Img spare = image(d); now([&](VkCommandBuffer q) { for (auto& b : box) { bool even = true; for (int jump : {0, 8, 4, 2, 1, 4, 2, 1, -1}) { const Img &x = even ? spare : b.way, &y = even ? b.way : spare; even = !even; struct { u64 b; int src, dst, jump; f3 lo, size, lamp[3]; } p = {buf.a, x.s, y.u[0], jump, b.lo, b.size, {b.lamp[0], b.lamp[1], b.lamp[2]}}; run(q, comp("space/tops_lamp.comp"), p, 24, 24, 10); barrier(q); } } });
  for (int i = 0; i < NLIT; i++) lit.push_back(image(d)); view = image2(w, h, VK_FORMAT_R16G16B16A16_SFLOAT);
}

void Tops::render(VkCommandBuffer c, int slot, const TopsLook& v) {
  Data k{}; k.pos = v.pos; k.fwd = v.fwd; k.right = v.right; k.up = v.up; k.tx = v.tx; k.ty = v.ty; k.w = view.w; k.h = view.hgt; k.px = 2 * v.ty / view.hgt; k.tHigh = high.s; k.tLow = low.s; k.tFibre = fibre.s; k.tNoise = grain.s; k.sizeMap = MAP; k.sizeFibre = FIBRE; k.sky = f3(.55f, .75f, 1.f) * v.sky; k.city = v.city; k.tCity = v.cityTex; k.mid = v.mid; k.region = v.region;
  const double rate = 299792.458 / v.scale, D = 6e4 / v.scale; k.smear = float(std::max(rate * v.shutter, .05)); for (auto& a : v.red) if (float way = float((v.t - a.t) * rate), late = way - a.up; k.nRed < 8 && late > 0 && late < 6 * a.fade) { k.red[k.nRed] = {a.at.x, a.at.y, way, a.gain}; k.redAt[k.nRed++] = {a.up * a.up, a.rise, a.fade, a.fall}; }
  for (auto& a : flash) if (double x = (v.t - a.t) * rate; a.over > 0 && x > 0 && x < 450 && k.nFar < 4) { k.far[k.nFar] = {a.e, a.n, 14.5f, float(x)}; k.farAt[k.nFar++].x = a.over; }
  for (size_t i = 0; i < flash.size() && k.nLit < NLIT; i++) {                // a flash is three lamps along its channel, each a stroke and two that follow it, weaker
    const Flash& a = flash[i]; double x0 = v.t - a.t; if (x0 < 0 || x0 > 4) continue; const Box& b = box[i]; struct { int src, dst; f4 pulse[9]; f3 lo, size, lamp[3]; } p = {b.way.s, lit[k.nLit].u[0], {}, b.lo, b.size, {b.lamp[0], b.lamp[1], b.lamp[2]}}; float most = 0;
    for (int l = 0; l < 3; l++) for (int s = 0; s < 3; s++) { double x = x0 - l * a.run * .5 / (rate / 3) - (s == 0 ? 0 : s == 1 ? .15 : .42); if (x <= 0) continue; double y = x + .02; float g = float(20 * a.gain * (l ? .7 : 1) * (s == 0 ? 1 : s == 1 ? .4 : .26) * std::pow(y / .1, -1.3) * std::exp(-y / .42)); p.pulse[l * 3 + s] = {g, float(1 / (4 * D * a.wide * y)), float(std::min(1., y / 1.6)), 1 / (80 * std::sqrt(a.wide))}; most = std::max(most, g); }
    if (most < 2e-3f) continue; run(c, comp("space/tops_light.comp"), p, 24, 24, 10); k.lit[k.nLit] = {b.lo, lit[k.nLit].s, f3(1 / b.size.x, 1 / b.size.y, 1 / b.size.z), 0}; k.nLit++; }
  memcpy((u8*)buf.p + 2048 * slot, &k, sizeof k); barrier(c); stamp(c, "light in the cloud"); struct { u64 b; int dst; } p = {buf.a + 2048 * u64(slot), view.u[0]}; runPx(c, comp("space/tops_view.comp"), p, view.w, view.hgt); barrier(c); stamp(c, "cloud");
}
