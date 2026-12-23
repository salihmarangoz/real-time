#include "crown.h"
#include "../core/flight.h"
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#include <filesystem>
using namespace gpu;

static f3 spectral(float l) {                        // linear sRGB of a wavelength in nm, without negative parts
  auto g = [&](float m, float a, float b) { float t = (l - m) / (l < m ? a : b); return std::exp(-.5f * t * t); };
  float X = 1.056f * g(599.8f, 37.9f, 31) + .362f * g(442, 16, 26.7f) - .065f * g(501.1f, 20.4f, 26.2f), Y = .821f * g(568.8f, 46.9f, 40.5f) + .286f * g(530.9f, 16.3f, 31.1f), Z = 1.217f * g(437, 11.8f, 36) + .681f * g(459, 26, 13.8f);
  return {std::max(0.f, 3.2406f * X - 1.5372f * Y - .4986f * Z), std::max(0.f, -.9689f * X + 1.8758f * Y + .0415f * Z), std::max(0.f, .0557f * X - .2040f * Y + 1.0570f * Z)};
}
float waterN(float l) { return 1.3239f + 3090.f / (l * l); }                  // refractive index

Mesh waterFrame(const MeshSeq& q, int i) { Mesh m; std::vector<float> p, n; if (!q.decode(i, p, n, m.idx)) fprintf(stderr, "crown: mesh %d is damaged\n", i); m.p.resize(p.size() / 3); m.n.resize(m.p.size()); memcpy((void*)m.p.data(), p.data(), p.size() * 4); memcpy((void*)m.n.data(), n.data(), n.size() * 4); return m; }
WaterMesh Crown::upload(const Mesh& m) {
  struct CV { f3 p; u32 n; }; std::vector<CV> v(m.p.size()); for (size_t k = 0; k < v.size(); k++) v[k] = {m.p[k], cis::packNormal(m.n[k])};
  WaterMesh w; w.nv = u32(v.size()); w.nt = u32(m.idx.size() / 3); w.v = buffer(v); w.i = buffer(m.idx); w.as = blas({{w.v.a, 16, w.nv, w.i.a, w.nt}}); return w;
}
float floorAt0(const Mesh& m) {              // height of the surface on the axis, the lowest one if there are several
  float y = 1e9f; for (size_t k = 0; k + 2 < m.idx.size(); k += 3) { f3 a = m.p[m.idx[k]], b = m.p[m.idx[k + 1]], c = m.p[m.idx[k + 2]]; float u = b.x * c.z - b.z * c.x, v = c.x * a.z - c.z * a.x, w = a.x * b.z - a.z * b.x, s = u + v + w; if (s != 0 && u / s >= 0 && v / s >= 0 && w / s >= 0) y = std::min(y, (a.y * u + b.y * v + c.y * w) / s); }
  return y;
}
void Crown::drop(WaterMesh& w) { free(w.v); free(w.i); free(w.as); w = {}; }

static u64 key(const std::string& file, const std::vector<int>& more = {}) { u64 k = 1469598103934665603ull; auto add = [&](u64 c) { k = (k ^ c) * 1099511628211ull; }; size_t cut = file.rfind("/assets/"); for (char c : file.substr(cut == std::string::npos ? 0 : cut)) add(u8(c)); add(std::filesystem::file_size(file)); for (int i : more) add(i); return k; }
static const double UNIT = std::sqrt(.0085 / (100 * 9.81)), HERO = 7.5 * UNIT;          // seconds of the fluid simulation's unit of time, and the moment of the frozen crown
static const double INTO = std::sqrt(150 * 9.81 * .0085); static const float BIG = .00425f, GAP = .00044f;          // the drop that throws up the jet: its speed, its radius, and how high over the water it is in the jet's first mesh
double Crown::unit() { return UNIT; }
void Crown::load(Hall& h, bool onlyProjection) {
  hall = &h; std::string crown;
  for (auto& [w, n, ride] : {std::tuple{&fall, "crown", 0.f}, {&rise, "jet", RIDE}}) { const std::string f = assetPath(std::string("fluid/") + n + ".rts"); if (!w->open(f, ride, w == &rise ? fall.lamp.back().y : 0, float(INTO / 2))) quit("assets/fluid/" + std::string(n) + ".rts is missing."); if (w == &fall) crown = f; }
  // matter jumps on every snare; the states lie evenly between the young crown and the frozen one
  jumps = {-1e9}; for (auto& e : mus::events("snare")) if (e.t > mus::bar(32) && e.t < mus::bar(48)) jumps.push_back(e.t); states = std::min(int(jumps.size()), 32);
  const int all = states; skip = std::max(int(std::count_if(jumps.begin(), jumps.end(), [](double t) { return t < mus::bar(40); })) - 2, 0); states -= skip;          // 32-40 has maps of its own (splash.cpp). What is kept: the first state, which the canon quotes, and those from 39 on
  std::vector<int> pick; for (int i = 0; i < all; i++) pick.push_back(fall.seq.at((4.2 + 3.3 * i / std::max(all - 1, 1)) * UNIT + 1e-7));
  char name[64]; snprintf(name, sizeof name, "cistern/crown_gobo7_%d_%016llx.bin", GOBO, (unsigned long long)key(crown, pick));
  ImgDesc d; d.w = d.h = GOBO; d.layers = std::max(states, 2); d.mips = MIPS; d.f = VK_FORMAT_BC6H_UFLOAT_BLOCK; gobo = image(d); when = image2(Wave::N, 1, VK_FORMAT_R32G32B32A32_SFLOAT); whenUp = buffer(16ull * Wave::N * 2, UPLOAD);
  std::string cache = assetPath(name); if (!std::filesystem::exists(cache) || gpu::hook("REBAKE")) bake(pick, cache);
  if (!onlyProjection) { std::string hf = gpu::hook("HERO") ? gpu::hook("HERO") : assetPath("fluid/crown_hero.rtm"); { Mesh m; if (!loadRtm(hf, m)) quit(hf + " is missing."); loadHero(m, key(hf)); }
    ball = {.010f, .040f, .022f}; { float D = len(ball - heroL) / ballR; char n[64]; snprintf(n, sizeof n, "cistern/crown_bow3_%dx%d_%.2f.bin", Bow::W, Bow::H, D); bow.load(D, assetPath(n)); } }
  script();
  FILE* f = fopen(cache.c_str(), "rb"); std::vector<u8> px(size_t(GOBO) * GOBO); for (int s = 0; f && s < all; s++) for (int m = 0; m < MIPS; m++) { size_t n = size_t(GOBO >> m) * (GOBO >> m); if (s && s <= skip) fseek(f, long(n), SEEK_CUR); else if (fread(px.data(), 1, n, f) == n) write(gobo, px.data(), n, layer(s), m); } if (f) fclose(f);
}

// ---- the projection
std::vector<f4> spectrum(int sets) {
  std::vector<f4> spec; for (int l = 0; l < sets; l++) { int n = 1 << l; std::vector<f4> s(n); f3 sum; for (int j = 0; j < n; j++) { f3 c; float at = 0, w = 0; for (int k = 0; k < 16; k++) { float nm = mix(NM_RED, NM_VIOLET, (j + (k + .5f) / 16) / n), t = (waterN(nm) - waterN(NM_RED)) / (waterN(NM_VIOLET) - waterN(NM_RED)); f3 q = spectral(nm); c += q; float y = q.x + q.y + q.z; at += t * y; w += y; } s[j] = f4(c, at / w); sum += c; }
    for (auto& q : s) spec.push_back({q.x / sum.x, q.y / sum.y, q.z / sum.z, q.w}); }
  return spec;
}
void Crown::bake(const std::vector<int>& pick, const std::string& cache) {
  std::vector<f4> spec = spectrum(5);
  Buf sb = buffer(spec), pack = buffer(u64(GOBO) * GOBO); ImgDesc d; d.w = d.h = GOBO; d.layers = 3; d.f = VK_FORMAT_R32_SFLOAT; Img acc = image(d), val = image2(GOBO, GOBO, VK_FORMAT_R32G32B32A32_SFLOAT, MIPS); Tlas tl = tlas(1); std::string part = cache + ".part" + std::to_string(getpid()); FILE* f = fopen(part.c_str(), "wb"); std::vector<u8> px(pack.size);
  for (size_t s = 0; s < pick.size(); s++) {
    Mesh m = waterFrame(fall.seq, pick[s]); const float TALL = 1.5f; for (auto& p : m.p) p.y *= TALL; for (auto& n : m.n) n = norm({n.x, n.y / TALL, n.z});      // a taller crown than the real one: its ring on the vaults is 15 m wide
    float box = 0, low = floorAt0(m); for (auto& p : m.p) box = std::max(box, p.x); WaterMesh w = upload(m);
    Inst in; in.blas = w.as.a; const float id[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}; memcpy(in.m, id, 48); now([&](VkCommandBuffer c) { build(c, tl, {in}); clear(c, acc); });
    struct { u64 cv, ci, spec; f3 L; float box; int tlas, acc, n, res, refl; float nRed, nViolet, open; int wet; f4 rip; int row; } pc = {w.v.a, w.i.a, sb.a, f3(0, low + .001f, 0), box * .9999f, tl.as.idx, acc.u[0], 4096, GOBO, 0, waterN(NM_RED), waterN(NM_VIOLET), .4f, 0, {}, 0};
    for (int k = 0; k <= 4; k++) { pc.refl = k; pc.n = k ? 2048 : 4096; now([&](VkCommandBuffer c) { run(c, comp("cistern/crown_bake.comp"), pc, (pc.n + 7) / 7, (pc.n + 7) / 7); }); }
    struct { u64 buf; int src, dst, n, mode; } st = {pack.a, acc.u[0], val.u[0], GOBO, 0}; now([&](VkCommandBuffer c) { runPx(c, comp("cistern/crown_store.comp"), st, GOBO, GOBO); barrier(c); genMips(c, val); });
    st.mode = 1; for (int l = 0; l < MIPS; l++) { st.src = val.u[l]; st.n = GOBO >> l; now([&](VkCommandBuffer c) { runPx(c, comp("cistern/crown_store.comp"), st, st.n / 4, st.n / 4); }); size_t n = size_t(st.n) * st.n; read(pack, px.data(), n); if (f) fwrite(px.data(), 1, n, f); }
    drop(w); fprintf(stderr, "crown: state %zu of %zu baked\n", s + 1, pick.size());
  }
  if (f) { fclose(f); std::filesystem::rename(part, cache); } free(sb); free(pack); free(acc); free(val);
}
void Crown::project(Frame& f, const View& q, Params& p) {
  if (!states) return; double rate = lightRate(q.scale), mv = std::max(std::abs(q.needle - q.needle0), 1e-6); f4* o = (f4*)((u8*)whenUp.p + 16ull * Wave::N * f.slot);
  for (int i = 0; i < Wave::N; i++) { double x = q.needle - i / double(p.wave.inv) / rate; int k = int(std::upper_bound(jumps.begin(), jumps.end(), x) - jumps.begin()) - 1; k = x > mus::bar(100) ? 0 : std::max(k, 0);      /* the canon quotes the drop as it was at 32.0 */ float a = k ? float(std::min((x - jumps[k]) / mv, 1.)) : 1; o[i] = f4(float(layer(k)), float(layer(k - 1)), a, 0); }
  VkBufferImageCopy r{}; r.bufferOffset = 16ull * Wave::N * f.slot; r.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; r.imageExtent = {u32(Wave::N), 1, 1}; vkCmdCopyBufferToImage(f.c, whenUp.h, when.h, VK_IMAGE_LAYOUT_GENERAL, 1, &r); barrier(f.c);
  p.gobo = gobo.s; p.goboDelay = when.s;
}

// ---- the crown in macro
void Crown::loadHero(const Mesh& m, u64 key) {
  for (auto& p : m.p) heroBox = std::max(heroBox, p.x); heroBox *= .9999f; heroL = {0, floorAt0(m) + .001f, 0};
  hero = upload(m); ts = tlas(1); Inst in; in.blas = hero.as.a; const float id[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}; memcpy(in.m, id, 48); now([&](VkCommandBuffer c) { build(c, ts, {in}); });
  auto vol = [](int k, int mips, VkFormat f) { ImgDesc d; d.w = DX / k; d.h = DY / k; d.d = DZ / k; d.mips = mips; d.f = f; return image(d); }; light = vol(1, VMIPS, VK_FORMAT_E5B9G9R9_UFLOAT_PACK32); path = vol(2, VMIPS - 1, VK_FORMAT_R16G16_SFLOAT); light2 = vol(2, VMIPS - 1, VK_FORMAT_E5B9G9R9_UFLOAT_PACK32); path2 = vol(4, VMIPS - 2, VK_FORMAT_R16G16_SFLOAT);
  { ImgDesc d; d.w = 480; d.h = 270; d.d = 96; d.f = VK_FORMAT_R16G16B16A16_SFLOAT; air = image(d); } over = image2((g.w + 1) / 2, (g.h + 1) / 2, VK_FORMAT_R16G16B16A16_SFLOAT); env = image2(ENV, ENV, VK_FORMAT_R16G16B16A16_SFLOAT, 9); mp = buffer(1024, UPLOAD); wave.init(); bowWave.init(); aa.init(g.w, g.h);
  char name[96]; snprintf(name, sizeof name, "cistern/crown_light3_%dx%dx%d_%016llx.bin", DX, DY, DZ, (unsigned long long)key); std::string cache = assetPath(name); if (!std::filesystem::exists(cache) || gpu::hook("RELIGHT")) bakeLight(cache);
  FILE* f = fopen(cache.c_str(), "rb"); std::vector<u8> px(size_t(DX) * DY * DZ * 4); auto get = [&](Img& i) { for (int l = 0; f && l < i.mips; l++) { size_t n = size_t(i.w >> l) * (i.hgt >> l) * (i.d >> l) * 4; if (fread(px.data(), 1, n, f) == n) write(i, px.data(), n, 0, l); } }; get(light); get(path); get(light2); get(path2); if (f) fclose(f);
}
void Crown::bakeLight(const std::string& cache) {
  const f3 lo(-DX * CELL / 2, -.0116f, -DZ * CELL / 2); const u64 N = u64(DX) * DY * DZ; Buf sum = buffer(N * 20), echo = buffer(N * 20 / 8), a = buffer(N * 4); now([&](VkCommandBuffer c) { vkCmdFillBuffer(c, sum.h, 0, VK_WHOLE_SIZE, 0); vkCmdFillBuffer(c, echo.h, 0, VK_WHOLE_SIZE, 0); });
  struct { u64 cv, ci, sum, echo; f3 L; float box; f3 lo; float cell; int dim[3], tlas, n, pass, passes; f3 ior; float split; } pc = {hero.v.a, hero.i.a, sum.a, echo.a, heroL, heroBox, lo, CELL, {DX, DY, DZ}, ts.as.idx, 2048, 0, 12, {waterN(610), waterN(545), waterN(460)}, .003f}; if (const char* e = gpu::hook("PASSES")) pc.passes = atoi(e);
  for (pc.pass = 0; pc.pass < pc.passes; pc.pass++) now([&](VkCommandBuffer c) { runPx(c, comp("cistern/crown_light.comp"), pc, pc.n, pc.n); });
  std::string part = cache + ".part" + std::to_string(getpid()); FILE* f = fopen(part.c_str(), "wb"); std::vector<u8> px(N * 4);          // a run that is cut off leaves no half cache
  auto put = [&](const Buf& from, int k, int mode, int mips) { for (int l = 0; l < mips; l++) { struct { u64 sum, dst; f3 L; float cell; f3 lo; int dim[3], level, mode; float floor_; } st = {from.a, a.a, heroL, CELL * k, lo, {DX / k, DY / k, DZ / k}, l + mode, mode, 2e-13f * k * k * k}; now([&](VkCommandBuffer c) { run(c, comp("cistern/crown_volume.comp"), st, DX / 8, DY / 8, DZ / 4); }); size_t n = N * 4 / (k * k * k) >> (3 * (l + mode)); read(a, px.data(), n); if (f) fwrite(px.data(), 1, n, f); } };
  put(sum, 1, 0, light.mips); put(sum, 1, 1, path.mips); put(echo, 2, 0, light2.mips); put(echo, 2, 1, path2.mips);
  if (f) { fclose(f); std::filesystem::rename(part, cache); } free(sum); free(echo); free(a); fprintf(stderr, "crown: light field baked\n");
}
static const f3 WIDE(22, 15, 80), WIDEAT(3, 23, 4); static const float WIDEFOV = 40, BOWMIST = 180;          // the camera of 58.0 (millimetres): the drop with its rainbow over the whole splash; and how bright that rainbow is
// where a point stands in a picture (tangents, right and up); and the level way to look so that what lies in direction d stands there
static f2 spot(const Cam& c, f3 q) { const f3 d = q - c.pos; const float z = dot(d, c.fwd()); return {dot(d, c.right()) / z, dot(d, c.upv()) / z}; }
static f3 facing(f3 d, f2 at) { d = norm(d); const float tilt = std::asin(d.y * std::sqrt((1 + at.x * at.x + at.y * at.y) / (1 + at.y * at.y))) - std::atan(at.y), turn = std::atan2(d.z, d.x) - std::atan2(at.x, std::cos(tilt) - at.y * std::sin(tilt)); return {std::cos(tilt) * std::cos(turn), std::sin(tilt), std::cos(tilt) * std::sin(turn)}; }
static const f3 WARM{1.f, .62f, .30f};                 // the lamp, some 4000 K
// The nave with the splash: the camera stands still while the three pulses come and meet; from 47.5 on it falls into the splash with the light that runs back
Cam Crown::nave(double bar) {
  const f3 from(-4.9f, 1.2325f, .12f), to(0, .0175f, 0); const float D = len(from), s = smoother(0, 1, std::pow(sat(float(bar - 47.5) * 2), .75f)), d = D * std::pow(.084275f / D, s), turn = smooth(.15f, 1, s); const f3 far = from / D, near = norm(f3(-66, -6.5f, 52)); Cam c;
  c.at = mix(f3(0, 1.75f, 0), to, 1 - std::pow(1 - s, 3.f)); c.pos = to + norm(mix(far, near, turn)) * d; c.pos.y = std::max(c.pos.y, .011f); c.fov = mix(56.f, 32.f, smooth(.3f, 1, s)); return c;
}
void Crown::script() {
  // the hall's last light, white: from 47.5 on it ran back into the splash, so only what is still on its way from the far walls is left
  last.init(mus::bar(40), mus::bar(50)); last.add(mus::bar(40), mus::bar(47.5), [](double) { return f3(1.f, .90f, .78f) * 5.f; }); last.done();
  sunk.init(mus::bar(47), mus::bar(50)); sunk.add(mus::bar(47), mus::bar(48), [](double t) { float x = std::max(float((mus::bars(t) - 47.75) * 4), 0.f); return f3(1.f, .97f, .92f) * ((3 * std::exp(-3.2f * x) + 45 * std::exp(-18 * x)) * (1 - smooth(.72f, .97f, x))); }); sunk.done();
  // light that comes on: a white-hot front that cools down to copper behind it; from bar 52 on to gold
  groove.init(mus::bar(47), mus::bar(66)); auto on = [&](double t0, double t1) { groove.add(t0, t1, [=](double t) { float x = float(t - t0), a = std::exp(-x / .22f), b = std::exp(-x / 1.1f); return f3(1.f, .80f, .56f) * (2.2f * a) + f3(1.f, .56f, .22f) * (.9f * b) + mix(f3(1.f, .40f, .11f), WARM, smooth(float(mus::bar(51.35)), float(mus::bar(51.9)), float(t))) * .55f; }); };
  on(mus::bar(49.5), mus::bar(66)); groove.done();
  gold.init(mus::bar(47), mus::bar(66)); gold.add(mus::bar(49.5), mus::bar(66), [](double t) { float x = float(t - mus::bar(49.5)); return f3(1.f, .84f, .64f) * (2.2f * std::exp(-x / .22f)) + f3(1.f, .74f, .46f) * (.9f * std::exp(-x / 1.1f)) + WARM * .55f; }); gold.done();
  ember.init(-1, 1.1, .001); ember.add(-1, 1, [](double t) { float x = std::max(float(t), 0.f); return f3(1.f, WARM.y * std::exp(-1.6f * x), WARM.z * std::exp(-4 * x)) * (.55f * (std::exp(-9 * x) - std::exp(-9.f) * x)); }); ember.done();          // the end of that light, 0 to 1: it fades evenly to the eye and reddens as it cools
  auto B = [](double b) { return mus::bar(b); };
  auto add = [&](double b0, double b1, std::function<void(float, double, MacroView&)> f) { shots.push_back({b0, b1, [=, this](double u, double t, MacroView& s) { s.hall = B(49.5); s.look.glare = .035f; s.look.bokeh = .026f; s.look.contrast = 1.32f; s.look.saturation = 1.6f; if (b0 >= 56) s.play = &gold; f(float(u), t, s); }}); };
  // the camera floats on a line that speeds up and slows down gently; everything in millimetres
  auto look = [=](MacroView& s, f3 pos, f3 at, float fov, float lens, f3 sharp) { s.cam.pos = pos * .001f; s.cam.at = at * .001f; s.cam.fov = fov; s.cam.lens = lens * .001f; s.cam.focus = dot(sharp * .001f - s.cam.pos, s.cam.fwd()); };
  // lamp(): the source lit up at bar x of this picture
  auto lamp = [=](MacroView& s, double t, double x) { s.needle = B(49.5) + t - B(x); };
  // call(): the point that glints on every call of the score
  auto call = [=](MacroView& s, double t, double at, f3 p) { double x = t - B(at); if (x >= 0 && x < .5) s.glint = {p.x * .001f, p.y * .001f, p.z * .001f, 16000 * float(std::exp(-x / .07))}; };
  // 47.75 all the light of the hall has run back into the splash: its glass holds it for a beat and goes dark
  add(47.75, 48, [=, this](float u, double t, MacroView& s) { s.play = &sunk; s.lit = &last; s.needle = t; s.scale = 13e6; s.hall = B(48); s.cold = .7f; s.cam = nave(mus::bars(t)); s.cam.lens = .0008f; s.cam.focus = mix(len(s.cam.at - s.cam.pos), dot(f3(-.0155f, .020f, .011f) - s.cam.pos, s.cam.fwd()), smooth(.5f, 1, u)); s.envGain = mix(.2f, 5.f, smooth(.04f, .5f, u)); s.gloss = mix(1.f, 170 / s.envGain, smooth(.5f, .95f, u)); s.fine = mix(1.f, .35f, smooth(.6f, .85f, u)); s.look.glare = mix(.09f, .035f, smooth(0, .4f, u)); s.exposure = .35f; s.milk = 1; s.mist = .005f; });          // the hall behind it shows only as the glare goes; the water's edges keep a thin line of light
  // 48.0 the source is dead. Only what the hall still sends back, the far columns last; colour goes first, as in failing light it does for the eye, and the crown stands like crystal between silver columns. From 49.0 on TIME dives, and that goes too
  add(48, 49.5, [=, this](float u, double t, MacroView& s) { double b = mus::bars(t), k = std::log(3e10 / 13e6) / B(.45), x = std::max(t - B(49), 0.); s.lit = &last; s.cold = mix(.7f, 1.f, smooth(48, 48.9f, float(b))); s.scale = std::min(13e6 * std::exp(k * x), 3e10); s.hall = b < 49 ? t : B(49) + (1 - std::exp(-k * x)) / k; s.needle = B(47); look(s, mix(f3(-66, 11, 52), f3(-60, 9, 43), u), f3(0, 17.5f, 0), 32, .8f, f3(-15.5f, 20, 11)); const float x1 = float(b); s.envGain = 62 * std::pow(.08f, 1 - smooth(48, 48.8f, x1)) * std::pow(.03f, smooth(48.95f, 49.42f, x1)); s.gloss = track(x1, {{48, 170}, {48.7f, 100}, {48.95f, 62}, {49.25f, 115}}) / s.envGain; s.exposure = .35f; });          // the hall goes dark, but the water's edges keep its last light: black glass with silver outlines, so that one still sees what one waits for
  // 49.5 light comes back and fills the crown like a liquid
  add(49.5, 52, [=, this](float u, double t, MacroView& s) { lamp(s, t, 49.5); look(s, mix(f3(-60, 9, 43), f3(-51, 15, 36), smoother(0, 1, u)), mix(f3(0, 17.5f, 0), f3(0, 20, 0), u), 32, .8f, f3(-15.5f, 20, 11)); s.gloss = std::pow(38.f, 1 - smooth(49.7f, 50.7f, float(mus::bars(t)))); { const float full = smooth(50.9f, 51.35f, float(mus::bars(t))); const float clear = smooth(51.48f, 51.92f, float(mus::bars(t))); s.mist = mix(.015f, .02f, full) * mix(1.f, .35f, clear); s.milk = mix(.15f, 1.4f, full) * mix(1.f, .22f, clear); s.skin = 20 * (1 - full); s.exposure *= mix(1.f, 1.5f, clear); }          // first a bell of light with a sharp edge in clear glass; then the water fills with it, and clears again
    call(s, t, 51.25, {-14.84f, 26.06f, 21.21f}); if (toDrop) toDrop(t, s); });
  // 52-56 three lasers in one drop: trio.cpp
  // TIME falls until water moves. It begins gently on 57.6, by a factor e in a seventh of a bar: light runs ever faster, and on 58.0 the rainbow stands over the splash as the arch everybody knows. Then the dive, down to where a new
  // mesh comes with every picture (60 a second), as long as it has to be for the last mesh to come on 60.0. While TIME falls through the last factor of ten the water would creep by parts of a mesh and hitch; so it stands until full
  // speed has to begin and then moves by one mesh with every picture
  const auto &F = fall.seq.frames, &R = rise.seq.frames; const int nF = fall.seq.count(), nR = rise.seq.count(), N = 4096; const double FALLS = 57.6, slow = (F[nF - 1].time - F[nF - 2].time) * 60; double dive = .3; lightClock.assign(N + 1, 0); fall.plan(HERO + 1e-7);
  auto pace = [=](double b, double dive) { auto first = [](double x) { return 7 * (x < 0 ? 0 : x < .1 ? x * x / .2 : x - .05); }; const double x = std::min(b - 58, dive), rest = std::log(3e10) + std::log(slow) - first(58 + dive - FALLS); return std::exp(std::log(3e10) - first(58 + x - FALLS) - rest * smoother(0, float(dive), float(x))); };
  for (; dive < 1.5; dive += .005) { double water = 0; for (int i = 0; i < N; i++) { double d = B((60 - FALLS) / N) / pace(FALLS + (60 - FALLS) * (i + .5) / N, dive); lightClock[i + 1] = lightClock[i] + d * 13e6; water += d; } if (water <= F[nF - 1].time - HERO) break; }
  auto clock = [=, this](double t) { double x = std::min(std::max((mus::bars(t) - FALLS) / (60 - FALLS) * N, 0.), N - 1e-6); int i = int(x); return lightClock[i] + (lightClock[i + 1] - lightClock[i]) * (x - i); };          // light time since then, in the seconds of the hall (13 000 000 times slowed)
  // 56 one drop, exactly round; the end of the white light that was born in it (trio.cpp) still runs away from it. A last burst passes, and the dark after it; then, late by twice the way through the
  // drop, the rainbow comes out of it, alone. The burst reaches the drop on 56.2, the rainbow leaves it from 57.0 on
  // burst: what the drop's own light comes from; flash: that and the lamp, which comes on again and has filled the crown when we see that again. When its light reaches the drop too, the rainbow is not shown a second time
  for (Groove* g : {&burst, &flash}) { const double way = len(ball - heroL) / lightRate(3e10), t0 = B(56.62) - way, t1 = B(56.90) - way; const float soft = g == &burst ? 1.1f : 0.f; g->init(B(40), B(66));
    g->add(B(40), t0, [=](double t) { const float x = std::max(float(t + way - B(55.93)), 0.f); return f3(.66f, .82f, 1.f) * (.02f + soft * (1 - std::exp(-x / .015f)) * std::exp(-x / .20f)); }); g->add(t0, t1, [=](double t) { float x = float(t - t0); return f3(1.f, .97f, .93f) * (3.f + 7.f * std::exp(-x / .035f)); }); }
  flash.add(B(55.75), B(66), [](double) { return WARM * .55f; }); burst.done(); flash.done();
  // the light round the drop, on the clock of the falling TIME; back comes how far the rainbow is from the drop, in radii
  auto rainbow = [=, this](MacroView& s, double t) { s.play = &flash; s.clock = 3e10; s.needle = std::min(std::min(t, B(FALLS)) + clock(t) * (3e10 / 13e6), B(64)); s.scale = pace(mus::bars(t), dive); s.bow = true; const float way = 11.4f * float(mus::bars(s.needle) - 57); s.bowNear = way - 6; s.bowFar = mix(15.6f, way + 4.6f, smooth(57.05f, 57.5f, float(mus::bars(t)))); return way; };          // the burst is 3.2 radii long, and the second rainbow comes 2.5 behind the first; the faint light that ran ahead of them fades out
  auto fades = [](float way) { return std::pow(std::max(way / 11.4f, 1.f), 1.2f) * (1 - smooth(45, 78, way)); };          // the eye goes with it as it thins out
  add(56, 58, [=, this](float u, double t, MacroView& s) {
    const float way = rainbow(s, t); const f3 c = ball * 1000; const float b = float(mus::bars(t)); look(s, c + mix(f3(-11.f, 3.4f, 6.5f), f3(-11.5f, 1.2f, 4.f), smoother(0, 1, u)), c + mix(f3(-.2f, -.5f, 0), f3(-.9f, -2.3f, -.6f), smoother(.1f, 1, u)), 38, .8f, c);
    const float dark = smooth(.56f, .85f, u), alone = smooth(.84f, .96f, u), go = smoother(57.02f, 58.f, b), k = .5f * std::pow(9.f, smooth(.48f, .88f, u)) * std::pow(2.7f, alone) / s.exposure;          // k: how much brighter the drop and its rainbow get as they get thinner
    s.pure = mix(mix(1.f, 1.7f, smooth(.45f, .7f, u)), .8f, smooth(57.02f, 57.3f, b)); s.look.saturation = mix(mix(mix(1.25f, 1.7f, dark), 1.5f, alone), 1.6f, go); s.look.grain = .035f; s.bowMist = mix(k * std::exp(5 * std::max(u - .7f, 0.f)), BOWMIST, smooth(.8f, 1, u)) * fades(way); s.bowMilk *= k;
    // The way back: the camera goes away from the drop as fast as the rainbow grows, so that this stays as large, and the splash comes into the picture under it, its lamp lit again; the drop rises slowly to the picture's upper edge. The next shot goes on from the last frame
    Cam e; e.pos = WIDE * .001f; e.at = WIDEAT * .001f; const f2 from = spot(s.cam, ball), to = spot(e, ball); const f3 p0 = s.cam.pos * 1000 - c, p1 = WIDE - c, a0 = norm(p0), a1 = norm(p1); const float w = std::acos(dot(a0, a1));
    const f3 p = c + (a0 * std::sin((1 - go) * w) + a1 * std::sin(go * w)) / std::sin(w) * std::exp(mix(std::log(len(p0)), std::log(len(p1)), go)); look(s, p, p + facing(c - p, {mix(from.x, to.x, go), mix(from.y, to.y, go)}) * 30, mix(38.f, WIDEFOV, go), .8f, mix(c, f3(3, 14, 22), smooth(.7f, 1, go)));
    const float still = 1 - smooth(56.4f, 56.95f, b); s.cold = mix(1.f, 1.15f, still); s.envGain = still * BACK * 7.2f + (1 - still) * k * mix(1.6f, .3f, dark) * (1 - smooth(57.8f, 57.98f, b)); s.exposure = mix(s.exposure, .65f, go); s.milk = mix(.5f, .16f, go) * smooth(56.1f, 56.45f, b); s.mist = mix(.004f, .012f, go); s.body = mix(.6f, .7f, go);          // milk: the burst passes the splash's rim before it reaches the drop, and there it would only be a blotch under the captions
    s.bowBite = smooth(57.02f, 57.35f, b); });
  steady.init(0, 40, .001); steady.add(0, 40, [](double) { return f3(1.f, .62f, .32f) * 9.f; }); steady.done();
  auto dark = [](MacroView& s) { s.lit = nullptr; s.look.contrast = 1.32f; s.envGain = 2.4f; s.exposure = .65f; s.milk = .006f; s.mist = .005f; s.gloss = 1.8f; };
  const double starts = B(60) - (fall.play.size() - 1) / 60.;          // when the water begins to move; until then it is the frozen crown with all its light, which makes more haze than the formula for moving water: at that moment both have to look the same
  auto falls = [=, this](float u, double t, MacroView& s) { dark(s); s.lit = &steady; s.hall = std::min(clock(t), 4.); s.matter = fall.moment(B(60) - t); const bool moves = t >= starts; if (moves) s.water = &fall; const float clear = smooth(.06f, .23f, u); s.milk = mix(.16f, moves ? .03f : .013f, clear); s.mist = mix(.012f, moves ? .006f : .0018f, clear); s.body = .7f; s.envGain *= smooth(0, .12f, u) * mix(1.f, 1.2f, smooth(.60f, .88f, u)); s.gloss = 3;          // while the hall is still dark the water glows a little; then it is clear glass, and the hall stands in every drop, brighter in its mirrors than it is, so that the edges show
    s.bowMist = BOWMIST * fades(rainbow(s, t)); s.pure = .8f; s.bowBite = 1; s.bowMilk = 0; s.fell = float(4.905 * std::pow(s.matter - HERO, 2));          // the drop falls with the others
    const float in = smoother(58.f, 58.8f, float(mus::bars(t))); look(s, mix(WIDE, mix(f3(24, 9, 84), f3(16, 6, 66), u), in), mix(WIDEAT, mix(f3(0, 15, 0), f3(0, 9, 0), u), in), mix(WIDEFOV, 34.f, in), .8f, f3(3, 14, 22)); };
  // 60 the second drop has hit the lamp: a crater opens with its light in the wall, is deepest with the blow on 60.375, closes and throws a jet; the light rides in its tip and then in the drop that lets go on 61.0. TIME comes back meanwhile.
  // We look into the crater, sink to the water's level while it closes, and follow the drop from below, until it hangs before the well's mouth and the light in it goes out: the next picture (cistern.cpp) begins with this frame
  auto matter = [&R, nR, B](double t) { const double x = std::min((t - B(62)) * 60 + nR - 1, nR - 1.001); const int i = std::max(int(x), 0); return R[i].time + (R[i + 1].time - R[i].time) * (x - i); };
  auto rises = [=, this](float u, double t, MacroView& s) {
    dark(s); s.lit = &steady; s.water = &rise; s.matter = matter(t); { const double x = std::min(t, B(62) - .07); s.scale = .1 / std::max(matter(x + .05) - matter(x - .05), 1e-6); } s.hall = 4; const f3 p = rise.lamp[std::max(rise.seq.at(s.matter), rise.seq.at(.055))] * 1000;          // the lamp in the jet, in steps of the meshes, so that the drop stands still in the picture whatever the monitor's rate
    const f3 out(std::cos(.5f), 0, std::sin(.5f)), side(-out.z, 0, out.x), end = out * UNDER.x + side * UNDER.z + f3(0, UNDER.y, 0); const float k = smoother(.42f, 1, u), back = smoother(.11f, .35f, u), stand = mix(9.f, 17.f, back), high = stand + 1.2f * std::log(1 + std::exp((p.y - 27) / 3));          // back: from above and near the camera sinks and draws back, one move, while the crater closes; then it stands, as a high-speed camera does, and the jet shoots through the whole picture, the pool in view until the drop lets go. high: how high it looks; it goes along a little when the jet is in its upper part
    s.with = f3(p.x, high - stand, p.z) * .001f;
    // where the drop stands in the picture of the cut, as tangents; on the way there it moves from the middle to that place
    Cam e; e.pos = end; e.at = end + UNDERDIR; e.up = out; float z = dot(-end, e.fwd()), x1 = dot(-end, e.right()) / z, y1 = dot(-end, e.upv()) / z;
    const float off = mix(62.f, 95.f, back); const f3 aside = side * (5.5f * off / 62);          // off: how far away; aside: not right in the middle of the picture
    f3 pos = mix(out * off + f3(0, mix(29.f, 20.f, back) + .3f * (high - stand), 0) + aside, p + end, k), d = mix(f3(0, mix(6 * (1 - smoother(0, .3f, u)), high, back), 0) + aside, p, k) - pos; Cam& c = s.cam; c.up = norm(mix(f3(0, 1, 0), out, k)); c.pos = pos; f3 f = norm(d); for (int i = 0; i < 8; i++) { c.at = pos + f; f = norm(d / dot(d, f) - c.right() * (x1 * k) - c.upv() * (y1 * k)); }
    const float jet = smooth(.29f, .37f, u); s.envGain *= mix(2.f, 1.f, smooth(.42f, .52f, u)); s.mist = mix(.065f, .005f, jet); s.milk = mix(.05f, .006f, jet); s.halo = 1 - smooth(.45f, .6f, u); s.srcR = mix(.0004f, .00022f, jet); s.srcGain = mix(8e3f, 5e3f, jet); s.look.glare = mix(.035f, .017f, jet);          // the open crater is about the water, the jet about the lamp: a small one in clear water, and a narrow cold light that only the jet's and the drop's skin mirrors, one silver line
    const float skin = 1 - smooth(.62f, .84f, u); s.gloss = mix(1.f, 2.4f, skin); s.strip = {std::cos(1.75f), std::sin(1.75f), .07f, 15 * smooth(.3f, .38f, u) * skin};
    f3 upward = c.up; look(s, pos, pos + f * 30, mix(34.f, 66.f, k), mix(mix(.9f, 2.f, jet) * off / 62, .4f, k), mix(f3(0, 0, 0), p, smooth(.3f, .36f, u))); s.cam.up = upward;
    s.play = &ember; s.needle = std::max((u - .70f) / .26f, 0.f); s.envGain *= mix(1.f, .5f, smooth(.6f, .78f, u)) * mix(1.f, .3f, smooth(.76f, .95f, u)); s.sky = mix(s.sky, f3(143, 175, 212), smooth(.55f, .95f, u)) * (mix(.3f, 1.f, jet) * std::exp(mix(0.f, -7.4f, smooth(.45f, .9f, u)))); };          // the disc ends as the next picture shows it
  // One shot from 58 to 62: from TURN on the camera goes up and round the falling water in one long arc, past bar 60, to where it looks into the crater (STAND). Meanwhile another drop comes down, as big as the first and on the same spot; on 60.0 it touches the water
  static constexpr float TURN = 59.4f, STAND = 60.6f;
  auto arc = [=](double t, MacroView& s, const MacroView& a, const MacroView& z) { const float at = float(mus::bars(t)), go = smoother(TURN, STAND, at), lit = smoother(59.5f, 60.4f, at); s.cam = swoop(a.cam, z.cam, {0, 0, 0}, go, go, go, 0); s.cam.up = {0, 1, 0}; const float greet = smoother(59.5f, 59.8f, at) * (1 - smoother(59.84f, 60.12f, at)); s.cam.at.y += .003f * greet; s.cam.fov += 4 * greet;          // it looks up to the drop and comes down with it
    s.sky = mix(a.sky, z.sky, lit); s.look.glare = mix(a.look.glare, z.look.glare, lit); for (auto q : {&MacroView::envGain, &MacroView::mist, &MacroView::milk, &MacroView::gloss, &MacroView::body, &MacroView::pure, &MacroView::srcR, &MacroView::srcGain, &MacroView::halo}) s.*q = mix(a.*q, z.*q, lit); };
  const float axis = fall.lamp.back().y - .001f; const double ends = F[nF - 1].time;          // where the water stands on the axis when the crown has fallen
  add(58, 60, [=](float u, double t, MacroView& s) { MacroView z = s; falls(u, t, s); if (mus::bars(t) < TURN) return; rises(0, B(60), z); arc(t, s, MacroView(s), z); const float left = float(ends - s.matter); s.falls = {0, axis + GAP + BIG + left * float(INTO) - 4.905f * left * left, 0, BIG}; });
  add(60, 62, [=](float u, double t, MacroView& s) { MacroView a = s; rises(u, t, s); if (mus::bars(t) >= STAND) return; falls(float(mus::bars(t) - 58) / 2, t, a); arc(t, s, a, MacroView(s)); });
}
static const Crown::Shot& shotAt(const std::vector<Crown::Shot>& all, double b) { for (auto& q : all) if (b >= q.b0 && b < q.b1) return q; return all.back(); }
static Crown::MacroView shotView(const Crown::Shot& s, double t) { Crown::MacroView o; double u = (mus::bars(t) - s.b0) / (s.b1 - s.b0); s.f(std::min(std::max(u, 0.), 1.), t, o); return o; }
Crown::MacroView Crown::at(double t) { return shotView(shotAt(shots, mus::bars(t)), t); }
void Crown::around(Frame& f, double at, const Groove& lit) {
  if (envAt == at) return; View v; v.cam.pos = {0, .02f, 0}; v.cam.at = {0, 1, 0.01f}; v.srcY = .035f; v.needle = at; v.needle0 = at - f.shutter; v.echo = 3; Params p; hall->prepare(f, v, lit, p); project(f, v, p); u64 pa = hall->put(f, p);
  struct { u64 b; int dst, n, rays; } pc = {pa, env.u[0], ENV, at == mus::bar(49.5) ? 8 : 1}; runPx(f.c, comp("cistern/crown_env.comp"), pc, ENV, ENV); genMips(f.c, env); envAt = at; stamp(f.c, "hall seen from the crown");
}
void Crown::render(Frame& f, const Groove& hg) {
  const Shot& s = shotAt(shots, mus::bars(f.t)); MacroView q = shotView(s, f.t); const double back = q.water ? 1 / 60. : f.shutter; MacroView q0 = shotView(s, f.t - back);          // back: moving water goes in steps, so the motion over a whole step is taken, and of it the shutter's share
  if (const char* e = gpu::hook("CAM")) { sscanf(e, "%f,%f,%f,%f,%f,%f,%f", &q.cam.pos.x, &q.cam.pos.y, &q.cam.pos.z, &q.cam.at.x, &q.cam.at.y, &q.cam.at.z, &q.cam.fov); q.cam.pos = q.cam.pos * .001f; q.cam.at = q.cam.at * .001f; q0.cam = q.cam; }      // millimetres
  if (const char* e = gpu::hook("CAMS")) { static int k = 0; std::string l = e; for (int i = 0; i < k && l.find(';') != std::string::npos; i++) l = l.substr(l.find(';') + 1); k++; q.cam.lens = 0; q.cam.focus = 0; sscanf(l.c_str(), "%f,%f,%f,%f,%f,%f,%f,%f,%f", &q.cam.pos.x, &q.cam.pos.y, &q.cam.pos.z, &q.cam.at.x, &q.cam.at.y, &q.cam.at.z, &q.cam.fov, &q.cam.lens, &q.cam.focus); q.cam.pos = q.cam.pos * .001f; q.cam.at = q.cam.at * .001f; q.cam.lens *= .001f; q.cam.focus *= .001f; q0.cam = q.cam; }      // scouting: one camera per frame
  auto ov = [](const char* n, float& v) { if (const char* e = gpu::hook(n)) v = float(atof(e)); }; ov("EXPO", q.exposure); ov("MIST", q.mist); ov("MILK", q.milk); ov("BITE", q.bite); ov("ECHO", q.echo); ov("ENVG", q.envGain); ov("PHASE", q.phase); ov("FALL", q.falloff); ov("SRCG", q.srcGain); ov("SRCR", q.srcR); ov("SILK", q.silk); ov("COLD", q.cold); ov("SKIN", q.skin); ov("PURE", q.pure); ov("BODY", q.body); ov("GLOSS", q.gloss); ov("STRIPW", q.strip.z); ov("STRIP", q.strip.w); if (const char* e = gpu::hook("STRIPA")) q.strip.x = std::cos(float(atof(e))), q.strip.y = std::sin(float(atof(e))); ov("SATU", q.look.saturation); ov("CONT", q.look.contrast); ov("GLARE", q.look.glare); ov("BOWMILK", q.bowMilk); if (const char* e = gpu::hook("SKY")) q.sky = f3(.55f, .75f, 1.f) * float(atof(e)); ov("BOWMIST", q.bowMist); ov("LENS", q.cam.lens); ov("FOCUS", q.cam.focus);      // for exploring
  if (q.water == &fall) rise.ahead(); if (q.water) { q.water->build(f.c, f.slot, q.matter); stamp(f.c, "water mesh"); } const f3 L = q.water ? q.water->lamp[q.water->shown] : heroL;
  around(f, q.hall, q.lit ? *q.lit : hg);            // the hall around the crown, as its late light shows it
  const Groove& gr = q.play ? *q.play : groove; double rate = lightRate(q.clock > 0 ? q.clock : q.scale), mv = q.needle - q0.needle; wave.update(f.c, f.slot, gr, q.needle - .5 * mv, mv, rate, .3f); if (q.bow && q.bowMilk + q.bowMist > 0) bowWave.update(f.c, f.slot, burst, q.needle - .5 * mv, mv, rate, .3f);
  const Cam& c = q.cam; Macro m{}; m.pos = c.pos; m.fwd = c.fwd(); m.right = c.right(); m.up = c.upv(); m.ty = std::tan(c.fov * kPi / 360); m.tx = m.ty * f.w / f.h; m.L = L; m.box = q.water ? q.water->box() : heroBox; m.wave = ref(wave); m.bowWave = ref(bowWave); m.cv = q.water ? q.water->v.a : hero.v.a; m.ci = q.water ? q.water->i.a : hero.i.a; m.lo = {-DX * CELL / 2, -.0116f, -DZ * CELL / 2}; m.cell = CELL; m.dim[0] = DX; m.dim[1] = DY; m.dim[2] = DZ; m.tlas = q.water ? q.water->ts.as.idx : ts.as.idx;
  m.light = q.water ? -1 : light.s; m.path = path.s; m.light2 = light2.s; m.path2 = path2.s; m.air = air.s; m.env = env.s; m.noise = hall->noise.s; m.w = f.w; m.h = f.h; m.frame = int(f.t * 60) + (gpu::hook("NOISE") ? atoi(gpu::hook("NOISE")) : 0); m.show = gpu::hook("AASHOW") != nullptr; m.mist = q.mist; m.milk = q.milk; m.bite = q.bite; m.srcR = q.srcR; m.srcGain = q.srcGain; m.exposure = q.exposure; m.envGain = q.envGain; m.phase = q.phase; m.echo = q.echo; m.falloff = q.falloff; { size_t i = 0; while (i < gr.e.size() && gr.e[i].x + gr.e[i].z <= 0) i++; m.lit = float(std::max((q.needle - (gr.x0 + i * gr.dx)) * rate, 0.)); } if (q.bow) m.ball = {ball.x, ball.y - q.fell, ball.z, ballR}; m.bow = bow.tab.s; m.bowMilk = q.bowMilk; m.bowMist = q.bowMist; m.bowBite = q.bowBite; m.bowNear = q.bowNear; m.bowFar = q.bowFar; m.sky = q.sky; m.glint = q.glint; m.silk = q.silk; m.hue = {mix(1.f, .66f, q.cold), mix(1.f, .92f, q.cold), mix(1.f, 1.30f, q.cold), mix(1.f, .40f, q.cold)}; m.skin = {q.skin, .0004f}; m.pure = q.pure; m.body = q.body; m.gloss = q.gloss; m.strip = q.strip; for (int i = 0; i < 3; i++) m.lamp[i] = q.lamp[i]; m.lampSize = q.lampSize; m.falls = q.falls; m.halo = q.halo; m.lens = {c.lens, 1 / (c.focus > 0 ? c.focus : len(c.at - c.pos))}; float D = len(c.pos - f3(0, .01f, 0)); m.near = std::max(D - .065f, .001f); m.far = D + .065f; m.envBlur = std::max(q.far, c.lens > 0 ? c.lens / (c.focus > 0 ? c.focus : len(c.at - c.pos)) * .5f : 1e-3f);
  static_assert(sizeof m <= 512); memcpy((u8*)mp.p + 512 * f.slot, &m, sizeof m); struct { u64 b; int hdr, depth, id; u64 list; } pc = {mp.a + 512 * u64(f.slot), f.hdr.u[0], f.depth.u[0], aa.id.u[0], aa.list.a};
  struct { u64 b; int dst; } ap = {pc.b, air.u[0]}; if (!q.water) { runPx(f.c, comp("cistern/crown_air.comp"), ap, air.w, air.hgt); barrier(f.c); stamp(f.c, "crown mist"); }
  f.apart = true; if (q.bow && q.bowMist > 0) { ap.dst = over.u[0]; runPx(f.c, comp("cistern/crown_bow.comp"), ap, over.w, over.hgt); f.over = over; stamp(f.c, "rainbow"); }
  aa.begin(f.c); runPx(f.c, comp("cistern/crown.comp"), pc, f.w, f.h); barrier(f.c); stamp(f.c, "crown"); aa.find(f.c, f.hdr, q.exposure * q.fine); aa.more(f.c, comp("cistern/crown_edge.comp"), pc); barrier(f.c); stamp(f.c, "crown edges");
  if (hall->counter.h) { static double last = -1; if (last >= 0) fprintf(stderr, "b%.2f: %.1f %% of the pixels refined\n", mus::bars(last), 100. * ((u32*)hall->counter.p)[3] / f.w / f.h); last = f.t; VkBufferCopy r{0, 0, 16}; vkCmdCopyBuffer(f.c, aa.list.h, hall->counter.h, 1, &r); }      // AACOUNT=1, one picture late
  const float part = float(f.shutter / back); f.cam = q.cam; f.cam0 = q0.cam; f.cam0.pos = mix(q.cam.pos, q0.cam.pos + q.with - q0.with, part); f.cam0.at = mix(q.cam.at, q0.cam.at + q.with - q0.with, part); f.cam0.up = mix(q.cam.up, q0.cam.up, part); f.cam0.fov = mix(q.cam.fov, q0.cam.fov, part); f.look = q.look; f.look.exposure = q.exposure; f.look.scale = q.scale;
}
