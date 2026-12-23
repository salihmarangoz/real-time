#include "splash.h"
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#include <filesystem>
using namespace gpu;

// the moments of the simulation (t*) that the water shows, one per snare from 32.0 to 40.0
static const double WHEN[] = {2.1, 3.0, 4.4, 5.9, 7.2, 7.8, 8.4, 9.0, 9.6, 10.2, 11.0, 11.98};
static float DEPTH = .018f, SEEN = .007f; static f4 RIP(.17f, .0030f, .0078f, .4f);          // how deep the lamp is under the crater's floor, for its light and for the eye; the waves on the water (splash_ripple.glsl)

void Splash::load(Hall& h, Crown& c) {
  hall = &h; crown = &c; jumps = {{-1e9, 0}}; for (auto& e : mus::events("snare")) if (e.t > mus::bar(32) && e.t < mus::bar(40) && jumps.size() < std::size(WHEN)) jumps.push_back({e.t, int(jumps.size())}); const int n = int(std::size(WHEN));
  if (const char* e = hook("LAMP")) DEPTH = atof(e); if (const char* e = hook("SEEN")) SEEN = atof(e); if (const char* e = hook("RIP")) sscanf(e, "%f,%f,%f,%f", &RIP.x, &RIP.y, &RIP.z, &RIP.w);
  std::string id; for (int i = 0; i < n; i++) id += std::to_string(WHEN[i]) + " "; id += std::to_string(DEPTH) + " " + std::to_string(RIP.x) + " " + std::to_string(RIP.y) + " " + std::to_string(RIP.z) + " " + std::to_string(RIP.w);
  const std::string fineBin = cache(4096, FINE, id), bin = cache(2048, n, id); const bool all = !std::filesystem::exists(fineBin) || !std::filesystem::exists(bin) || hook("REBAKE");
  auto near = [&](int i) { if (!i || i >= int(jumps.size())) return false; const double a = mus::bars(jumps[i].t), b = i + 1 < int(jumps.size()) ? mus::bars(jumps[i + 1].t) : 40; return a < 37 || (a < 39 && b > 38); };          // is it seen itself? Of the others only the light is needed; the first one is a few pixels wide, there the second one stands in
  for (int i = 0; i < n; i++) {
    State s; states.push_back(s); if (!all && !near(i)) continue;
    const Mesh m = waterFrame(c.fall.seq, c.fall.seq.at(WHEN[i] * Crown::unit() + 1e-7)); s.m = Crown::upload(m); s.lamp = {0, std::min(floorAt0(m), -.0025f) - DEPTH, 0};          // min: a drop may be flying over the crater
    for (auto& p : m.p) { s.box = std::max(s.box, p.z); if (p.y > .0015f) { s.lo = {std::min(s.lo.x, p.x), 0, std::min(s.lo.z, p.z)}; s.hi = {std::max(s.hi.x, p.x), std::max(s.hi.y, p.y), std::max(s.hi.z, p.z)}; } } s.box *= .9999f; s.lo.y = -.004f;
    s.ts = tlas(1); Inst in; in.blas = s.m.as.a; const float one[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}; memcpy(in.m, one, 48); now([&](VkCommandBuffer c) { build(c, s.ts, {in}); }); states.back() = s; }
  maps(fine, 4096, FINE, 0, fineBin); maps(gobo, 2048, n, FINE - 1, bin); if (all) for (int i = 0; i < n; i++) if (!near(i)) Crown::drop(states[i].m);
  env = image2(ENV, ENV, VK_FORMAT_R16G16B16A16_SFLOAT, 9); par = buffer(512, UPLOAD); when = image2(Wave::N, 1, VK_FORMAT_R32G32B32A32_SFLOAT); whenUp = buffer(16ull * Wave::N * 2, UPLOAD);
  emission(); script();
}

std::string Splash::cache(int res, int n, const std::string& id) { char name[80]; snprintf(name, sizeof name, "cistern/splash_gobo2_%d_%d_%016zx.bin", res, n, std::hash<std::string>{}(id)); return assetPath(name); }
void Splash::maps(Img& to, int res, int n, int first, const std::string& file) {          // from shape `first` on
  ImgDesc d; d.w = d.h = res; d.layers = n - first; d.mips = MIPS; d.f = VK_FORMAT_BC6H_UFLOAT_BLOCK; to = image(d); if (!std::filesystem::exists(file) || hook("REBAKE")) bake(file, res, n);
  FILE* f = fopen(file.c_str(), "rb"); std::vector<u8> px(size_t(res) * res); for (int s = 0; f && s < n; s++) for (int m = 0; m < MIPS; m++) { size_t b = size_t(res >> m) * (res >> m); if (s < first) fseek(f, long(b), SEEK_CUR); else if (fread(px.data(), 1, b, f) == b) write(to, px.data(), b, s - first, m); } if (f) fclose(f);
}
// What each shape does to the lamp's light, as Crown::bake does it for bars 40-48, but from under water and through its waves: so all of the light is bent
void Splash::bake(const std::string& cache, int res, int n) {
  std::vector<f4> spec = spectrum(6); Buf sb = buffer(spec), pack = buffer(u64(res) * res); ImgDesc d; d.w = d.h = res; d.layers = 3; d.f = VK_FORMAT_R32_SFLOAT; Img acc = image(d), val = image2(res, res, VK_FORMAT_R32G32B32A32_SFLOAT, MIPS); std::string part = cache + ".part" + std::to_string(getpid()); FILE* f = fopen(part.c_str(), "wb"); std::vector<u8> px(pack.size); const char* only = hook("ONLY");
  for (int j = 0; j < n; j++) {
    const State& s = states[j]; now([&](VkCommandBuffer c) { clear(c, acc); });
    struct { u64 cv, ci, spec; f3 L; float box; int tlas, acc, n, res, refl; float nRed, nViolet, open; int wet; f4 rip; int row; } pc = {s.m.v.a, s.m.i.a, sb.a, s.lamp, s.box, s.ts.as.idx, acc.u[0], 0, res, 0, waterN(NM_RED), waterN(NM_VIOLET), 1, 1, RIP, 0};
    if (!only || atoi(only) == j) for (int k = 0; k <= 3; k++) { pc.refl = k; pc.n = k ? 2048 : 8192; const int groups = (pc.n + 7) / 7, piece = 128; for (pc.row = 0; pc.row < groups; pc.row += piece) now([&](VkCommandBuffer c) { run(c, comp("cistern/splash_bake.comp"), pc, groups, std::min(piece, groups - pc.row)); }); }
    struct { u64 buf; int src, dst, n, mode; } st = {pack.a, acc.u[0], val.u[0], res, 0}; now([&](VkCommandBuffer c) { runPx(c, comp("cistern/crown_store.comp"), st, res, res); barrier(c); genMips(c, val); });
    st.mode = 1; for (int l = 0; l < MIPS; l++) { st.src = val.u[l]; st.n = res >> l; now([&](VkCommandBuffer c) { runPx(c, comp("cistern/crown_store.comp"), st, st.n / 4, st.n / 4); }); size_t b = size_t(st.n) * st.n; read(pack, px.data(), b); if (f) fwrite(px.data(), 1, b, f); }
    fprintf(stderr, "splash: shape %d, %d\n", j, res);
  }
  if (f) { fclose(f); std::filesystem::rename(part, cache); } free(sb); free(pack); free(acc); free(val);
}

// 39: the tape is scratched, and with it the light. Where its front is, in metres from the lamp: out for a beat at its own speed, then back and out with every stroke, further each time; on the last beat it is at the walls
static float scratch(double b) { return track(b - 39, {{0, 0}, {.25f, 9.9f}, {.375f, 6.5f}, {.5625f, 17}, {.6875f, 11}, {.8125f, 24}, {1, 37}}); }

// What the lamp plays: nothing before it falls into the water. Every note has the same shape: a white front, as thin as one picture's way of light, a golden wake that goes red, then the dark. Kicks and syllables are warm, a snare is white
void Splash::emission() {
  auto B = [](double b) { return mus::bar(b); }; const f3 white(1.f, .95f, .88f), gold(1.f, .80f, .54f), ivory(1.f, .89f, .73f), ember(1.f, .42f, .15f); light.init(B(31), B(41));
  auto note = [&](double t, double dur, float front, float wake, f3 c) { const bool below = t < B(38), up = t > B(38.45);          // on the way up from the splash: thin bright rings of gold with dark between them
    if (up) { front *= 2.6f; wake *= .25f; c = gold; } light.add(t, t + dur, [=](double x) { const float s = float(x - t), a = std::pow(std::max(1 - s / float(dur), 0.f), 2.2f); return c * (front * std::exp(-s / .013f)) + mix(below ? ember : gold, below || up ? gold : ivory, std::pow(a, .5f)) * (wake * a); }); };
  for (auto& e : mus::events("wob")) if (e.t > B(31.99) && e.t < B(40)) note(e.t, e.dur, 70 * e.vel, 26 * e.vel, white);
  for (auto& e : mus::events("kick")) if (e.t > B(32.1) && e.t < B(40)) note(e.t, .22, 50 * e.vel, 9 * e.vel, white);
  for (auto& j : jumps) if (j.t > 0) note(j.t, .34, 120, 14, f3(.92f, .97f, 1.f));
  // 39: a new star. A ring for every bay, and with every stroke outwards another shape
  last.init(B(38), B(41)); const double rate = lightRate(13e6); const int n = int(jumps.size()); lastJumps = jumps; for (Jump j : {Jump{B(39), n - 2}, {B(39) + 6.6 / rate, n - 1}, {B(39) + scratch(39.5) / rate, n - 3}, {B(39) + 24 / rate, n - 4}}) lastJumps.push_back(j); last.flash(B(39), white * 330.f, .001, .03, .03);
  for (int i = 0; i < 8; i++) { const double t = B(39) + i * 4.93 / rate, d = 4.6 / rate; const float k = i % 2 ? .55f : 1; last.add(t, t + d, [=](double x) { const float s = float(x - t), a = std::pow(std::max(1 - s / float(d), 0.f), 2.2f); return white * (90 * k * std::exp(-s / .013f)) + gold * (24 * k * a); }); } last.done();
  light.add(B(37), B(37.5), [&](double x) { return gold * float(9 * std::exp(-(x - B(37)) / .9)); });          // the carved column is never without light
  light.flash(B(32), white * 330.f, .001, .035, .035); light.flash(B(32), gold * 14.f, .001, .08, .30); light.add(B(32), B(41), [&](double) { return ember * .5f; }); if (hook("HOLD")) { light.e.assign(light.e.size(), white * 14.f); } light.done();
}

// 39.0: a cut in the light, not in the hall. What left the lamp before is still on its way out there: at first as gold and as bright as in the last picture before the star, then it fades and turns cold, a faint light that shows the hall around the star
Groove Splash::star(double b) const {
  Groove g = last; const float k = smooth(39.34f, 39.02f, float(b)); const double at = mus::bar(39), rate = lightRate(13e6);
  for (size_t i = 0; g.x0 + i * g.dx < at; i++) { const double x = g.x0 + i * g.dx; const float r = std::max(float((at - x) * rate), 1.f); g.e[i] = mix(f3(.55f, .75f, 1.f) * 1.3f, light.mean(x, x + g.dx) * (1.3f * std::pow(r, .62f - 1.05f)), k); }          // .62, 1.05: how light falls off after 39.0 and before it; the exposure sinks there, too
  g.done(); return g;
}

// ---- the pictures
void Splash::script() {
  auto add = [&](double b0, double b1, std::function<void(float, double, View&, Close&)> f) { shots.push_back({b0, b1, [=](float u, double t, View& s, Close& w) { s.srcY = .035f; s.srcGain = 0; s.fog = .006f; s.exposure = 9; s.echo = .14f; s.waves = .15f; s.look.contrast = 1.3f; s.look.saturation = .9f; f(u, t, s, w); }}); };
  // light leaves the lamp early so that the front meets something m metres away exactly on the beat
  auto early = [](View& s, float m) { s.needle += m / lightRate(s.scale); };
  // 32-36 one take: from the frame in which the lamp fell down to the splash, twice as near with every beat, and half around it. How far, how high, from where; how far up it looks. From afar the lamp is a spark (hit)
  add(32, 36, [=, this](float u, double t, View& s, Close& w) {
    const float b = float(mus::bars(t)) - 32, k = track(b, {{-.1f, 0}, {0, 0}, {.25f, .115f}, {1.75f, .915f}, {2.05f, 1}, {4.1f, 1}}), in = smooth(.35f, 1, k), D = std::exp(mix(std::log(14.6f), std::log(.056f), k)), y = std::exp(mix(std::log(.45f), std::log(.0105f), k)), a = kPi + 3.0f * smoother(1.45f, 4.5f, b) - .12f * smooth(0, 1, b), p = mix(.0068f, .40f, smooth(.05f, .95f, k)) + .08f * smooth(2.2f, 3.8f, b);
    s.cam.pos = {D * std::cos(a), y, D * std::sin(a)}; s.cam.at = s.cam.pos + f3(-std::cos(a) * std::cos(p), std::sin(p), -std::sin(a) * std::cos(p)); s.cam.fov = mix(66.f, 76.f, in);
    early(s, 1.6f * smooth(1, 0, b)); s.falloff = mix(.6f, 1.05f, smooth(.1f, .9f, b));
    s.exposure = 9 + 14 * std::exp(-float(t - mus::bar(32)) / .13f) + 5 * smooth(.2f, .4f, b) * smooth(1.6f, 1.1f, b); s.fog = b > 2.05f ? 0 : mix(mix(.0036f, .006f, smooth(.1f, .5f, b)), .0002f, in); w.lamp = .2f; w.radius = .0006f; w.milk = .5f; w.lens.z = .95f; w.hit = 2.2e4f * std::exp(-float(t - mus::bar(32)) / .05f) + 45 * std::sqrt(light.mean(t - .01, t).y) * (.4f + .6f * smooth(1.f, .45f, b)) * smooth(1.4f, 1.05f, b); if (w.hit < 1) w.hit = 0; s.look.glare = mix(.08f, .05f, k); });
  // 36 from inside the splash straight up: its rim, and what its light draws on the vaults
  add(36, 37, [=](float u, double t, View& s, Close& w) { const float a = .4f + .7f * u; s.cam.pos = {.006f, .0015f + .010f * u * u, .004f}; s.cam.at = s.cam.pos + f3(-.16f, 1, .10f); s.cam.up = {std::cos(a), 0, std::sin(a)}; s.cam.fov = 100; s.fog = 0; s.exposure = 11; w.lamp = .12f; w.lens = {3, .97f, 1.2f, .35f}; });
  // 37 the Column of Tears: the bow at the edge of the light climbs it with every snare
  add(37, 38, [=](float u, double t, View& s, Close& w) { s.cam.pos = {5.95f, 2.35f + .3f * u, 3.35f}; s.cam.at = {7.30f, 3.30f + .3f * u, 2.50f}; s.cam.fov = 60; s.exposure = 24; s.fog = .002f; early(s, 7.9f); w.on = false; w.lens.z = .95f; });
  // 38-40 the way back: straight up from the splash until the whole hall lies below, cut open at the springing of its vaults
  add(38, 40, [=, this](float u, double t, View& s, Close& w) {
    const double b = mus::bars(t); const float l = track(b - 38, {{0, -2.35f}, {.4f, -2.1f}, {.61f, .3f}, {.78f, 1.85f}, {1, 2.6f}, {1.25f, 3.45f}, {1.55f, 4.f}, {2, 4.39f}}), a = 1.1f - .6f * u; s.cam.pos = {0, std::exp(l), 0}; s.cam.at = {0, 0, 0}; s.cam.up = {std::sin(a), 0, -std::cos(a)}; s.cam.fov = 40; s.open = true;          // l: logarithm of the height
    s.exposure = b < 39 ? track(l, {{-2.4f, 4.5f}, {-1, 15}, {.5f, 60}, {2, 66}, {2.6f, 42}}) : track(l, {{2.6f, 25}, {3.45f, 11}, {4.1f, 29}, {4.4f, 80}}); s.fog = l < -2 ? 0 : std::exp(track(l, {{-2, -12}, {-1, -7.f}, {2, -6.3f}, {2.6f, -4.6f}, {4.4f, -3.3f}})); w.lamp = .12f; w.milk = .25f; w.lens.w = smooth(38.4f, 38.5f, float(b)); if (b < 39) { s.look.saturation = mix(.9f, 1.12f, smooth(38.45f, 38.58f, float(b))); w.hit = 16 * std::sqrt(light.mean(t - .01, t).y) * smooth(38.5f, 38.6f, float(b)); }          // seen from above the lamp is a star again, and gold: at 39 the light turns cold
    if (b >= 39) { s.needle = mus::bar(39) + scratch(b) / lightRate(s.scale); s.falloff = .62f; s.echo = .5f; s.look.saturation = mix(1.12f, .9f, smooth(39, 39.35f, float(b))); w.lens.x = 2.8f; w.hit = 1.5e4f * std::exp(-float(t - mus::bar(39)) / .04f); if (w.hit < 1) w.hit = 0; } });
}
// which shape light of which age has gone through: a new one spreads at the speed of light inside the old one (as Crown::project)
void Splash::project(Frame& f, const View& q, const std::vector<Jump>& js, Params& p) {
  const bool near = mus::bars(f.t) < 36; const int first = near ? 0 : FINE - 1, most = near ? FINE - 1 : int(std::size(WHEN)) - FINE; auto layer = [&](int k) { return float(std::clamp(js[std::max(k, 0)].state - first, 0, most)); }; p.gobo = near ? fine.s : gobo.s;          // up to 36 one sees the lines from close by
  const double rate = lightRate(q.scale), mv = std::max(std::abs(q.needle - q.needle0), 1e-6); f4* o = (f4*)((u8*)whenUp.p + 16ull * Wave::N * f.slot);
  for (int i = 0; i < Wave::N; i++) { const double x = q.needle - i / double(p.wave.inv) / rate; int k = int(js.size()) - 1; while (k > 0 && js[k].t > x) k--; o[i] = f4(layer(k), layer(k - 1), k ? float(std::min((x - js[k].t) / mv, 1.)) : 1, 0); }
  VkBufferImageCopy r{}; r.bufferOffset = 16ull * Wave::N * f.slot; r.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; r.imageExtent = {u32(Wave::N), 1, 1}; vkCmdCopyBufferToImage(f.c, whenUp.h, when.h, VK_IMAGE_LAYOUT_GENERAL, 1, &r); barrier(f.c); p.goboDelay = when.s;
}
void Splash::render(Frame& f) {
  VkCommandBuffer c = f.c; const double b = mus::bars(f.t); const Shot* s = &shots.back(); for (auto& q : shots) if (b >= q.b0 && b < q.b1) { s = &q; break; }
  Close w; auto at = [&](double t) { View o; o.needle = mus::needle(t); w = {}; s->f(float(std::min(std::max((mus::bars(t) - s->b0) / (s->b1 - s->b0), 0.), 1.)), t, o, w); return o; };
  View q0 = at(f.t - f.shutter), q = at(f.t); q.cam0 = q0.cam; q.needle0 = q0.needle; if (std::abs(q.needle - q.needle0) > 3 * f.shutter) q.needle0 = q.needle - f.shutter;      // as in Cistern::render: the tape has jumped while the shutter was open
  if (const char* e = hook("CAM")) { sscanf(e, "%f,%f,%f,%f,%f,%f,%f", &q.cam.pos.x, &q.cam.pos.y, &q.cam.pos.z, &q.cam.at.x, &q.cam.at.y, &q.cam.at.z, &q.cam.fov); q.cam0 = q.cam; w.on = hook("NOCROWN") == nullptr; }
  auto ov = [](const char* n, float& v) { if (const char* e = hook(n)) v = float(atof(e)); }; ov("EXPO", q.exposure); ov("ECHO", q.echo); ov("FOG", q.fog); ov("MILK", w.milk); ov("RIM", w.rim); ov("HIT", w.hit); ov("LENSP", w.lens.x); ov("LENSG", w.lens.y); ov("LENSC", w.lens.z); ov("LAMPG", w.lamp); ov("LAMPR", w.radius); ov("GLARE", q.look.glare); ov("CONT", q.look.contrast); ov("SATU", q.look.saturation); ov("WAVES", q.waves);
  const bool end = b >= 39 && b < 40; const auto& js = end ? lastJumps : jumps; Params p; hall->prepare(f, q, end ? star(b) : light, p); project(f, q, js, p); p.lens = w.lens; if (q.fog <= 0) p.mistTex = -1; const u64 pa = hall->put(f, p);
  if (w.on) { struct { u64 b; int dst, n, rays; } pc = {pa, env.u[0], ENV, 1}; runPx(c, comp("cistern/crown_env.comp"), pc, ENV, ENV); genMips(c, env); stamp(c, "hall seen from the splash"); }
  int j = int(js.size()) - 1; while (j > 0 && js[j].t > q.needle) j--; int k = std::max(js[j].state, 1); while (!states[k].m.nt) k--; const State& S = states[k];
  Water o{S.m.v.a, S.m.i.a, S.lamp + f3(0, DEPTH - SEEN, 0), S.box, S.lo, S.hi, S.ts.as.idx, w.on ? env.s : -1, w.radius, w.lamp * 4e3f, w.milk * .02f, w.gloss, w.rim * .035f, w.hit, RIP}; static_assert(sizeof o <= 256); memcpy((u8*)par.p + 256 * f.slot, &o, sizeof o);
  Aa& aa = hall->aa; struct { u64 b; int hdr, depth, id; u64 list, more; } pc = {pa, f.hdr.u[0], f.depth.u[0], aa.id.u[0], aa.list.a, par.a + 256 * f.slot}; struct { u64 b; int dst; } mc = {pa, hall->mist.u[0]};
  if (q.fog > 0) runPx(c, comp("cistern/splash_mist.comp"), mc, (f.w + 1) / 2, (f.h + 1) / 2); aa.begin(c); barrier(c); stamp(c, "mist"); runPx(c, comp("cistern/splash.comp"), pc, f.w, f.h); barrier(c); stamp(c, "hall and splash");
  aa.find(c, f.hdr, q.exposure, .24f, .06f); aa.more(c, comp("cistern/splash_edge.comp"), pc); barrier(c); stamp(c, "edges");
  f.cam = q.cam; f.cam0 = q.cam0; f.look = q.look; f.look.exposure = q.exposure; f.look.scale = q.scale;
}
