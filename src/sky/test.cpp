// A stage to look at the sky without the city: the sea, a black skyline of boxes, and the shots the module must be able to
// deliver. SKYTEST=NAME ./build/rt ... shows it instead of the city; every shot starts at bar 64.
#include "sky.h"
#include "../core/aa.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
using namespace gpu;

namespace {
struct Setup { Cam cam; double scale = 1e5; sky::Now now; float exposure = 1, blur = 1; };      // blur: share of the camera's motion that the open shutter sees
struct Test : World {
  sky::Sky sky; Aa aa; Groove groove, slow, hits, sheet; std::map<std::string, std::function<void(double, Setup&)>> shots; std::string name; int hagia, deep, galata, gorge, crown, pillar, far1, far2, scout = 0, spark[5], four[4], many[4]; std::vector<int> tries;
  void load() override {
    name = gpu::hook("SKYTEST"); if (name == "cave") {            // TRY=x,y,z[,length,seed][/x,y,z ...]: sparks, one on each bar, and nothing else to wait for
      sky.vapour(sky::CAVE); std::string e = gpu::hook("TRY") ? gpu::hook("TRY") : "0,3300,-3200"; for (char* q = strtok(e.data(), "/"); q; q = strtok(nullptr, "/")) { float x = 0, y = 0, z = 0, l = 300; int seed = 81; sscanf(q, "%f,%f,%f,%f,%d", &x, &y, &z, &l, &seed); tries.push_back(sky.add({.x = x, .z = z, .seed = u32(seed), .top = y + l, .branches = .6f, .from = y, .in = 0})); }
      sky.load(); aa.init(g.w, g.h); script(); double t0 = mus::bar(64); hits.init(t0 - 1, t0 + 60); hits.flash(t0, {.66f, .74f, 1.f}, .004, .02, .10); hits.done(); return; }
    hagia = sky.add({.x = 60, .z = -30, .seed = 11, .leanX = 60, .leanZ = 90, .finest = 2}); deep = sky.add({.x = -700, .z = 700, .seed = 12, .top = 8200, .from = 4200});
    galata = sky.add({.x = 90, .z = -1980, .seed = 33}); gorge = sky.add({.x = 1500, .z = -3050, .seed = 45, .top = 5400, .branches = .5f, .from = 2500});
    crown = sky.add({.x = 1200, .z = -1000, .seed = 61, .leanX = 2600, .leanZ = -900, .top = 11900, .from = 8600, .cell = 110}); pillar = sky.add({.x = 4200, .z = -5400, .seed = 62, .leanX = -500, .leanZ = 900, .top = 8800, .branches = .8f, .from = 3600, .cell = 100});
    far1 = sky.add({.x = 2600, .z = 2400, .seed = 71, .leanX = 1500, .leanZ = 700, .top = 3400, .from = 1900}); far2 = sky.add({.x = -2200, .z = 4200, .seed = 72, .leanX = -900, .leanZ = 900, .top = 3600, .from = 2000});
    const f3 sp[5] = {{1500, 3350, -3050}, {-500, 3300, -2750}, {-1700, 4150, -3230}, {-500, 3300, -3750}, {-1700, 2500, -3230}}; for (int k = 0; k < 5; k++) spark[k] = sky.add({.x = sp[k].x, .z = sp[k].z, .seed = 81u + k, .top = sp[k].y + 300, .branches = .6f, .from = sp[k].y});
    for (int k = 0; k < 4; k++) { const float r[4] = {5124, 3843, 2562, 1281}, a[4] = {-.10f, .13f, -.21f, .27f}; const u32 sd[4] = {3, 8, 2, 6}; float dx = -.4776f, dz = .8786f, c = std::cos(a[k]), n = std::sin(a[k]); four[k] = sky.add({.x = 1870 + r[k] * (dx * c - dz * n), .z = -3360 + r[k] * (dx * n + dz * c), .seed = sd[k], .leanX = 40, .leanZ = 60}); }
    if (const char* e = gpu::hook("TRY")) { sky::Stroke q{.seed = 81, .branches = .6f}; sscanf(e, "%f,%f,%f,%f,%f,%f", &q.x, &q.z, &q.from, &q.top, &q.leanX, &q.leanZ); scout = sky.add(q); }      // a discharge to try places with: x,z,from,top[,leanX,leanZ]
    if (name == "bolts") { int k = 0; std::string e = gpu::hook("SEEDS") ? gpu::hook("SEEDS") : "1,2,3,4"; for (char* t = strtok(e.data(), ","); t && k < 4; t = strtok(nullptr, ","), k++) many[k] = sky.add({.x = 1500.f - 1000.f * k, .z = 9000, .seed = u32(atoi(t)), .leanX = 90, .leanZ = 60}); }
    sky.load(); aa.init(g.w, g.h); script(); double t0 = mus::bar(64); groove.init(t0 - 2, t0 + 60); sky::returnStroke(groove, t0, .1); groove.done(); slow.init(t0 - 1, t0 + 60); sky::returnStroke(slow, t0, .004096); slow.done();
    hits.init(t0 - 1, t0 + 60); hits.flash(t0, {.66f, .74f, 1.f}, .012, .02, .10); hits.flash(t0 + mus::beat(4), {.66f, .74f, 1.f}, .012, .02, .10); hits.done();
    sheet.init(t0 - 1, t0 + 60); for (double b : {0., 1.5, 2., 5., 7.5}) sheet.flash(t0 + mus::beat(b), {.66f, .74f, 1.f}, .15, .1, .55); sheet.done();
  }
  void script() {
    const double B = mus::beat(1), t0 = mus::bar(64); auto flash = [this](int s, double x, float gain = 1) { sky::Flash f; f.stroke = s; f.groove = &groove; f.x = x; f.gain = gain; return f; };
    auto hit = [=, this](int s, double x, float gain = 1) { auto f = flash(s, x, gain); f.groove = &hits; return f; };
    shots["D"] = [=, this](double t, Setup& s) { s.cam.pos = {1870, 90, -3360}; s.cam.at = {60, 560, -30}; s.cam.fov = 32.27f; s.now.flash = {flash(hagia, t)}; s.now.glowLevel = 6e-6f; s.exposure = 900; };
    shots["tip"] = [=, this](double t, Setup& s) { double u = t - t0; float h = sky::climb(2997.9, u), a = float(2.2 + .5 * u), up = smoother(float(1.1 * B), float(2.6 * B), float(u)); s.cam.pos = sky.at(hagia, h + 90 - 180 * up, 250) + f3(std::cos(a), 0, std::sin(a)) * 170; s.cam.at = mix(sky.at(hagia, h - 80, 140), sky.at(hagia, h + 40, 250), up); s.cam.fov = 51.5f;
      s.now.flash = {flash(hagia, t)}; s.now.channel = .08f; s.now.rain = .6f; s.blur = .08f; s.exposure = float(600 * std::exp(2.2 * std::max(0., std::min(1., u / B - 2.7)))); };
    shots["base"] = [=, this](double t, Setup& s) { s.cam.pos = {900, 60, -1500}; s.cam.at = {-300, 1100, 500}; s.cam.fov = 62; s.now.flash = {flash(hagia, t)}; s.now.glowLevel = 6e-6f; s.exposure = 900; };
    shots["side"] = [=, this](double t, Setup& s) { s.cam.pos = {17000, 5200, -14000}; s.cam.at = {-600, 6400, 900}; s.cam.fov = 40; s.now.flash = {flash(hagia, t), flash(deep, t)}; s.exposure = 2500; };
    shots["canyon"] = [=, this](double t, Setup& s) { s.cam.pos = {2100, 3300, -3600}; s.cam.at = {600, 3900, -2700}; s.cam.fov = 50; s.now.flash = {flash(gorge, t)}; s.exposure = 230; };
    shots["abyss"] = [=, this](double t, Setup& s) { s.cam.pos = {float(-1500 + 40 * (t - t0)), 6300, -3300}; s.cam.at = {1500, 2600, -3300}; s.cam.fov = 55; s.now.flash = {flash(gorge, t)}; s.exposure = 700; };
    shots["gorge"] = [=, this](double t, Setup& s) { s.cam.pos = {-2050, 3350, -3150}; s.cam.at = {600, 3480, -3250}; s.cam.fov = 45; s.now.flash = {flash(gorge, t)}; s.exposure = 400; };
    shots["walls"] = [=, this](double t, Setup& s) { double u = t - t0; s.cam.pos = {float(-2300 + 45 * u), 3500, -3230}; s.cam.at = {600, 3560, -3230}; s.cam.fov = 32.27f; s.exposure = 2200;
      // The far end, a bar for itself; then on every kick a wall ahead, right and left; on every snare light that rakes along the walls from above and from below, early by its way there
      const struct { double beat; float gain, reach; } hits_[5] = {{0, 1, 2600}, {4, 1, 1200}, {5.55, 2, 1500}, {8, 1, 1200}, {9.4, 2, 1500}}; for (int k = 0; k < 5; k++) { auto& h = hits_[k]; double v = u - h.beat * B; if (v > -.05 && v < 4 * B) s.now.flash.push_back(hit(spark[k], t - h.beat * B, h.gain * sky::follow(2998, v, h.reach))); } };
    shots["try"] = [=, this](double t, Setup& s) { shots["walls"](t, s); s.now.flash = {hit(scout, t, sky::follow(2998, t - t0))}; };
    shots["cave"] = [=, this](double t, Setup& s) { double u = t - t0; s.cam.pos = {float(-2300 + 150 * u), 3500, -3230}; s.cam.at = s.cam.pos + f3(1000, 0, 0); s.cam.fov = 40; s.exposure = 2200; s.now.vapour = 0; int k = std::min(int(u / mus::bar(1)), int(tries.size()) - 1); double v = u - mus::bar(k); s.now.flash = {hit(tries[k], t0 + v, sky::follow(2998, v, 2000))}; if (gpu::hook("SUN")) s.now.flash.clear(), s.exposure = 8; };
    shots["anvil"] = [=, this](double t, Setup& s) { s.cam.pos = {float(7500 - 40 * (t - t0)), 3000, -12500}; s.cam.at = {3500, 7500, -4500}; s.cam.fov = 51.5f; s.now.flash = {flash(pillar, t)}; s.exposure = 2400; };
    shots["top"] = [=, this](double t, Setup& s) { s.scale = 4096; s.cam.pos = {0, 13350, 2500}; s.cam.at = {3500, 14000, -1500}; s.cam.fov = 71.7f; s.now.flash = {flash(crown, t)}; s.now.flash[0].groove = &slow; s.exposure = 3500; };
    shots["sheet"] = [=, this](double t, Setup& s) { s.cam.pos = {900, 40, -2600}; s.cam.at = {300, 620, 0}; s.cam.fov = 46; auto a = flash(far1, t), b = flash(far2, t - mus::beat(3)); a.groove = b.groove = &sheet; s.now.flash = {a, b}; s.now.glowLevel = 5e-6f; s.now.gridFrom = {0, 0, -900}; s.now.gridFront = float(2998 * std::max(0., t - t0)); s.exposure = 2500; };
    shots["gap"] = [=, this](double t, Setup& s) { s.cam.pos = {680, 3600, -3480}; s.cam.at = {520, 1600, -2470}; s.cam.fov = 39.8f; s.now.flash = {flash(galata, t)}; s.exposure = 1500; };
    shots["four"] = [=, this](double t, Setup& s) { s.cam.pos = {1870, 90, -3360}; s.cam.at = {60, 700, -30}; s.cam.fov = 46; for (int k = 0; k < 4; k++) s.now.flash.push_back(flash(four[k], t - k * B)); s.now.gridFront = 1e9f; s.exposure = 500; };
    shots["bolts"] = [=, this](double t, Setup& s) { s.cam.pos = {0, 620, 3400}; s.cam.at = {0, 620, 9000}; s.cam.fov = 14.5f; for (int k : many) s.now.flash.push_back(flash(k, t0 + 3)); s.now.haze = s.now.rain = 0; s.exposure = 8; };
    auto day = [](Setup& s) { s.cam.fov = 45; s.now.sun = {-.75f, .42f, -.35f}; s.now.sunLight = 1; s.exposure = 6; s.now.haze = s.now.rain = 0; };
    shots["day"] = [=](double, Setup& s) { day(s); s.cam.pos = {9000, 3500, -20000}; s.cam.at = {0, 6200, 0}; };
    shots["daynear"] = [=](double, Setup& s) { day(s); s.cam.pos = {2500, 4200, -7500}; s.cam.at = {0, 5600, 0}; s.cam.fov = 50; };
    shots["daybase"] = [=](double, Setup& s) { day(s); s.cam.pos = {1870, 90, -3360}; s.cam.at = {60, 860, -30}; s.cam.fov = 50; s.exposure = 30; };
    shots["daycanyon"] = [=](double, Setup& s) { day(s); s.cam.pos = {-2180, 3350, -3250}; s.cam.at = {600, 3500, -3200}; s.cam.fov = 45; s.now.sun = {-.6f, .6f, .25f}; };
    (void)B;
  }
  void render(Frame& f) override {
    auto at = [&](double t) { Setup q; auto i = shots.find(name); (i == shots.end() ? shots["D"] : i->second)(t, q); return q; }; Setup q = at(f.t), q0 = at(f.t - f.shutter * q.blur);
    if (const char* e = gpu::hook("CAM")) { sscanf(e, "%f,%f,%f,%f,%f,%f,%f", &q.cam.pos.x, &q.cam.pos.y, &q.cam.pos.z, &q.cam.at.x, &q.cam.at.y, &q.cam.at.z, &q.cam.fov); q0.cam = q.cam; } if (gpu::hook("SUN")) { sscanf(gpu::hook("SUN"), "%f,%f,%f", &q.now.sun.x, &q.now.sun.y, &q.now.sun.z); q.now.sunLight = 1; } if (const char* e = gpu::hook("EXPO")) q.exposure = float(atof(e)); if (const char* e = gpu::hook("RAIN")) sscanf(e, "%f,%f", &q.now.haze, &q.now.rain);
    q.now.rate = lightRate(q.scale); q.now.halo = 1; for (auto& a : q.now.flash) a.motion = f.shutter; sky.update(f.c, f.slot, q.now); sky.view(f.c, f.slot, q.cam, f.w, f.h);
    Cam& c = q.cam; float ty = std::tan(c.fov * kPi / 360); struct { u64 b; int hdr, depth, id; u64 list; f3 pos, fwd, right, up; float tx, ty; int w, h, frame; float exposure; } pc = {sky.params(f.slot), f.hdr.u[0], f.depth.u[0], aa.id.u[0], aa.list.a, c.pos, c.fwd(), c.right(), c.upv(), ty * f.w / f.h, ty, f.w, f.h, int(f.t * 60), q.exposure};
    aa.begin(f.c); runPx(f.c, comp("sky/test.comp"), pc, f.w, f.h); barrier(f.c); stamp(f.c, "test world"); aa.find(f.c, f.hdr, q.exposure); aa.more(f.c, comp("sky/test_edge.comp"), pc); barrier(f.c); stamp(f.c, "edges");
    f.cam = q.cam; f.cam0 = q0.cam; f.look.exposure = q.exposure; f.look.scale = q.scale;
  }
};
}  // namespace
World* makeSkyTest() { return new Test; }
