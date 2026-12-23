// World 0, parts 0-4: the Basilica Cistern, a drop that carries a light, the crown. This file is the script: what the
// source emits and what every shot does. The hall is hall.cpp, special pictures have files of their own.
#include "crown.h"
#include "medusa.h"
#include "motes.h"
#include "drop.h"
#include "waves.h"
#include "laser.h"
#include "trio.h"
#include "rain.h"
#include "splash.h"
#include "../core/flight.h"
#include <cstdio>
#include <cstdlib>
#include <functional>
using namespace gpu;
using cis::PITCH;

namespace {
// Bars 30.5-32, at natural speed: the lamp hangs under the vault and goes out on 31.0; on 31.25 a spark lights up there, lets go and falls. Three beats of free fall are 8.06 m: on 32.0 it meets its image in the water
const float DROP = .00225f;                                            // radius of the falling drop
const float TOP = float(.5 * 9.81 * mus::beat(3) * mus::beat(3));
float lampY(double t) { double s = std::max(t - mus::bar(31.25), 0.); return std::max(float(TOP - .5 * 9.81 * s * s), .01f); }

struct Flash { double bar; float gain, x, z; };                      // lightning over the well: when it is seen in the mouth, and where behind the clouds (tangents from the zenith)
const Flash FLASHES[] = {{62.30, 5, .02f, .01f}, {62.36, 9, -.03f, .02f}, {62.47, 3, .06f, -.05f}, {62.62, 7, -.05f, .08f}, {62.68, 16, .09f, .03f}, {62.75, 6, -.12f, -.06f}, {62.88, 20, .16f, -.10f}, {62.94, 12, -.20f, .14f}};

// Bars 0-4: the tape stops at 2.0, TIME runs up and locks at 3.0. fallen(): matter's own time
double brake(double t) { double u = mus::bars(t) - 2; return u <= 0 ? 1 : u >= 1 ? 13e6 : std::exp(std::log(13e6) * std::pow(u, 1.6)); }
double fallen(double t) { if (t > mus::bar(100)) return t; const int N = 2048; static std::vector<double> T; if (T.empty()) { T.push_back(0); for (int i = 0; i < N; i++) T.push_back(T.back() + mus::bar(1. / N) / brake(mus::bar(2 + (i + .5) / N))); } double u = (mus::bars(t) - 2) * N; if (u <= 0) return t; if (u >= N) return mus::bar(2) + T[N]; int i = int(u); return mus::bar(2) + T[i] + (T[i + 1] - T[i]) * (u - i); }

// drips: with the lamps of drips.glsl; rain: 0 none, 1 the rain in the well, 2 the droplets of one splash; groove: what the source plays, normally the main groove; sky: what lights the well from above, normally the groove 'well'
struct Shot { double b0, b1; std::function<void(double, double, View&)> f; bool drips = false; int rain = 0; const Groove *groove = nullptr, *sky = nullptr; std::function<double(double)> scale, needle, shown; std::function<void(Frame&, const View&)> draw; std::function<void(Frame&)> own; };        // f(u in 0..1, t in seconds, out); draw: a picture of its own instead of the hall's, with the shot's camera; own: the same, with a script of its own

const double OFF = mus::bar(8) - mus::beat(.5);          // the lamp goes off so early that the dark is in the picture on 8.0
struct Cistern : World {
  Hall hall; Motes motes; Crown crown; Splash splash; Medusa medusa; Laser laser; Rain rain; Drop drop; Trio trio; Waves waves; Wave wellWave; Groove groove, last, dim, well, late, leave, storm; std::vector<Shot> shots; Buf dripBuf;
  void load() override {
    if (gpu::hook("NOHALL")) { hall.textures(); drop.load(hall); trio.load(); waves.load(hall); script(); return; }            // quick looks at 18-30.5 and 52-56, which need no hall
    const char* lite = gpu::hook("LITE");      // quick looks at the hall alone (12-16 and 32-47), with half the memory; LITE=2: at 16-18, with a third
    if (lite && *lite == '2') { hall.load(); medusa.load(hall); wellWave.init(); emission(); script(); dripBuf = buffer(8192 * 2, UPLOAD); return; }
    hall.load(); motes.load(hall); if (!lite) { drop.load(hall); trio.load(); } crown.load(hall, lite); if (!lite) trio.hang(crown, groove); splash.load(hall, crown); laser.load(hall, crown, motes); if (!lite) { medusa.load(hall); waves.load(hall); } wellWave.init(); rain.load(fallen(mus::bar(4))); rain.hit = fallen(mus::bar(112.5)); emission(); script(); { std::vector<f3> way; for (double b = 3.2; b < 3.6; b += .002) way.push_back(view(shotAt(3), mus::bar(b)).cam.pos); rain.keepOff(way, .05f); } dripBuf = buffer(8192 * 2, UPLOAD); }
  // ---- what the source emits, over the time on tape
  void emission() {
    const f3 warm(1.f, .76f, .50f), white(1.f, .90f, .76f), cold(.62f, .83f, 1.f), ember(1.f, .28f, .07f), day(.80f, .90f, 1.f); auto B = [](double b) { return mus::bar(b); };
    groove.init(-2, B(66));
    // 1: 6.0 it goes on and stays; 8.0 it goes off; 10.0 four sixteenths, four shells
    groove.add(B(1), B(14) - .02, [&](double x) { return f3(.40f, .62f, 1.f) * (x < B(6) ? .24f : x < B(10) ? .13f : x < B(12) ? .06f : x < B(12.75) ? 0 : .55f); });          // a breath of night that is always there: one sees the hall that the light is going to enter, and the one it has left
    groove.flash(B(6), white * 40.f, .002, .035, .045); groove.add(B(6), OFF, [&](double x) { return mix(white, f3(1.f, .76f, .50f), smooth(float(B(7)), float(OFF), float(x))) * float(4.2 + 2 * std::exp(-(x - B(6)) / .5)) * smooth(0, .004f, float(x - B(6))); }); groove.add(OFF - .11, OFF, [&](double x) { float u = float(1 + (x - OFF) / .11); return white * (24 * u * u); });          // it burns out: a last flash draws the edge of the dark
    for (int i = 0; i < 4; i++) groove.flash(B(10) + mus::beat(i * .25), (i & 1 ? white : f3(1.f, .71f, .42f)) * (34.f - i * 3), .003, .016, .012); groove.flash(B(10) + mus::beat(.75), f3(.20f, .42f, .85f) * 3.0f, .004, .10, .40);      // four thin crests, and a cold wake
    // 2 and 3: the beat
    for (auto& e : mus::events("kick")) if (e.t > B(11.9)) { groove.flash(e.t, warm * (24 * e.vel), .003, .010, .030); groove.flash(e.t, warm * (7 * e.vel), .004, .03, .20); }
    for (auto& e : mus::events("snare")) if (e.t > B(11.9)) { groove.flash(e.t, cold * (22 * e.vel), .002, .010, .022); groove.flash(e.t, cold * (4 * e.vel), .003, .01, .12); }
    // 32: the bass has the light: one swell per cycle of its rhythm, 2-2-2-3-2-2-3 sixteenths; the envelope that shapes the sound is the light
    std::vector<mus::Event> wob = mus::events("wob"); if (wob.empty()) for (int b = 32; b < 48; b++) { int at = 0; for (int n : {2, 2, 2, 3, 2, 2, 3}) { wob.push_back({B(b) + mus::beat(at * .25), n == 3 ? 1.f : .8f, 29, float(mus::beat(n * .25))}); at += n; } }
    for (auto& e : wob) if (e.t > B(31.9) && e.t < B(48)) groove.add(e.t, e.t + e.dur, [&](double x) { float u = float((x - e.t) / e.dur), a = std::max(1 - std::exp(-float(x - e.t) / .006f), 0.f) * std::pow(std::max(1 - u, 0.f), 1.9f); return mix(ember, f3(1.f, .74f, .46f), std::pow(a, .8f)) * (34 * e.vel * a); });      // like a glowing wire: white where it's strong, red where it dies, so every shell in the hall has a white front and a red tail
    groove.flash(B(32), warm * 34.f, .001, .10, .55); groove.flash(B(32), white * 230.f, .001, .045, .05);      // the impact: a white-hot shell races through the hall in front of everything else
    if (const char* e = gpu::hook("STEADY")) { double a = atof(e); groove.e.assign(groove.e.size(), f3()); groove.add(mus::bar(a), mus::bar(66), [&](double) { return warm * 10; }); }      // testing: light that goes on at a bar and stays
    groove.done();
    // 0-4: the night over the well, and the light that starts up there at 3.1; the pool under the well glows by it
    well.init(-2, B(7)); well.add(-2, B(7), [&](double) { return f3(.80f, .92f, 1.f) * 1.f; }); const double go = B(3.25) - 1.6 / lightRate(13e6); well.add(go, B(5), [&](double x) { return f3(.62f, .82f, 1.f) * float(70 * smooth(0, .006f, float(x - go)) * std::exp(-std::max(x - go - mus::beat(1), 0.) / .12)); }); well.done();      // on the water at 4.0
    dim.init(-2, B(7)); dim.add(B(0), B(7), [&](double x) { float b = float(mus::bars(x)); return f3(.55f, .78f, .85f) * (.050f * smooth(.2f, 1.9f, b) + .05f * smooth(2.1f, 2.9f, b)) * mix(1.f, .30f, smooth(3.3f, 3.75f, b)) * smooth(4.8f, 4.f, b); });
    dim.flash(B(4), warm * 26.f, .002, .012, .03); dim.flash(B(4), warm * 9.f, .003, .10, .62); dim.done();
    // 62 the light leaves through the well; the storm above flickers. Its light starts SKYF metres up, 3 beats before it is in the well's mouth
    // 30.5 the lamp as anybody sees it, light everywhere at once; 31.0 it goes out as a filament does, by way of red, to an ember that just shows the nearest columns; 31.25 the spark
    last.init(B(30.4), B(32.1)); last.add(B(30.4), B(32.1), [&](double x) { double a = x - B(31), s = x - B(31.25); if (a < 0) return white * 5.2f; f3 glow = mix(f3(1.f, .30f, .06f), white, float(std::exp(-a / .035))) * float(5.2 * std::exp(-a / .055)) + f3(1.f, .34f, .09f) * float(.34 * std::exp(-a / .6)); return s < 0 ? glow : glow + f3(1.f, .68f, .38f) * float(smooth(0, .004f, float(s)) * (.75 + 1.3 * std::exp(-s / .06))); }); last.done();
    leave.init(B(61), B(64)); leave.add(B(62), B(64), [&](double x) { float a = float(x - B(62)); return f3(1.f, .70f, .38f) * (60 * std::exp(-a / .06f) + 8 * std::exp(-a / .13f)); }); leave.done();
    storm.init(B(60), B(64)); storm.add(B(60), B(64), [&](double) { return f3(.10f, .13f, .18f); }); { double way = (31.171 - 15) / lightRate(28e6); for (auto& q : FLASHES) storm.flash(B(q.bar) - way, f3(.62f, .80f, 1.f) * q.gain, .003, .02, .05); } storm.done();
    // the canon, at natural speed: the lamp plays what one hears, and three beats later the Moon plays the same events back (space.cpp: phrase). 6 ms early: it is lit in its first picture, no black one between Moon and hall
    late.init(B(109), B(114)); struct Tr { const char* k; float gain, tail; }; for (double b : {109.5, 112.5}) { bool any = false; const float v = b < 111 ? 24 : 9;
      for (auto [k, gain, tail] : {Tr{"strike", 1.2f, .15f}, {"kick", 1, .10f}, {"snare", .8f, .07f}, {"stab", .5f, .09f}, {"thud", .4f, .07f}}) for (auto& e : mus::events(k)) if (e.t >= B(b) - .001 && e.t < B(b + .75) - .001) { any = true; late.flash(e.t - .006, warm * (v * gain * e.vel), .003, .015, tail); }
      if (!any) late.flash(B(b) - .006, warm * v, .003, .02, .3); }
    late.done();
  }
  void script();
  // The lamps under the vault that go on one after another down the nave (drips.glsl), at the moment now: where they are and how far their light has come. 40-42 a bay per eighth, towards us; 42-43 a bay per sixteenth,
  // a train on every half bar; 43-44 one more, in the middle of the picture's left edge on 43.0
  void drips(double now, const View& v, Params& p, int slot) {
    const double b = mus::bars(now), t = mus::needle(now), rate = lightRate(v.scale), step = mus::beat(b < 42 ? .5 : .25), gone = b < 42 ? 150 : 52; std::vector<f4> q;      // gone: then its light has left the hall
    auto train = [&](double from) { for (int i = 0; i < 29; i++) if (const double way = (t - mus::bar(from) - i * step) * rate; way >= -.5 && way <= gone) q.push_back({(14 - i) * PITCH, v.srcY, 0, float(way)}); };
    if (b < 42) train(38.822); else if (b < 43) for (int k = 0; k < 5; k++) train(41.56 + .5 * k); else train(42.625);      // .022: or the next row of columns would light up in the last picture before the cut
    p.dripStar = v.star; p.dripTail = v.pulse.x; p.dripLong = v.pulse.y; p.dripLast = b < 42 ? 40 : 9; p.dripA = f3(.70f, .85f, 1.f) * (b < 42 ? 18 : 30); p.dripB = f3(.20f, .33f, .58f) * 14; p.dripRow = float(rate * step / PITCH);
    p.nDrips = int(q.size()); p.drips = dripBuf.a + 8192 * slot; memcpy((u8*)dripBuf.p + 8192 * slot, q.data(), q.size() * 16);
  }
  // the first moment of the hall's shot that begins at a bar, into hdr: what another picture turns into
  void still(Frame& f, double bar) { for (auto& s : shots) if (s.b0 == bar) { const double t = mus::bar(bar); View q; q.waves = 1.5f; q.needle = t; s.f(0, t, q); q.cam0 = q.cam; q.needle0 = q.needle; Params p; hall.prepare(f, q, s.groove ? *s.groove : groove, p); hall.draw(f, hall.put(f, p), 3); return; } }
  const Shot& shotAt(double b) const { for (auto& q : shots) if (b >= q.b0 && b < q.b1) return q; return shots.back(); }
  void render(Frame& f) override {
    double b = mus::bars(f.t); if (b >= 52 && b < 56) return trio.render(f); if (b >= 47.75 && b < 62) { crown.render(f, groove); if (b > Trio::OVER && b < 52) trio.render(f); return; }      // both have a script of their own
    const Shot& s = shotAt(b); if (s.own) s.own(f); else play(f, s);
  }
  // what a shot shows at the time t, which may lie outside its bars: it moves on there as it does inside
  View view(const Shot& s, double t) { View o; o.needle = mus::needle(t); o.waves = t > mus::bar(12) ? 1.5f : 1; o.look.contrast = 1.18f; o.look.saturation = 1.06f; if (s.scale) o.scale = s.scale(t); if (s.shown) o.shown = s.shown(t); if (s.needle) o.needle = s.needle(t); s.f((mus::bars(t) - s.b0) / (s.b1 - s.b0), t, o); return o; }
  void play(Frame& f, const Shot& shot) {
    const Shot* s = &shot; const double b = mus::bars(f.t); View q = view(shot, f.t), q0 = view(shot, f.t - f.shutter); q.cam0 = q0.cam; q.needle0 = q0.needle;
    if (!s->needle && std::abs(q.needle - q.needle0) > 3 * f.shutter) q.needle0 = q.needle - f.shutter;      // the tape has jumped while the shutter was open (mus::needle): it opens at the jump, or for one picture the light would be a smear metres long
    if (const char* e = gpu::hook("CAM")) { sscanf(e, "%f,%f,%f,%f,%f,%f,%f", &q.cam.pos.x, &q.cam.pos.y, &q.cam.pos.z, &q.cam.at.x, &q.cam.at.y, &q.cam.at.z, &q.cam.fov); q.cam0 = q.cam; if (const char* x = gpu::hook("EXPO")) q.exposure *= atof(x); if (const char* x = gpu::hook("ECHO")) q.echo = atof(x); if (const char* x = gpu::hook("FOG")) q.fog = atof(x); if (const char* x = gpu::hook("LENS")) q.cam.lens = q.cam0.lens = atof(x); q.cam.focus = q.cam0.focus = 0; }
    if (s->rain) { double mv = f.shutter; wellWave.update(f.c, f.slot, s->sky ? *s->sky : well, (f.t > mus::bar(100) ? mus::bar(1) : f.t) - .5 * mv, mv, lightRate(q.scale), 60); }
    if (s->draw) s->draw(f, q); else { Params p; hall.prepare(f, q, s->groove ? *s->groove : groove, p); if (s->rain) { rain.clear = b > 3.5; p.well = ref(wellWave); p.dropP = rain.at(rain.seeds[0], fallen(f.t), 0); rain.frame(f.slot, p, q, fallen(f.t - f.shutter), fallen(f.t), s->rain - 1, q.dropR > 0); } if (s->drips) drips(f.t, q, p, f.slot); if (b >= 109 && b < 111) crown.project(f, q, p); const u64 pa = hall.put(f, p); hall.draw(f, pa, q.exposure, s->drips ? "drips" : s->rain ? "rain" : "main"); motes.find(f, q, p, pa, s->drips ? "_drips" : ""); }
    f.cam = q.cam; f.cam0 = s->rain == 1 && b < 2.62 ? q.cam : q.cam0;      // the threads of falling rain hold the camera's way already (Rain::frame): blurred along it once more they would be little parallelograms
    f.look = q.look; f.look.exposure = q.exposure; f.look.scale = q.shown > 0 ? q.shown : q.scale;
  }
};

void Cistern::script() {
  auto add = [&](double a, double b, std::function<void(double, double, View&)> f) { shots.push_back({a, b, f}); };
  // light leaves the lamp early so that the front meets something m metres away exactly on the beat
  auto early = [](View& s, float m) { s.needle += m / lightRate(s.scale); };
  // the call: one point, for an instant, always with the same plink
  auto glint = [](View& s, double t, double at, f3 p, float g) { double x = t - mus::bar(at); if (x >= 0 && x < .5) s.glint = {p.x, p.y, p.z, g * float(std::exp(-x / .07))}; };
  const float P = PITCH;
  // light made of points (motes.h): dust in focus where the arches stand; only the thin front of new light makes it shine. wake: light is
  // everywhere, so it is thinner, the points softer and none close by; above: seen from far
  auto dust = [](float gain, float rich = 2) { return Dust{.gain = gain, .many = 90000, .lens = .036f, .focus = 7, .tail = .5f, .see = .002f, .grain = 1.2f, .blaze = .2f, .rich = rich}; };
  auto wake = [](Dust d, float near) { d.many = 60000; d.lens = .04f; d.focus = 6.5f; d.tail = .35f; d.see = .0012f; d.grain = .5f; d.blaze = .1f; d.near = near; return d; }; auto above = [](Dust d, float far) { d.lens = .01f; d.focus = far; d.grain = 2.4f; d.blaze = .3f; d.web = 1.6f; return d; };
  // 0-6 one take. Rain falls through the well at natural speed. 2.0 the tape stops: it hangs in the air as beads, and we fly in among them and look up the well.
  // 3.1 a point glints far up there; while its light is on the way we fall back out and turn round, and on beat 3 it comes down through the standing rain and meets the water on 4.0:
  // at first light stood and rain fell, now rain stands and light falls. 4.0-6.0, still the same take: from the place where it landed it runs out through the hall, a row of columns on every eighth,
  // past the drops, which go on hanging there; we drift back down the nave
  add(0, 6, [=](double, double t, View& s) {
    double b = mus::bars(t); s.cam.pos = {b < 2 ? -7.6f + .2f * float(b) : track(b, {{2, -7.2f}, {2.5, -.72f}, {3.2, -.38f}, {3.32, -.25f}, {3.80, 5.9f}}), track(b, {{2, .44f}, {2.5, 1.05f}, {3.32, 1.15f}, {3.80, .42f}}), track(b, {{2, .9f}, {2.5, .20f}, {3.32, .10f}, {3.80, -.30f}})};
    float th = track(b, {{2.05, 11}, {2.55, 58}, {3.25, 70}, {3.80, 154}}) * kPi / 180, ro = track(b, {{2.2, 0}, {2.6, 10}, {3.25, 28}, {3.78, 180}}) * kPi / 180; f3 e = norm(mix(norm({7.2f, 0, -2.05f}), norm({5.9f, 0, -.30f}), smooth(2.f, 3.3f, float(b)))), Y(0, 1, 0), d = e * std::cos(th) + Y * std::sin(th), n = Y * std::cos(th) - e * std::sin(th);
    s.cam.at = s.cam.pos + d; s.cam.up = n * std::cos(ro) + cross(d, n) * std::sin(ro); s.cam.fov = track(b, {{2.05, 43}, {2.6, 78}, {3.3, 78}, {3.8, 74}}); float in = smooth(2.3f, 2.6f, float(b)) * smooth(3.7f, 3.35f, float(b)); s.cam.lens = mix(.004f, .0005f, in); s.cam.focus = mix(6.f, .5f, in);
    s.srcY = .035f; s.fog = mix(.09f, .010f, in); s.rainGain = mix(5.f, 1.3f, in) * mix(1.f, .12f, smooth(3.3f, 3.7f, float(b))); s.exposure = mix(5.f, 7.f, in); s.matter = float(fallen(t)); s.echo = 5; s.srcGain = 0; s.look.hud = smooth(1.98f, 2.0f, float(b)); s.look.contrast = 1.1f;
    glint(s, t, 1.25, {.05f, 1.6f, .1f}, 60); if (b > 3) glint(s, t, 3.25, {.12f, 31.f, -.05f}, 5000);
    if (b >= 4) { float k = smoother(4.15f, 6.3f, float(b)), pitch = mix(26.f, 6.f, smoother(4.f, 5.6f, float(b))) * kPi / 180; s.cam.pos = {mix(5.9f, 13.6f, k), mix(.42f, 1.05f, k), mix(-.30f, .25f, k)}; f3 f = norm(f3(-1, 0, mix(.05f, .0f, k))); s.cam.at = s.cam.pos + f * std::cos(pitch) + Y * std::sin(pitch); s.cam.up = Y; s.cam.fov = mix(74.f, 56.f, k); s.fog = .0045f + .0855f * std::exp(-float(b - 4) / .055f); s.rainGain = mix(.6f, 7.f, smooth(4.1f, 4.4f, float(b)));
      s.dust = dust(24 * smooth(4.1f, 4.25f, float(b))); s.dust.near = 2; }          // a first hint of what the air holds; its hour is the drop
  }); { auto& s = shots.back(); s.rain = 1; s.groove = &dim; s.scale = brake; }
  // 6.0-10.0 one locked frame, the light from the side: its front walks through the forest of columns from left to right, a row on every eighth, and
  // stays. 8.0 it goes off: the dark walks the same way, and what is gone above still stands in the water
  add(6, 10, [=](double, double t, View& s) { float b = float(mus::bars(t)), k = smoother(8.74f, 9.5f, b); s.cam.pos = {3 * P, .30f, 5 * P}; s.cam.at = mix(f3(4 * P, 3.2f, -10), f3(3 * P, -3.4f, -10), k); s.cam.fov = mix(70.f, mix(33.f, 25.f, smooth(9.2f, 10.f, b)), k); early(s, .5f * P); s.exposure = 14 * std::exp2(1.6f * smooth(6.75f, 6.2f, b) + .6f * smooth(6.8f, 7.6f, b) + .25f * smooth(8.f, 8.5f, b) + 3.1f * smooth(8.52f, 9.12f, b)); s.fog = .003f; s.waves = .26f; s.echo = mix(1.5f, .75f, smooth(6.9f, 7.9f, b)); s.echoTint = {.42f, .78f, 1.32f}; s.look.contrast = 1.28f; s.dusk = std::max(float((s.needle - OFF) * lightRate(s.scale)), 0.f); });
  // 10.0 four shells, seen as the hall's plan from straight above: four rings run out through the grid. 11.1 the tape stops, they stand, and run back into the lamp
  add(10, 12, [=](double u, double t, View& s) { float r = float(std::max(s.needle - mus::bar(10), 0.) * lightRate(s.scale)), a = r * .0032f; s.cam.pos = {0, 112.f - r * .12f, 0}; s.cam.at = {0, 0, 0}; s.cam.up = {std::sin(a), 0, -std::cos(a)}; s.cam.fov = 34; s.open = s.bare = true; s.exposure = 4.5f * (1 + std::pow(r / 11.f, 1.35f)); s.echo = 5 / (1 + r / 9.f); s.fog = .05f; glint(s, t, 11.25, {0, 1.6f, 0}, 40); });
  // 12-16 the beat, seen from the water up
  add(12, 13, [=](double u, double t, View& s) { s.cam.pos = {0, .07f, -2.1f - .9f * float(u)}; s.cam.at = {0, 3.1f + .3f * float(u), 3}; s.cam.fov = 84; early(s, .5f * P); s.fog = .003f; s.exposure = 5; s.echo = 1.8f; s.echoTint = {.40f, .76f, 1.35f}; s.waves = .5f; s.look.contrast = 1.28f; s.bed = .55f; });
  // 13 the Column of Tears, close: the light comes from the side and every carving throws its shadow
  add(13, 14, [=](double u, double t, View& s) { float y = 1.55f + .5f * float(u); s.cam.pos = {7.60f, y - .6f, 1.10f}; s.cam.at = {7.40f, y + .8f, 2.46f}; s.cam.fov = 58; s.cam.lens = .012f; s.cam.focus = 1.25f; early(s, 7.85f - .75f * smooth(.8f, 1, float(u))); s.exposure = 11; s.echo = .38f; s.echoTint = {.40f, .76f, 1.35f}; s.fog = .003f; s.look.contrast = 1.3f;
    const double rate = lightRate(s.scale); s.lid = {.05f, .17f, .36f}; s.lidAge = {float((s.needle - mus::bar(13.25)) * rate), float((s.needle - mus::bar(13.5)) * rate)}; });          // every stroke uncovers a band more of it. The light goes a little slower at the end, or that of 14.0 would be on the column for one picture before the cut
  // 14-16 the canon in the mirror. The camera is so far from the lamp that light needs exactly two beats from the lamp to the water in front of
  // us: above, the light of this hit, below at the same moment the light of the one before. Kick is warm, snare cold: the halves trade colours
  add(14, 16, [=](double u, double t, View& s) { const float D = 2 * lightRate(s.scale) * mus::beat(1); s.cam.pos = {D * 1.031f, .05f, .3f}; s.cam.at = {0, .05f, .3f}; s.cam.fov = 17; s.waves = .3f; s.exposure = 5.8f; s.fog = .0014f; s.echo = 1.2f; s.echoTint = {.30f, .70f, 1.45f}; s.detail = .25f; s.look.saturation = 1.6f; s.look.contrast = 1.25f; });      // strong colours: what counts is that the water still has the hit before
  // 16-18 Medusa, upside down, the foot of a column. Light needs a beat to cross her, and the way by the water takes it one to three beats longer: when the
  // stone goes dark, an upright face looks out of the water. From 17 on we fall into the tear at her eye. Every picture shows the same share less than the one
  // before, and time slows down with it, so the edge of the light stays with us. The picture is left for right: in the drop, too, light goes to the right
  add(16, 18, [=, this](double u, double t, View& s) {
    // Two ways to it. a: she stays level, the tear right of the middle, and the lens closes in. From 17.45 on it goes over into b, by 17.8, which ends in the drop's own camera e: at 18.0 it is there, and moves as it does
    const float b = float(mus::bars(t)), x = sat(b - 17), way = x < .35f ? x * x / .7f : x - .175f, ga = way / .825f, gb = (x < .75f ? way : .7f - 2 * (1 - x) * (1 - x)) / .7f, k = smoother(17, 18, b), D = 2.45f - .05f * std::min(b - 16, 1.f), w = smoother(17.45f, 17.8f, b), up = mix(.23f, .59f, smoother(16.06f, 16.6f, b)), down = smoother(17, 17.9f, b);
    const f3 T = medusa.r.tear; const Cam e = medusa.atTear(Drop::eye(b)); const f3 v = T - e.pos; const float We = std::tan(e.fov * kPi / 360), ze = dot(v, e.fwd()) * We, side = mix(-.07f, .70f, k), rise = mix(-.045f, .07f, k); Cam level = e; level.up = {0, 1, 0};
    const f3 ca = (medusa.side * -std::sin(side) + medusa.front * std::cos(side)) * std::cos(rise) + f3(0, std::sin(rise), 0), cb = turn(norm(medusa.seen(.07f, -.045f, 1) - medusa.foot), norm(-v), k);
    const float W = blend(.2962f * std::exp(-1.036f * ga), mix(.2962f, .2451f, gb) / .2451f * We, w), d = blend(D * std::pow(.0362f / D, ga), D * std::pow(len(v) / D, gb), w), sx = mix(.16f, mix(.16f, dot(v, e.right()) / ze, k), w), sy = mix(mix(up, -.04f, down), mix(up, dot(v, e.upv()) / ze, down), w);       // how wide it sees, how far it is, and where the drop is on the picture, in halves of its height
    s.cam.pos = T + turn(ca, cb, w) * d; s.cam.mirror = true; s.cam.fov = 2 * std::atan(W) * 180 / kPi; s.cam.at = T; const float roll = std::atan2(dot(e.upv(), level.right()), dot(e.upv(), level.upv())) * 180 / kPi;
    for (int i = 0; i < 6; i++) { s.cam.up = {0, 1, 0}; s.cam.roll(roll * smoother(17.45f, 18, b)); const f3 r = s.cam.right(), u = s.cam.upv(); s.cam.at = T - (r * sx + u * sy) * (W * dot(T - s.cam.pos, s.cam.fwd())); }
    s.cam.focus = dot(T - s.cam.pos, s.cam.fwd()); s.cam.lens = .022f * blend(std::pow(.10f, ga), std::pow(.07f, gb), w); s.look.bokeh = .016f + .012f * smooth(.5f, 1, x);
    s.exposure = 2.f * std::pow(3.0f, smooth(16.25f, 16.6f, b)); s.fog = .022f; s.srcRadius = .05f; s.range = b < 17.3f ? 16 : 9; s.matter = 14.5f; s.waves = .6f;          // so slow that no wave moves
    auto ping = [&](double at, float v, float l) { double y = t - mus::bar(at); return y < 0 ? 0 : v * float(std::exp(-y / l)); }; s.glint = f4(T, (ping(16.5, 60, .5f) + ping(17, 90, .3f) + ping(17.25, 1500, .06f)) * smooth(17.55f, 17.4f, b));
  }); { auto& s = shots.back(); s.scale = [](double) { return C0; }; s.draw = [this](Frame& f, const View& q) { medusa.stone(f, q); }; s.needle = [this](double t) { return medusa.needle(t); };
    s.shown = [](double t) { static const double n[][2] = {{17.2, 3e8}, {17.32, 5e8}, {17.44, 1e9}, {17.58, 2e9}, {17.65, 3e9}, {17.72, 5e9}, {17.8, 1e10}, {17.88, 2e10}, {17.94, 5e10}, {17.98, 8e10}}; double r = 2e8; for (auto& y : n) if (mus::bars(t) >= y[0]) r = y[1]; return r; }; }
  // 18-22 inside the tear. For a fifth of a second its first pictures come out of the last one of the flight to it
  add(18, 22, nullptr); shots.back().own = [this](Frame& f) {
    if (const float k = float(mus::bars(f.t) - 18) / .13f; k < 1 && !gpu::hook("NOHALL")) { Frame own = f, flight = f; own.hdr = waves.air; drop.inside(own); for (auto& q : shots) if (q.b0 == 16) play(flight, q); drop.meet(f, own, flight, k); return; }
    drop.inside(f); if (float m = smooth(21.74f, 21.97f, float(mus::bars(f.t))); m > 0) { const Look l = f.look; waves.render(f, false, m, l.exposure); f.look.scale = l.scale; } };      // from close by the drop's light turns out to be waves

  // 22-30.5 light is a wave, and then so fast that only its mean is seen
  add(22, 30.5, nullptr); shots.back().own = [this](Frame& f) { const bool hall = mus::bars(f.t) > 29.99 && !gpu::hook("NOHALL"); if (hall) still(f, 30.5); waves.render(f, hall); };
  // 30.5-32 one frame, nothing moves in it but the lamp: the hall lit from the vault; it goes out; dark and silent; a spark falls and its image comes up to meet it. 32.0 bursts in the same frame
  add(30.5, 32, [=](double, double t, View& s) { s.srcY = lampY(t); s.scale = 1; s.needle = t; s.matter = float(t - mus::bar(30.5)); s.cam.pos = {-14.6f, .45f, 0}; s.cam.at = {0, .55f, 0}; s.cam.fov = 66; s.exposure = 3 * std::exp2(1.5f * float(std::exp(-s.matter / .25f))); s.fog = .006f; s.srcRadius = .035f; s.srcGain = 6; glint(s, t, 31.25, {0, TOP, 0}, 500); }); shots.back().groove = &last;
  // 40-42 one bay per eighth: as fast as its own light. Lamps under the vault go on one after another, from far away to right over us, and all their light arrives as one flat wall. A long lens that opens as they come
  add(40, 42, [=](double, double t, View& s) {
    float b = float(mus::bars(t)), d = std::max(float(41.79 - b) * 39.43f, 0.f), f = std::hypot(78 * d, 1336.f), low = 70 + 170 * smooth(8, 55, d), a = low / f; s.srcY = 5.2f; s.detail = .3f; s.cam.pos = {-9.77f * P, .22f, .04f * P}; s.cam.at = s.cam.pos + f3(std::cos(a), std::sin(a), -.0008f); s.cam.fov = 2 * std::atan(540 / f) * 180 / kPi; s.needle = -1; s.exposure = mix(8.f, 3.6f, smooth(40.2f, 41.6f, b)); s.fog = .002f; s.pulse = {1.1f, .11f}; s.night = 11; s.bed = .5f; s.star = {20000, 800, 1.3f}; s.look.contrast = 1.28f;
    s.dust = dust(26 * smooth(41.36f, 41.62f, b), 1); s.dust.grain = mix(5.f, 1.2f, smooth(40.4f, 41.5f, b)) * mix(1.f, .5f, smooth(41.62f, 41.72f, b) * smooth(41.9f, 41.8f, b)); s.dust.most = 60; s.dust.focus = std::max(7.f, 39.4f * (41.755f - b)); }); shots.back().drips = true;          // the focus follows the wall and stays behind at 7 m. Through the long lens many points, near by, where the discs lie over one another, few
  // 42 turned round: twice as fast, they overtake us and run ahead; their light follows, on every half bar another train. 43 the same from above: what they drag behind them is the wave of a boat's bow
  add(42, 43, [=](double u, double t, View& s) { s.srcY = 5.2f; s.cam.pos = {9.1f * P, .35f, .04f * P}; s.cam.at = {-5 * P, 4.4f, 0}; s.cam.fov = 58; s.needle = -1; s.exposure = 3.4f; s.fog = .005f; s.waves = .4f; s.bed = .3f; s.night = 3; s.star = {20000, 800, 1.3f}; s.look.contrast = 1.28f; s.dust = wake(dust(13, 1), 4); }); shots.back().drips = true;
  add(43, 44, [=](double u, double t, View& s) { s.srcY = 5.2f; s.cam.pos = {0, 60, 0}; s.cam.at = {0, 0, 0}; s.cam.up = {0, 0, 1}; s.cam.fov = 50; s.open = s.bare = true; s.bed = .25f; s.waves = .4f; s.needle = -1; s.exposure = 5.5f; s.fog = .042f; s.pulse = {.75f, .05f}; s.night = 9; s.star = {5000, 260, 2.2f}; s.look.contrast = 1.28f; s.dust = above(dust(14, 1), 53); }); shots.back().drips = true;
  // 32-40 the drop. The splash is seen only as what it throws on the vaults; a new pattern (snare) spreads inside the old one at the speed of light
  add(32, 40, nullptr); shots.back().own = [this](Frame& f) { splash.render(f); };
  // 44-48 three laser pulses
  add(44, 48, nullptr); shots.back().own = [this](Frame& f) { laser.render(f); };
  // 62 the jet's drop hangs where the first one hung. The light leaves it by the way it came, up the well, through the rain that still
  // hangs there; we run after it, towards the storm
  add(62, 63, [=](double u, double t, View& s) { float k = std::pow(smooth(.10f, 1.18f, float(u)), 1.7f), y = 1.571f + 12.6f * k; s.srcY = 1.6f; s.cam.pos = {.0019f * (1 - k), y, .0090f + .12f * k}; s.cam.at = s.cam.pos + f3(UNDERDIR.x * (1 - k), 1, UNDERDIR.z * (1 - k)); s.cam.up = {std::cos(.5f + .5f * float(u)), 0, std::sin(.5f + .5f * float(u))}; s.cam.fov = 66; s.dropR = Crown::RIDE; s.srcGain = 4e-6f; s.srcRadius = .0004f; s.exposure = 1.5f * (1 + 1.6f * smooth(.54f, .66f, float(u)) * (1 - smooth(.74f, .86f, float(u)))); s.fog = mix(.0006f, .007f, smooth(.08f, .6f, float(u))); s.echo = mix(2.5f, .25f, smooth(.50f, .66f, float(u))); s.night = 8 * (1 - smooth(.3f, .55f, float(u))); s.matter = float(fallen(mus::bar(4))); s.rainGain = .02f; s.cam.lens = .0004f; s.cam.focus = std::max(.030f, 3 * k);
    const Flash* f = nullptr; for (auto& q : FLASHES) if (mus::bars(t) >= q.bar) f = &q; s.storm = {f ? f->x : 0, f ? f->z : 0, 1}; });
  { auto& s = shots.back(); s.rain = 1; s.groove = &leave; s.sky = &storm; s.scale = [](double) { return 28e6; }; }
  // the canon, on Earth and at natural speed. 113.5 the frame of 32.0 again; now light is everywhere at once and the rain falls
  add(109.5, 110.25, [=](double u, double t, View& s) { s.scale = 1; s.srcY = .035f; s.srcGain = .25f; s.fog = .008f; s.echo = .5f; s.exposure = 3; s.cam.pos = {-14.6f, .45f, 0}; s.cam.at = {0, .55f, 0}; s.cam.fov = 66; s.matter = float(t); s.rainGain = .5f; }); { auto& s = shots.back(); s.rain = 1; s.groove = &late; }
  // 116.5 one drop, at natural speed: a small light where it falls, everywhere at once, and its rings; then the dark
  add(112.5, 113.25, [=](double u, double t, View& s) { double a = t - mus::bar(112.5); s.scale = 1; s.srcY = .035f; s.srcGain = .25f; s.srcRadius = .005f; s.fog = .005f; s.echo = 1.5f; s.exposure = 1.7f; s.cam.pos = {-1.25f, .15f, .34f}; s.cam.at = {.6f, .30f, -.12f}; s.cam.fov = 48; s.waves = .26f; s.matter = float(t); s.splash = {0, 0, float(a) + .004f, .55f}; s.rainGain = .02f; s.glint = {0, .003f, 0, float(3 * std::exp(-a / .05))}; }); { auto& s = shots.back(); s.rain = 2; s.groove = &late; }
}
}  // namespace
World* makeCistern() { return new Cistern; }
