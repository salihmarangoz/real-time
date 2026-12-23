#include "moon.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
using namespace gpu;

namespace {
struct Vtx { f3 p; u32 n; f2 uv; };
struct Rec { u64 v, i; float scale; u32 seed, kind; float spare; };
struct Params {                                  // matches shaders/space/moon.glsl
  f3 pos, fwd, right, up; float tx, ty; int w, h, frame; float exposure, px; f3 earth, ex, ey; float radius; f3 sun, flashDir; f2 ecl; float icrs[9], ecef[9]; float ring; f3 flash; float corona, cities;
  u64 rec; int tlas, tRing, tNoise, tNight, tMilky; float milky, time, ringSee, point; int nFar; f4 far[24];
};
float sq(float x) { return x * x; }
u32 packN(f3 n) { float s = std::abs(n.x) + std::abs(n.y) + std::abs(n.z); f2 p{n.x / s, n.y / s}; if (n.z < 0) p = {(1 - std::abs(p.y)) * (p.x >= 0 ? 1.f : -1.f), (1 - std::abs(p.x)) * (p.y >= 0 ? 1.f : -1.f)}; auto q = [](float v) { return u32(int(std::lround(std::min(1.f, std::max(-1.f, v)) * 32767)) & 0xffff); }; return q(p.x) | q(p.y) << 16; }
float vn(float x, float y, u32 s) { float fx = std::floor(x), fy = std::floor(y), u = x - fx, v = y - fy; u = u * u * u * (u * (u * 6 - 15) + 10); v = v * v * v * (v * (v * 6 - 15) + 10); auto h = [&](float a, float b) { return hash1(u32(int(a)) * 73856093u ^ u32(int(b)) * 19349663u ^ s * 83492791u) * 2 - 1; }; return mix(mix(h(fx, fy), h(fx + 1, fy), u), mix(h(fx, fy + 1), h(fx + 1, fy + 1), u), v); }
}  // namespace

struct Moon::Impl {
  MoonSky sky; Aa aa; Buf recs, params, counter; Tlas tl, far_; Inst ridge{}; std::vector<Buf> keep; std::vector<Accel> as; Img ring; int night, noise, milky; std::vector<Rec> rec; std::vector<Inst> inst;

  struct Part { u64 v, i, blas; };
  Part part(const Mesh& m) { std::vector<Vtx> v(m.p.size()); for (size_t k = 0; k < v.size(); k++) v[k] = {m.p[k], packN(m.n[k]), m.uv.empty() ? f2{.12f, 1} : m.uv[k]}; Buf a = buffer(v), b = buffer(m.idx); keep.push_back(a); keep.push_back(b); as.push_back(blas({{a.a, sizeof(Vtx), u32(v.size()), b.a, u32(m.idx.size() / 3)}})); return {a.a, b.a, as.back().a}; }
  void put(const Part& q, f3 at, float s, const float r[9], u32 seed, u32 kind) { Inst n; float m[12] = {r[0] * s, r[1] * s, r[2] * s, at.x, r[3] * s, r[4] * s, r[5] * s, at.y, r[6] * s, r[7] * s, r[8] * s, at.z}; memcpy(n.m, m, 48); n.custom = u32(rec.size()); n.mask = 1; n.blas = q.blas; inst.push_back(n); rec.push_back({q.v, q.i, s, seed, kind, 0}); }

  // The mountains on the horizon as a 200 mm lens needs them: a scene of its own, since the big ground is much coarser there and would stick out of it
  void mountains() { Mesh m; if (!loadRtm(assetPath("space/moon_ridge.rtm"), m)) { fprintf(stderr, "moon: space/moon_ridge.rtm missing\n"); return; } const float I[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; put(part(m), {0, 0, 0}, 1, I, 0, 0); ridge = inst.back(); inst.pop_back(); }
  // The ground: real relief with craters grown on it, thinned out for a camera at the origin; stones from scans of Apollo samples
  void ground() {
    Mesh m; if (loadRtm(assetPath("space/moon_ground.rtm"), m)) { const float I[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; put(part(m), {0, 0, 0}, 1, I, 0, 0); } else fprintf(stderr, "moon: space/moon_ground.rtm missing\n"); progress(.93f);
    std::ifstream f(assetPath("space/moon_ground/variants.txt")); std::string line; std::vector<Part> v; while (std::getline(f, line)) if (!line.empty()) { Mesh q; if (!loadRtm(assetPath("space/moon_ground/" + line), q)) { fprintf(stderr, "moon: %s missing\n", line.c_str()); return; } v.push_back(part(q)); }
    struct Stone { f3 p; float s, q[4]; u32 v; }; std::vector<u8> d; readFile(assetPath("space/moon_ground/instances.bin"), d); std::vector<Stone> st(d.size() / sizeof(Stone)); memcpy(st.data(), d.data(), st.size() * sizeof(Stone)); u32 k = 0;
    for (auto& a : st) { float x = a.q[0], y = a.q[1], z = a.q[2], w = a.q[3]; const float r[9] = {1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), 2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w), 2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)}; if (a.v < v.size()) put(v[a.v], a.p, a.s, r, ++k, 1); }
  }
  // How much light each part of the ring sends to the ground
  void makeRing() {
    const int N = 4096; std::vector<f4> v(N); f2 s{dot(sky.sun, sky.ex), dot(sky.sun, sky.ey)}; float near = std::atan2(s.y, s.x); double sum = 0;
    for (int i = 0; i < N; i++) {
      float a = 2 * kPi * (i + .5f) / N, c = std::cos(a - near), x = std::cos(a) * 9, y = std::sin(a) * 9; float band = vn(x * .55f, y * .55f, 5), cell = vn(x * 2.1f, y * 2.1f, 6), fine = vn(x * 6.7f, y * 6.7f, 7), grit = vn(x * 21, y * 21, 8), dust = vn(x * 60, y * 60, 9);
      // To reach the middle of the shadow light has to bend by 0.7 to 1.2 degrees, which only the lowest 4 km of air do: deep red, and gone
      // wherever clouds stand on the limb. Between these beads the higher air shines by itself, lit from behind: weak, orange
      float top = 7 * smooth(-.42f, .45f, band + .8f * cell + .45f * fine + .25f * grit + .12f * dust); f3 L = f3(1.f, .42f, .20f) * (.05f * (1 + .5f * cell));
      for (float h = top; h < 9; h += .25f) { float rho = std::exp(-h / 7.6f), bend = 1.13f * rho, off = .94f + .043f * c - bend, disc = 1 - sq(off / .30f); if (disc > 0) L += f3(std::exp(-rho * .9f), std::exp(-rho * 2.5f), std::exp(-rho * 3.9f)) * (std::sqrt(disc) * .16f); }
      v[i] = f4(L, 0); sum += (.2126 * L.x + .7152 * L.y + .0722 * L.z) * 2 * kPi / N; }
    for (auto& q : v) q = {float(q.x / sum), float(q.y / sum), float(q.z / sum), 0}; int m = mipCount(N, 1); ring = image2(N, 1, VK_FORMAT_R32G32B32A32_SFLOAT, m); write(ring, v.data(), v.size() * 16); genMips(ring);
    { f3 a; float lo = 1e9f, hi = 0; for (auto& q : v) { a += f3(q.x, q.y, q.z) * (1.f / N); lo = std::min(lo, q.y); hi = std::max(hi, q.y); } fprintf(stderr, "ring: mean colour %.3f %.3f %.3f, green from %.3f to %.3f\n", a.x, a.y, a.z, lo, hi); }
  }
  void load() { ground(); mountains(); recs = buffer(rec); if (ridge.blas) { far_ = tlas(1); now([&](VkCommandBuffer c) { build(c, far_, {ridge}); }); } tl = tlas(u32(inst.size())); now([&](VkCommandBuffer c) { build(c, tl, inst); }); makeRing(); aa.init(g.w, g.h); if (gpu::hook("AACOUNT")) counter = buffer(16, READBACK); params = buffer(4096 * 2, UPLOAD); comp("space/moon.comp"); comp("space/moon_edge.comp"); fprintf(stderr, "moon: %zu instances\n", inst.size()); }
  void render(Frame& f, const MoonLook& q, const MoonLook& q0) {
    Params p{}; const Cam& c = q.cam; p.pos = c.pos; p.fwd = c.fwd(); p.right = c.right(); p.up = c.upv(); p.ty = std::tan(c.fov * kPi / 360); p.tx = p.ty * f.w / f.h; p.w = f.w; p.h = f.h; p.frame = int(f.t * 60); p.exposure = q.exposure; p.px = 2 * p.ty / f.h;
    p.earth = sky.earth; p.ex = sky.ex; p.ey = sky.ey; p.radius = sky.radius; p.sun = sky.sun; p.ecl = sky.ecliptic; p.flashDir = sky.flash; memcpy(p.icrs, sky.icrs, 36); memcpy(p.ecef, sky.ecef, 36); p.ring = q.ring; p.ringSee = q.ringSee; p.flash = q.flash; p.corona = q.corona; p.cities = q.cities; p.rec = recs.a; p.tlas = q.ridge && ridge.blas ? far_.as.idx : tl.as.idx; p.tRing = ring.s; p.tNoise = noise; p.tNight = night; p.tMilky = milky; p.milky = q.milky; p.time = float(q.t); p.point = q.point; for (auto& a : q.far) if (p.nFar < 24) p.far[p.nFar++] = a;
    memcpy((u8*)params.p + 4096 * f.slot, &p, sizeof p); struct { u64 b; int hdr, depth, id; u64 list; } pc = {params.a + 4096 * u64(f.slot), f.hdr.u[0], f.depth.u[0], aa.id.u[0], aa.list.a};
    if (counter.h) { static double last = -1; if (last >= 0) fprintf(stderr, "b%.2f: %.1f %% of the pixels refined\n", mus::bars(last), 100. * ((u32*)counter.p)[3] / f.w / f.h); last = f.t; VkBufferCopy r{0, 0, 16}; vkCmdCopyBuffer(f.c, aa.list.h, counter.h, 1, &r); }      // testing: AACOUNT=1, prints one frame late
    aa.begin(f.c); runPx(f.c, comp("space/moon.comp"), pc, f.w, f.h); barrier(f.c); stamp(f.c, "moon"); aa.find(f.c, f.hdr, q.exposure); aa.more(f.c, comp("space/moon_edge.comp"), pc); barrier(f.c); stamp(f.c, "edges"); f.cam = q.cam; f.cam0 = q0.cam;
  }
};
void Moon::load(const MoonSky& s, const Img& night, const Img& noise, const Img& milky) { p = new Impl; p->sky = s; p->night = night.s; p->noise = noise.s; p->milky = milky.s; p->load(); }
void Moon::render(Frame& f, const MoonLook& a, const MoonLook& b) { p->render(f, a, b); }
