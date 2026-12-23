#include "witness.h"
#include "../core/aa.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
using namespace gpu;

namespace {
typedef Witness::D3 D3;
D3 operator+(D3 a, D3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
D3 operator-(D3 a, D3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
D3 operator*(D3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(D3 a, D3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
D3 cross(D3 a, D3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double len(D3 a) { return std::sqrt(dot(a, a)); }
double dist(D3 a) { return len(a); }
D3 norm(D3 a) { return a * (1 / len(a)); }
f3 F(D3 a) { return {float(a.x), float(a.y), float(a.z)}; }
const double RE = 6371, STEP = 250.27;                 // km that light goes in bar 93; twice as far in every bar after it
double at(double bar) { return mus::bar(bar); }
double lens(double mm) { return 2 * std::atan(10.125 / mm) * 180 / kPi; }                  // vertical angle of view, 36 mm film

struct Params {                                        // matches struct Witness in shaders/space/witness.glsl
  f3 pos, fwd, right, up; float tx, ty; int w, h, frame; float exposure, px, focus, lens; f3 L, E; float soft, glowR; f3 sky[3]; u64 v, i, id, mat, extra; int tlas, cube, foil, scratch, noise, back; f3 bF, bR, bU; float bx, by; f3 earth, strike; float now, speed, hit[8], fast, slow; int strokes; f3 zF, zR, zU; float zT; int zoom; float star; u32 eye; f3 eyeAt[4], eyeAxis[4]; float lamp, restGain; int spp; f2 src; float srcI, srcR, gleam, burn; int more; float rim; f3 rimAt[2], rimLit[2]; f3 pos1, fwd1, right1, up1; float tx1, ty1; f4 run; float last, lateness; f3 old, rate, full, stays;
};
struct Place { f3 L, north, moon, sun, earth, look, up, image; };       // directions in the craft's axes: to the stroke, to the sky's north, to the Moon, the Sun and the Earth's middle; the last three: see Shot::pitch
struct Pose { f3 pos, at, up{0, 1, 0}; double mm = 50, f = 8, roll = 0, focus = 0; };      // in the craft's axes, metres; f: aperture; focus: distance, 0: that of at
struct Shot {
  const char *file = nullptr, *name = ""; double height = 0;                 // height over the ground; 0: on the straight line to the Moon
  bool aim = false; double yaw = 0;                    // -y looks at the Earth's middle, or at Istanbul; turned about that by yaw degrees
  double azimuth = 0, pitch = 0, wide = 0; f2 image;      // or as a mirror, if pitch is set: a lens of wide mm looks that way (degrees from north, below the horizontal), and the craft hangs so that the stroke shows in its belly at image (-1..1) of the picture
  std::function<Pose(double, const Craft&, const Place&)> pose;                         // (0..1 in the bar, the craft, what is where)
  f3 after{1, 1, 1};                               // colour of the light that stays when the front has passed
  float exposure = 1, flash = 6, dim = 1, rest = 1, lights = 1, ring = 1, warm = 0, glow = .0006f, moon = 1, glare = .08f, star = 0;      // dim: by how much the flash gets weaker on the way in; ring: strength of the twilight, warm: how much redder than computed (the nearer we get to the Moon, the more the low red air shines); glow: the airglow
  float storm = 8, fall = .9f;                         // the stroke on the clouds round about, and by which power of the distance it thins out
  std::function<void(Craft&)> tweak;                   // changes to the materials, for this picture
  const char* hide = nullptr;                          // a group of parts that would stand in the way
  float wider = 1.12f; double skyAt = .5;              // the picture of the sky behind reaches this much beyond the frame, for the camera's way; and where on that way (0..1) it is made
  float lamp = 0, burn = 0;                            // see witness.glsl
  int rays = 4, more = 8;                              // per pixel; and how many more on glints (three times as many at most), twice that on edges
  float fine = .014f;                                  // longest edge of the mesh as the lens sees it, radians: how finely the light in it is kept
  float mirror = 1, spread = 32, gleam = 1; int cubeSize = 512; bool eye = false; double tilt = 0;      // mirror, spread: how bright the stroke stands in a perfect mirror, and over how many km of cloud; gleam: how bright in one of sheets or tiles; eye: one looks into the craft's lens, which looks along -y (its place: "shots", "lens", "at" in the file); tilt: turned away from the Earth, degrees
  
  double zoom = 0; int zoomSize = 1024; enum { EARTH, ISTANBUL, BELOW } zoomAt = EARTH;      // a finer picture of the sky for the mirrors: half its width in degrees (0: none), what is in its middle (BELOW: whatever -y looks at)
  struct { f3 at, lit; } rim[2];                       // two weak lights behind the craft, for its outline in the dark: where, in the picture's axes (right, up, towards us), and colour
  f3 run{.7f, -.2f, -.7f}; f2 reach{0, 1}; float lateness = .085f;       // which way the light's front runs over the craft, in the picture's axes (as rim), from where to where (metres that way, 0: all one sees of it), and for how long. *Not true*: it would need millionths of a second
  f3 way(const Cam& c) const { return ::norm(c.right() * run.x + c.upv() * run.y - c.fwd() * run.z); }
  bool moonShot = false; double phase = 0, lift = 0;       // bar 103: the Moon itself, seen from so many degrees beside the light's way, and above it
  // worked out while loading
  D3 at; f3 sky[3], L, look, lookUp, lookImage; Craft craft; Img cube, back, zoomed; f3 zF, zR, zU; f3 bF, bR, bU; float bx = 1, by = 1; Buf extra; bool there = false;
};
const float FAST[11] = {0, .05f, .05f, .05f, .05f, .05f, .05f, .05f, .04f, .03f, .025f}, SLOW[11] = {0, 1.1f, 1.1f, 1.1f, 1.1f, 1.1f, 1.3f, .6f, .45f, .16f, .6f}, STAYS[11] = {0, .9f, .9f, .9f, .9f, .9f, .9f, .8f, .7f, .6f, .35f};      // how the light of a stroke fades, seconds: the closer they follow each other, the faster; and the share that goes slowly, so that one can look at what has been lit
}  // namespace

std::vector<double> Witness::hits(int k) {             // one flash of eight strokes 53.4 ms apart, which the slower and slower TIME pulls together
  static const double first[11] = {0, 94.5, 95.625, 96.5, 97.625, 98.5, 99.5, 100.25, 101, 102, 103.5}; std::vector<double> v; double gap = 64. / double(1 << k); for (int j = 0; j < 8; j++) if (first[k] + j * gap < 94 + k - 1e-9) v.push_back(first[k] + j * gap); return v;
}

struct Witness::Impl {
  Shot s[SHOTS + 1]; D3 ist, moon, sun; float moonM[9]; Img face; Img foil, scratch, noise, sharp, layer, depth, half_, coc, near_, far_; Aa aa; Buf params; int baking = 0; Img pic, picZ, ring;

  // where it hangs, and how it stands in space
  void place(int i) {
    const int k = bar(i); Shot& q = s[i]; if (q.moonShot) { D3 l = norm(ist - moon), u = norm(D3{0, 0, 1} - l * l.z), r = cross(l, u); double a = q.phase * kPi / 180, b = q.lift * kPi / 180, D = 1737.4 / std::sin(std::atan(370 / (540 * 100 / 10.125))); q.at = moon + (l * (std::cos(a) * std::cos(b)) + r * (std::sin(a) * std::cos(b)) + u * std::sin(b)) * D; q.sky[0] = {1, 0, 0}; q.sky[1] = {0, 1, 0}; q.sky[2] = {0, 0, 1}; q.L = F(l); return; }
    double d = 0; { double h = hits(k)[0] - 93 - k; d = STEP * (double(1 << k) * (1 + h) - 1); } D3 U = norm(ist), v = norm(moon - ist);
    if (q.height > 0) { double r = RE + q.height, s = (r * r - RE * RE - d * d) / (2 * RE * d); D3 flat = norm(v - U * dot(v, U)); v = flat * std::sqrt(1 - s * s) + U * s; }
    q.at = ist + v * d; D3 y = norm(q.aim ? q.at - ist : q.at), n = {0, 0, 1}, x = norm(cross(n, y)), z = cross(x, y); double a = q.yaw * kPi / 180; D3 X = x * std::cos(a) + z * std::sin(a), Z = cross(X, y); { double b = q.tilt * kPi / 180; D3 y1 = y * std::cos(b) + Z * std::sin(b); Z = Z * std::cos(b) - y * std::sin(b); y = y1; }
    if (q.pitch > 0) { D3 up = norm(q.at), east = norm(cross({0, 0, 1}, up)), north = cross(up, east), l = norm(ist - q.at); double a_ = q.azimuth * kPi / 180, b = q.pitch * kPi / 180, ty = 10.125 / q.wide, tx = ty * 16 / 9; D3 f = (north * std::cos(a_) + east * std::sin(a_)) * std::cos(b) - up * std::sin(b), r = norm(cross(f, up)), u = cross(r, f), s_ = norm(f + r * (q.image.x * tx) + u * (q.image.y * ty)); y = norm(s_ - l); X = norm(r - y * dot(r, y)); Z = cross(X, y); q.look = F(f); q.lookUp = F(u); q.lookImage = F(s_); }
    q.sky[0] = F(X); q.sky[1] = F(y); q.sky[2] = F(Z);
    D3 l = norm(ist - q.at); q.L = f3(float(dot(l, X)), float(dot(l, y)), float(dot(l, Z)));
  }
  f3 out(const Shot& q, f3 v) const { return q.sky[0] * v.x + q.sky[1] * v.y + q.sky[2] * v.z; }                                                                          // craft's axes -> sky
  f3 in(const Shot& q, f3 v) const { return {::dot(v, q.sky[0]), ::dot(v, q.sky[1]), ::dot(v, q.sky[2])}; }
  Pose pose(int i, double t) const { const int k = bar(i); const Shot& q = s[i]; if (q.moonShot) { Pose p; p.at = F(norm(moon - q.at)); p.up = {0, 0, 1}; p.mm = 100; p.f = 1000; return p; } double u = std::min(std::max(mus::bars(t) - 93 - k, 0.), 1.); Place w = {q.L, in(q, {0, 0, 1}), in(q, F(norm(moon - q.at))), in(q, F(norm(sun))), in(q, F(norm(q.at * -1))), in(q, q.look), in(q, q.lookUp), in(q, q.lookImage)}; Pose p = q.pose(u, q.craft, w); if (const char* e = gpu::hook("WCAM")) sscanf(e, "%f,%f,%f,%f,%f,%f,%lf,%lf,%lf", &p.pos.x, &p.pos.y, &p.pos.z, &p.at.x, &p.at.y, &p.at.z, &p.mm, &p.f, &p.roll); return p; }
  Cam cam(const Pose& p) const { Cam c; c.pos = p.pos; c.at = p.at; c.up = p.up; c.fov = float(lens(p.mm)); if (p.roll) c.roll(float(p.roll)); c.focus = p.focus > 0 ? float(p.focus) : ::len(p.at - p.pos); c.lens = float(p.mm * .001 / p.f); return c; }
  // The light on the witness at time t, 1 at its height. A stroke's channel glows on for a while: a hard flash, then a long tail; the same in echo() of witness.glsl.
  // Here in steps of a picture: wherever a stroke falls between two pictures, it looks the same, or a roll of eight would stumble
  float light(int k, double t) const { float e = 0; for (double h : hits(k)) { double x = t - at(h) + 2e-4; if (x >= 0) x = std::floor(x * 60) / 60, e += float(1.4 * std::exp(-x / (.4 * FAST[k])) + .6 * std::exp(-x / FAST[k]) + STAYS[k] * std::exp(-x / SLOW[k])); } return e; }

  void script();
  Params fill(int shot, double t, const Cam& c, int w, int h) const {
    const int k = bar(shot); const Shot& q = s[shot]; Params p{}; p.pos = c.pos; p.fwd = c.fwd(); p.right = c.right(); p.up = c.upv(); p.ty = std::tan(c.fov * kPi / 360); p.tx = p.ty * w / h; p.w = w; p.h = h; p.frame = int(t * 60); p.exposure = q.exposure; p.px = 2 * p.ty / h; p.focus = c.focus; p.lens = c.lens;
    float e = light(k, t); p.L = q.L; p.E = f3(.90f, .94f, 1.06f) * (e * q.flash * mix(1.f, q.dim, float(smooth(.1f, .75f, float(mus::bars(t) - 93 - k))))); p.soft = float(std::atan(4. / dist(ist - q.at))); p.glowR = float(std::atan(q.spread / dist(ist - q.at))); memcpy(p.sky, q.sky, 36); p.v = q.craft.v.a; p.i = q.craft.i.a; p.id = q.craft.m.a; p.mat = q.craft.mat.a; p.extra = q.extra.a; p.tlas = q.craft.tl.as.idx; p.cube = q.cube.s; p.foil = foil.s; p.scratch = scratch.s; p.noise = noise.s; p.back = q.back.s;
    p.bF = q.bF; p.bR = q.bR; p.bU = q.bU; p.bx = q.bx; p.by = q.by; p.earth = in(q, F(q.at * -1)); p.strike = in(q, F(ist - q.at)); { double t0 = at(93 + k); p.now = float(t - t0 + 2e-4); p.speed = float(STEP * double(1 << k) / (at(94 + k) - t0)); std::vector<double> h = hits(k); p.strokes = int(h.size()); for (size_t i = 0; i < h.size(); i++) p.hit[i] = float(at(h[i]) - t0); p.fast = FAST[k]; p.slow = SLOW[k]; } p.restGain = q.rest; p.star = q.mirror; p.gleam = q.gleam; p.burn = q.burn; p.eye = q.eye; if (q.eye) for (size_t i = 0; i < 4; i++) { const Json& a = q.craft.info["lens"]["cameras"][i]; p.eyeAt[i] = a["vertex"].vec({}); p.eyeAxis[i] = a["axis"].vec({}); } p.lamp = q.lamp; p.spp = q.rays; p.more = std::min(q.rays * 3, q.more); p.zF = in(q, q.zF); p.zR = in(q, q.zR); p.zU = in(q, q.zU); p.zT = std::tan(float(q.zoom * kPi / 180)); p.zoom = q.zoom > 0 ? q.zoomed.s : -1;
    { Cam m = cam(pose(shot, at(mid(shot)))); double t0 = at(from(shot)); p.rim = e > 0 ? 0 : float(.8 + .2 * smooth(0, .3f, float(t - t0))); if (e <= 0) for (auto& a : mus::events("kick")) if (a.t >= t0 - 1e-3 && a.t <= t) p.rim += .7f * a.vel * float(std::exp(-(t - a.t) / .2));      // it breathes with the kicks
      for (int i = 0; i < 2; i++) { f3 a = q.rim[i].at; p.rimAt[i] = ::norm(m.right() * a.x + m.upv() * a.y - m.fwd() * a.z + f3(0, 1e-6f, 0)); p.rimLit[i] = q.rim[i].lit; } }
    // the light's front: the newest stroke, and what the ones before it have left
    { const f3 rate(1 / (.4f * FAST[k]), 1 / FAST[k], 1 / SLOW[k]); auto fade = [&](float x) { return f3(std::exp(-x * rate.x), std::exp(-x * rate.y), std::exp(-x * rate.z)); }; p.rate = rate; p.stays = f3(.90f, .94f, 1.06f) * q.after * STAYS[k]; p.full = f3(p.E.x > 0 ? p.E.x / (.90f * e) : 0); p.lateness = q.lateness; p.last = -1e3f;
      for (double a : hits(k)) { double x = t - at(a) + 2e-4; if (x < 0) break; if (p.last >= 0) p.old = p.old + fade(p.last); p.last = float(std::floor(x * 60) / 60 + .01); }
      if (q.moonShot) { f3 a = q.L * (-1 / 1737.4f); p.run = f4(a.x, a.y, a.z, 1); } else { f3 a = q.way(cam(pose(shot, at(mid(shot))))) * (1 / (q.reach.y - q.reach.x)); p.run = f4(a.x, a.y, a.z, -q.reach.x / (q.reach.y - q.reach.x)); } }
    return p;
  }
  u64 put(int slot, const Params& p) { static_assert(sizeof p <= 1024); memcpy((u8*)params.p + 1024 * slot, &p, sizeof p); return params.a + 1024ull * slot; }
};

// ---- the shots. Cameras stand in the craft's own axes, metres: -y is down to the Earth, x along the wings
void Witness::Impl::script() {
  // the two lights for the outline: what is left of day behind the Earth's edge, blue, and the Moon in its eclipse, copper. at: right, up, towards us
  auto rim = [](Shot& q, f3 a, float blue, f3 b, float copper) { q.rim[0] = {a, f3(.42f, .66f, 1.f) * blue}; q.rim[1] = {b, f3(1.f, .40f, .17f) * copper}; };
  // a camera on the light's way: dist metres from `to` towards the stroke, moved aside by x, y (metres) of the picture's own axes
  auto facing = [](f3 to, f3 L, double dist, f3 up, double x, double y) { f3 r = ::norm(::cross(L * -1.f, up)), u = ::cross(r, L * -1.f); Pose p; p.at = to; p.pos = to + L * float(dist) + r * float(x) + u * float(y); p.up = u; return p; };
  // the camera comes nearer, by the share all of its way a bar. As TIME runs faster the same slow flight looks faster, so all grows from shot to shot: that is the pull of the countdown
  auto nearer = [](double u, double mid, double all) { return 1 + all * (mid - u); };
  { Shot& q = s[1]; q.file = "starlink"; q.fall = 1.2f; q.storm = 9; q.tweak = [](Craft& c) { Craft::Mat& m = c.of(23); m.kind = Craft::METAL; m.metal = 1; m.color = f3(.46f, .47f, .50f); m.rough = .50f; }; q.name = "INTERNET SATELLITE"; q.height = 480; q.azimuth = 160; q.pitch = 12; q.wide = 15; q.image = {-.25f, .42f}; q.zoom = 42; q.zoomSize = 2048; q.zoomAt = Shot::ISTANBUL; q.flash = 4; q.rest = 2; q.glow = .0004f; q.gleam = .3f;
    q.pose = [=](double u, const Craft&, const Place& w) { Pose p; const double n = nearer(u, .5, .10); p.pos = f3(-.1f + .3f * float(u), -.091f, .4f) - w.image * float(5.2 * n); p.at = p.pos + w.look; p.up = w.up; p.mm = 15; p.f = 8; p.focus = 5.4 * n; return p; }; }
  { Shot& q = s[2]; q.file = "sentinel6"; q.fall = 1.2f; q.storm = 9; q.name = "SEA LEVEL SATELLITE"; q.rays = 2; q.height = 1336; q.yaw = 64; q.zoom = 36; q.zoomSize = 2048; q.zoomAt = Shot::BELOW; q.flash = 4.5f; q.glare = .055f; q.burn = .7f; q.rest = 2; q.glow = .0003f; q.gleam = .35f;
    q.tweak = [](Craft& c) { Craft::Mat &film = c.of(4), &dish = c.of(16); film.crinkle = .8f; film.haze = .5f; film.hazeA = .09f; dish.rough = .36f; dish.color = f3(.05f, .049f, .048f); c.of(5).rough = .02f; };
    q.pose = [=](double u, const Craft&, const Place& w) { Pose p; const float x = .3f * float(u - .625); p.at = {.56f + .4f * x, -.3f, 0}; p.pos = p.at + (f3(1.9f + x, -3.9f, -1.35f) - p.at) * float(nearer(u, .5, .12)); p.mm = 26.5; p.f = 8; p.roll = -14; return p; }; }
  { Shot& q = s[3]; q.file = "vanguard1"; q.name = "OLDEST SATELLITE, 1958"; q.burn = .7f; q.yaw = 20; q.rest = 2.5f; q.cubeSize = 1024; q.pose = [=](double u, const Craft&, const Place& w) { const double n = nearer(u, .5, .14); Pose p = facing({0, 0, 0}, w.L, .55 * n, {0, 0, 1}, .10 + .012 * u, .06); p.mm = 46.7; p.f = 9; p.focus = .55 * n - .05; return p; }; }
  { Shot& q = s[4]; q.file = "lageos"; q.glare = .05f; q.tweak = [](Craft& c) { c.of(1).color = f3(.42f); c.of(4).color = f3(.34f); }; q.name = "A MIRROR FOR LASERS"; q.height = 5860; q.zoom = 11; q.zoomAt = Shot::ISTANBUL; q.mirror = 1.2f; q.rest = 2.2f; q.pose = [=](double u, const Craft&, const Place& w) { const double n = nearer(u, .5, .17); Pose p = facing({0, 0, 0}, w.L, 2.18 * n, {0, 1, 0}, .02 * u, 0); p.mm = 50.2; p.f = 8; p.focus = 2.18 * n - .23; p.roll = 112; return p; }; }
  { Shot& q = s[5]; q.file = "stage"; q.name = "IN A ROCKET ENGINE"; q.glow = .0003f; q.rays = 2; q.zoom = 24; q.star = 2e4; q.flash = 2.4f; q.burn = .75f; q.rest = 4; q.tweak = [](Craft& c) { Craft::Mat& m = c.of(1); m.tints = 0; for (f4 t : {f4(-.34f, .23f, .20f, .19f), f4(.30f, .50f, .42f, .33f), f4(.50f, .84f, .60f, .25f), f4(.62f, .72f, .37f, .18f), f4(.71f, .47f, .21f, .38f), f4(.79f, .17f, .29f, .66f), f4(.87f, .40f, .51f, .62f), f4(.91f, .56f, .55f, .53f)}) m.tint[m.tints++] = t; };      // the colours of heat on steel, from the throat (metres) to the rim: straw, copper, violet, blue
    q.pose = [=](double u, const Craft&, const Place& w) { Pose p; p.pos = {.012f - .02f * float(u), float(-3.52 + 1.22 * nearer(u, .5, .20)), .008f}; p.at = {.0017f - .0021f * float(u), -3.52f, .0021f}; p.up = w.north; p.mm = 11.66; p.f = 11; p.focus = 1.5; p.roll = 11; return p; }; }
  { Shot& q = s[6]; q.file = "gps"; q.name = "GPS SATELLITE"; q.glow = .0002f; q.zoom = 14; q.flash = 11; q.burn = .6f; q.tweak = [](Craft& c) { c.of(0).rough = .19f; c.of(1).color = f3(.21f, .18f, .08f); c.of(6).color = f3(.42f, .40f, .37f); c.bend(0); c.of(9).color = f3(.20f); Craft::Mat& tape = c.of(7); tape.kind = Craft::METAL; tape.metal = 1; tape.color = f3(.76f, .52f, .41f); tape.rough = .36f; }; q.star = 2e4; q.rest = 2; q.pose = [=](double u, const Craft&, const Place& w) { Pose p; p.pos = {.012f * float(u) - .006f, float(-1.10 - .18 * u), .004f}; p.at = p.pos + f3(0, -1, 0); p.up = w.north; p.mm = 30.2; p.f = 11; p.focus = .62; return p; }; }
  // Bar 102 is one fall, eight flashes long: from the whole telescope round into the third of its four eyes, down between the black vanes of the hood until the glass is as large as the Moon after it
  { Shot& q = s[9]; q.file = "tess"; q.name = "SPACE TELESCOPE"; q.eye = true; q.rays = 2; q.tilt = 15; q.zoom = 3.6; q.zoomSize = 2048; q.wider = 2.2f; q.skyAt = .17; q.flash = 7.5f; q.dim = .25f; q.ring = 50; q.fine = .008f; q.warm = .45f; q.glow = 1e-4f; q.storm = 60; q.mirror = 300; q.lamp = 5.5f; q.burn = .75f; q.tweak = [](Craft& c) { Craft::Mat& m = c.of(12); m.grain = Craft::TURNED; m.stretch = .9f; m.scratches = .6f; m.rough = .28f; Craft::Mat& silver = c.of(16); silver.crinkle = 1.5f; silver.haze = .3f; silver.hazeA = .03f; silver.rough = .24f; for (int i : {10, 11, 19, 24}) c.of(i).color = c.of(i).color * .55f, c.of(i).rough = std::max(c.of(i).rough, .75f); };
    q.pose = [=](double u, const Craft& c, const Place& w) { Pose p; const f3 eye = c.info["shots"]["lens"]["at"].vec({}), r = ::norm(::cross(w.earth, w.north)), n = ::cross(r, w.earth); const float aside = float(1 - smooth(0, .62f, float(u))), D = float(2.9 * std::pow(.105, u));
      p.pos = eye + ::norm(w.earth + (r * .10f + n * 1.f) * aside) * D; p.at = eye + (f3(0, -.25f, 0) - eye) * float(1 - smooth(0, .5f, float(u))); p.up = w.north; p.mm = 35; p.f = 16; return p; }; }
  s[3].run = {.3f, .1f, -.9f}; s[3].reach = {-.09f, .06f}; s[4].run = {0, 0, -1}; s[4].reach = {-.30f, -.02f}; s[5].run = {0, 0, -1}; s[6].run = {0, 0, 1}; s[7].run = {.4f, 0, -.9f}; s[7].lateness = .07f; s[11].lateness = .05f; s[8].lateness = .02f; s[9].run = {0, 0, -1}; s[9].reach = {-.80f, -.50f}; s[9].lateness = .04f; s[10].lateness = .10f;      // round things: a ring that grows from the middle; into the bell and the hood; and in 99 toward us
  rim(s[1], {-.9f, -.3f, .15f}, 4.f, {.55f, .8f, -.25f}, 3.4f); rim(s[2], {.8f, -.6f, .10f}, 1.7f, {-.8f, .6f, .06f}, 1.6f); rim(s[3], {-.75f, .45f, -.5f}, .6f, {.8f, -.2f, -.55f}, .5f); rim(s[4], {-.75f, .45f, -.35f}, 1.8f, {.85f, .1f, -.4f}, 1.3f); rim(s[5], {-.5f, .5f, -.7f}, 1.3f, {.6f, -.4f, -.7f}, .7f); rim(s[6], {-.4f, .5f, -.75f}, .6f, {.6f, -.4f, -.7f}, .3f); rim(s[7], {-.8f, .5f, .25f}, 2.2f, {.8f, -.2f, -.5f}, 1.1f);
  { Shot& q = s[10]; q.moonShot = true; q.name = "THE MOON"; q.phase = 16; q.lift = 5; q.moon = 0; q.flash = 3.4f; q.after = f3(1.16f, .90f, .66f); q.glare = .015f; q.pose = [](double, const Craft&, const Place&) { return Pose(); }; }
  { Shot& q = s[7]; q.file = "tdrs"; q.tweak = [](Craft& c) { c.of(0).color = f3(.98f, .64f, .23f); }; q.name = "RELAY SATELLITE"; q.zoom = 9; q.yaw = 80; q.flash = 6; q.burn = .8f; q.lights = 3.2f; q.star = 7e4; q.ring = 30; q.glow = .0003f; q.pose = [=](double u, const Craft&, const Place& w) { Pose p; const double n = nearer(u, .5, .28); p.pos = {.05f * float(u), float(-1.7 + 11.38 * n), 4.62f}; p.at = {0, -1.7f, 4.62f}; p.up = w.north; p.roll = -14; p.mm = 32.9; p.f = 5.6; p.focus = 11 * n; return p; }; }
  { Shot& q = s[11]; q.file = "chandra"; q.name = "X-RAY TELESCOPE"; q.rays = 2; q.aim = true; q.zoom = 14; q.flash = 1.4f; q.rest = 2; q.burn = .82f; q.tweak = [](Craft& c) { c.of(15).color = f3(.045f, .047f, .050f); c.of(15).rough = .4f; c.of(20).crinkle = .18f; c.of(8).color = f3(.2f); };     // the face of the telescope: its four rings of slits stand where the four rings of light stand in the second half of the bar
    q.pose = [=](double u, const Craft&, const Place& w) { Pose p; const double d = 2.02 * nearer(u, .25, .5); p.pos = {0, float(-1.13 - d), 0}; p.at = {0, 0, 0}; p.up = {0, 0, 1}; p.mm = 22.9; p.f = 8; p.focus = d; return p; }; }
  { Shot& q = s[8]; q.file = "chandra"; q.name = "X-RAY TELESCOPE"; q.rays = 2; q.more = 4; q.hide = "post"; q.aim = true; q.zoom = 2; q.zoomAt = Shot::ISTANBUL; q.flash = 2; q.mirror = 3.5f; q.rest = 2; q.tweak = [](Craft& c) { Craft::Mat& m = c.of(22); m.kind = Craft::BLACK; m.color = f3(.01f); m.rough = .6f; m.metal = 0; }; q.lamp = .04f; q.glare = .07f; q.pose = [=](double u, const Craft&, const Place& w) { Pose p; const float x = float(4 * u - 3); p.pos = {.0046f * x, 10.4128f + .042f, .0023f * x}; p.at = {0, .358f, 0}; p.up = {0, 0, 1}; p.mm = 115.5 / nearer(u, .75, .5); p.f = 8; return p; }; }
}

void Witness::load(D3 istanbul, D3 moon, const float* moonM, D3 sun) {
  p = new Impl; auto& o = *p; o.ist = istanbul; o.moon = moon; o.sun = sun; memcpy(o.moonM, moonM, 36); o.script(); std::vector<u8> d; const char* only = gpu::hook("WONLY");
  auto map = [&](const char* f, int n, VkFormat fm) { Img i = image2(n, n, fm, mipCount(n, n)); if (readFile(assetPath(std::string("craft/") + f), d) && d.size() == size_t(n) * n * texelBytes(fm)) { write(i, d.data(), d.size()); genMips(i); } else { fprintf(stderr, "witness: %s missing\n", f); now([&](VkCommandBuffer c) { clear(c, i); }); } return i; };
  o.foil = map("foil.rgba16f", 2048, VK_FORMAT_R16G16B16A16_SFLOAT); o.scratch = map("scratch.rg8", 1024, VK_FORMAT_R8G8_UNORM); o.face = map("moonface.rgba16f", 2048, VK_FORMAT_R16G16B16A16_SFLOAT); { ImgDesc n; n.w = n.h = n.d = 128; n.f = VK_FORMAT_R8G8B8A8_UNORM; o.noise = image(n); struct { int d, n; } pc = {o.noise.u[0], 128}; now([&](VkCommandBuffer c) { run(c, comp("common/noise3d.comp"), pc, 32, 32, 32); }); }
  const VkFormat H = VK_FORMAT_R16G16B16A16_SFLOAT; int w = g.w, h = g.h, w2 = (w + 1) / 2, h2 = (h + 1) / 2; o.layer = image2(w, h, H); o.sharp = image2(w, h, H); o.depth = image2(w, h, VK_FORMAT_R32_SFLOAT); o.half_ = image2(w2, h2, H, 6); o.coc = image2(w2, h2, VK_FORMAT_R16G16_SFLOAT, 6); o.near_ = image2(w2, h2, H); o.far_ = image2(w2, h2, H); o.params = buffer(2048, UPLOAD); o.aa.init(w, h);
  int pw = int(w * 1.12f) / 8 * 8, ph = int(h * 1.12f) / 8 * 8; o.pic = image2(pw, ph, H, 1, true); o.picZ = image2(pw, ph, VK_FORMAT_R32_SFLOAT); o.ring = image2(512, 128, H);
  for (int i = 1; i <= SHOTS; i++) { o.place(i); ready[i] = o.s[i].pose && (!only || atoi(only) == 93 + bar(i)); }
}
Witness::View Witness::view(int i, double t) {
  auto& o = *p; const Shot& q = o.s[i]; Cam c = o.cam(o.pose(i, o.baking ? at(from(i) + (to(i) - from(i)) * q.skyAt) : t)); View v; v.glow = q.glow; v.storm = q.storm; v.fall = q.fall; v.pos = q.at; v.at = o.out(q, c.fwd()); v.up = o.out(q, c.upv()); v.fov = c.fov; if (o.baking) v.fov = 2 * std::atan(std::tan(c.fov * kPi / 360) * q.wider) * 180 / kPi; return v;
}

void Witness::prepare(int shot, const std::function<void(Frame&)>& draw) {
  auto& o = *p; const int k = bar(shot); Shot& q = o.s[shot]; o.baking = shot; ImgDesc d; d.w = d.h = q.cubeSize; d.layers = 6; d.cube = true; d.mips = q.cubeSize > 512 ? 8 : 7; q.cube = image(d); if (q.zoom > 0) q.zoomed = image2(q.zoomSize, q.zoomSize, VK_FORMAT_R16G16B16A16_SFLOAT, 8); q.back = image2(o.pic.w, o.pic.hgt, VK_FORMAT_R16G16B16A16_SFLOAT); q.there = q.file && q.craft.describe(q.file); if (!q.there && !q.moonShot) fprintf(stderr, "witness: bar %d without its craft\n", 93 + k);
  now([&](VkCommandBuffer c) { Frame f; f.c = c; f.slot = 0; f.t = at(from(shot) + (to(shot) - from(shot)) * q.skyAt); f.w = o.pic.w; f.h = o.pic.hgt; f.hdr = o.pic; f.depth = o.picZ; draw(f); });
  if (q.there) {
    if (q.tweak) q.tweak(q.craft);
    if (q.craft.info["retro"]["array"].set) { std::vector<u8> x; if (readFile(assetPath("craft/" + q.craft.info["retro"]["array"]["file"].s), x)) { float r = q.craft.info["retro"]["exact"]["face_radius_mm"].num(19.05f) * .001f; for (size_t i = 28; i + 4 <= x.size(); i += 48) memcpy(&x[i], &r, 4); q.extra = buffer(x); } }
    // Mesh, cut finer where the lens sees it, with the light that wanders about in it: kept on disk, since it takes seconds to make
    typedef Craft::Vtx V; Craft& cr = q.craft; const Pose ps = o.pose(shot, at(mid(shot))); u64 key = 1469598103934665603ull + 8;      // + a number that grows when this code changes the mesh
    std::vector<u8> x; auto hash = [&](const void* a, size_t m) { const u8* p = (const u8*)a; for (; m >= 8; m -= 8, p += 8) { u64 v; memcpy(&v, p, 8); key = (key ^ v) * 1099511628211ull; key ^= key >> 29; } for (; m; m--) key = (key ^ *p++) * 1099511628211ull; }; auto file = [&](const std::string& f) { if (readFile(f, x)) hash(x.data(), x.size()); };
    std::error_code gone; { const std::string model = g.root + "/assets/craft/" + q.file + ".rtm"; long long is[2] = {(long long)std::filesystem::file_size(model, gone), 0}; if (!gone) is[1] = std::filesystem::last_write_time(model, gone).time_since_epoch().count(); hash(is, 16); }      // gone: a finished copy of the film comes without the models, then the kept mesh is right as it is
    file(assetPath(std::string("craft/") + q.file + ".json")); for (const char* sp : {"witness_bake.comp", "witness_back.comp", "witness_ring.comp", "witness_seen.comp"}) file(g.root + "/build/spv/space/" + sp + ".spv"); for (double v : {ps.mm, ps.roll}) hash(&v, 8); hash(&ps.pos, 36); hash(&q.fine, 4); hash(q.craft.mats.data(), q.craft.mats.size() * sizeof(Craft::Mat)); for (bool v : q.craft.bent) hash(&v, 1); if (q.hide) hash(q.hide, strlen(q.hide)); hash(&q.L, 12); hash(q.sky, 36); for (float v : {q.ring, q.warm, q.lights, q.moon, q.glow}) hash(&v, 4);
    const std::string cache = assetPath("craft/shot_" + std::to_string(93 + k) + (shot > 10 ? "a" : "") + ".bin"); struct Head { u64 key; u32 nv, nt; } hd;
    std::vector<float> seen; auto look = [&](const V* v, u32 n) { Cam c = o.cam(ps); f3 a = q.way(c), f = c.fwd(), x = c.right(), y = c.upv(); float ty = std::tan(c.fov * kPi / 360), tx = ty * g.w / g.h; for (u32 i = 0; i < n; i += 5) { f3 d = v[i].p - ps.pos; float z = ::dot(d, f); if (z > .01f && std::abs(::dot(d, x)) < z * tx && std::abs(::dot(d, y)) < z * ty) seen.push_back(::dot(v[i].p, a)); } };      // how far along the front's way everything in the picture lies
    if (!gpu::hook("REBAKE") && readFile(cache, x) && x.size() > sizeof hd && (memcpy(&hd, x.data(), sizeof hd), hd.key == key || gone)) { const V* v = (const V*)(x.data() + sizeof hd); const u32* i = (const u32*)(v + hd.nv); cr.upload(v, hd.nv, i, i + hd.nt * 3ull, hd.nt); look(v, hd.nv); if (cr.info["retro"].set && !q.extra.a) q.extra = buffer(cr.cubes(v, i, i + hd.nt * 3ull, hd.nt)); }
    else if (cr.read(q.file)) {
      if (q.hide) cr.drop(q.hide);
      Cam c = o.cam(ps); float ty = std::tan(c.fov * kPi / 360), tx = ty * g.w / g.h; cr.refine(ps.pos, c.fwd(), 1 / std::sqrt(1 + tx * tx + ty * ty) - .05f, q.fine, .006f, cr.mesh.id.size() + 600000); std::vector<V> v = cr.vertices(); const u32 n = u32(v.size()); hd = {key, n, u32(cr.mesh.id.size())}; cr.upload(v.data(), n, cr.mesh.idx.data(), cr.mesh.id.data(), hd.nt); if (cr.info["retro"].set && !q.extra.a) q.extra = buffer(cr.cubes(v.data(), cr.mesh.idx.data(), cr.mesh.id.data(), hd.nt));
      Buf A = buffer(n * 24ull), B = buffer(n * 24ull); struct { u64 b, from, to; u32 first, count; int rays, pass; } pc = {o.put(0, o.fill(shot, at(mid(shot)), c, g.w, g.h)), A.a, B.a, 0, 0, 384, 0};
      for (; pc.pass < 3; pc.pass++, std::swap(pc.from, pc.to)) for (pc.first = 0; pc.first < n; pc.first += 1 << 15) { pc.count = std::min(1u << 15, n - pc.first); now([&](VkCommandBuffer c) { run(c, comp("space/witness_bake.comp"), pc, (pc.count + 63) / 64); }); }
      std::vector<f3> r(n * 2ull); read(pc.from == A.a ? A : B, r.data(), n * 24ull); for (u32 i = 0; i < n; i++) { v[i].bounce = rgb9e5(r[i * 2ull]); v[i].rest = rgb9e5(r[i * 2ull + 1]); } free(A); free(B);
      {                                                // most of a craft never shows, neither straight nor in a mirror nor by its shadow: rays tell what does, the rest stays out of the card's memory
        const int N = 256, SW = 3840, SH = 2160; std::vector<u32> zero(std::max(hd.nt / 32 + 1, u32(N * N * N / 32))); Buf T = buffer(hd.nt / 32 * 4ull + 4, GPU, zero.data()), C = buffer(N * N * N / 8, GPU, zero.data()); struct { u64 b, tri, cell; f3 lo, size; int n, turn; } se = {0, T.a, C.a, cr.lo, (cr.hi - cr.lo) * (1.f / N) + f3(1e-5f), N, 0};
        for (; se.turn < 5; se.turn++) { double t = at(from(shot) + (to(shot) - from(shot)) * .25 * se.turn); se.b = o.put(0, o.fill(shot, t, o.cam(o.pose(shot, t)), SW, SH)); now([&](VkCommandBuffer c) { runPx(c, comp("space/witness_seen.comp"), se, SW, SH); }); }          // always as many rays as a 4K picture has: what is kept on disk is used at every size
        std::vector<u32> tri(hd.nt / 32 + 1), cell(N * N * N / 32), to(n, ~0u), idx, id; std::vector<bool> near(N * N * N); std::vector<V> w; read(T, tri.data(), T.size); read(C, cell.data(), C.size); free(T); free(C);
        for (int i = 0; i < N * N * N; i++) if (cell[i >> 5] >> (i & 31) & 1) { int x = i % N, y = i / N % N, z = i / N / N; for (int j = 0; j < 27; j++) { int a = x + j % 3 - 1, b = y + j / 3 % 3 - 1, c = z + j / 9 - 1; if (std::min({a, b, c}) >= 0 && std::max({a, b, c}) < N) near[a + N * (b + N * size_t(c))] = true; } }
        auto in = [&](f3 p) { f3 a = p - cr.lo; auto c = [&](float x, float y) { return std::min(N - 1, std::max(0, int(x / y))); }; return bool(near[c(a.x, se.size.x) + N * (c(a.y, se.size.y) + N * size_t(c(a.z, se.size.z)))]); };
        f3 front[4], axis[4]; if (q.eye) for (size_t i = 0; i < 4; i++) { const Json& a = cr.info["lens"]["cameras"][i]; front[i] = a["vertex"].vec({}); axis[i] = a["axis"].vec({}); }
        auto depth = [&](f3 p, int but) { for (int i = 0; i < 4 * q.eye; i++) { f3 a = p - front[i]; float z = -::dot(a, axis[i]); if (i != but && z > -.02f && z < .26f && ::len(a + axis[i] * z) < .12f) return z; } return -1.f; };      // how far behind the front glass of a lens. There the rays above don't bend as they should and miss some of it, so all of it stays, or gaps would show
        const u32 black = q.eye ? u32(&cr.of(10) - cr.mats.data()) : 0;      // the three lenses that the picture only passes are dark inside: a gold plate behind their detectors would fill the glass. The foil between them is outside
        for (u32 t = 0; t < hd.nt; t++) { const u32* i = &cr.mesh.idx[t * 3ull]; f3 a = v[i[0]].p, b = v[i[1]].p, c = v[i[2]].p; if (!(tri[t >> 5] >> (t & 31) & 1) && cr.mats[cr.mesh.id[t] & 255].kind != Craft::RETRO && !in(a) && !in(b) && !in(c) && !in((a + b + c) * (1 / 3.f)) && depth(a, -1) < -.02f) continue; id.push_back(depth(a, 2) > .15f && cr.mats[cr.mesh.id[t] & 255].kind != Craft::FOIL ? black : cr.mesh.id[t]); for (int j = 0; j < 3; j++) { u32& x = to[i[j]]; if (x == ~0u) x = u32(w.size()), w.push_back(v[i[j]]); idx.push_back(x); } }
        fprintf(stderr, "witness: bar %d needs %zu of %u triangles\n", 93 + k, id.size(), hd.nt); v.swap(w); cr.mesh.idx.swap(idx); cr.mesh.id.swap(id); hd.nv = u32(v.size()); hd.nt = u32(cr.mesh.id.size()); }
      cr.upload(v.data(), hd.nv, cr.mesh.idx.data(), cr.mesh.id.data(), hd.nt); look(v.data(), hd.nv);
      if (FILE* f = fopen((cache + ".part").c_str(), "wb")) { fwrite(&hd, 1, sizeof hd, f); fwrite(v.data(), sizeof(V), v.size(), f); fwrite(cr.mesh.idx.data(), 4, cr.mesh.idx.size(), f); fwrite(cr.mesh.id.data(), 4, hd.nt, f); if (!fclose(f)) std::filesystem::rename(cache + ".part", cache, gone); } cr.mesh = Mesh(); }
    if (seen.size() > 50 && !q.reach.x) { auto part = [&](double k) { auto i = seen.begin() + long(k * double(seen.size() - 1)); std::nth_element(seen.begin(), i, seen.end()); return *i; }; float a = part(.02), b = part(.98); q.reach = {a, b}; }
    { f3 m = o.in(q, F(norm(o.moon - q.at))); fprintf(stderr, "witness: bar %d, %s, %u vertices, %u triangles; light from %.3f %.3f %.3f, Moon at %.3f %.3f %.3f\n", 93 + k, q.file, cr.nv, cr.nt, q.L.x, q.L.y, q.L.z, m.x, m.y, m.z); } }
  { D3 c = norm(q.at * -1), e = norm(norm(o.sun) - c * dot(norm(o.sun), c)); double a = std::asin(6400 / len(q.at)); f3 l = o.in(q, F(c * std::cos(a) + e * std::sin(a))); if (gpu::hook("WINFO")) fprintf(stderr, "bar %d: mesh %.0f MB, its tree %.0f MB\n", 93 + k, (q.craft.v.size + q.craft.i.size + q.craft.m.size) / 1e6, q.craft.as.buf.size / 1e6), fprintf(stderr, "bar %d: the limb nearest to the Sun is at %.4f %.4f %.4f, the Earth's radius %.3f degrees\n", 93 + k, l.x, l.y, l.z, a * 180 / kPi); }
  o.baking = 0; for (int j = shot + 1; j <= SHOTS; j++) if (ready[j]) return; free(o.pic); free(o.picZ); free(o.ring);      // that was the last one
}

void Witness::render(Frame& f, int shot, u64 sky, const std::function<void(Frame&)>& stars) {
  auto& o = *p; const int k = bar(shot); Shot& q = o.s[shot]; VkCommandBuffer c = f.c;
  if (o.baking) {                                      // the ring of twilight as a table, the sky as a cube for the mirrors and as a picture, that one spread over the lens's opening
    Cam cm = o.cam(o.pose(shot, f.t)); struct { u64 b; f3 pos, ax[3]; float tx, ty; int w, h, mode, dst, ring, spp; f3 ringGain; float lights, moonGain, turn; int depth; } s{}; s.b = sky; s.pos = F(q.at); s.ringGain = f3(1 + .5f * q.warm, 1 - .18f * q.warm, 1 - .62f * q.warm) * q.ring; s.lights = q.lights; s.moonGain = q.moon; s.ring = o.ring.s; s.spp = 4;
    s.w = o.ring.w; s.h = o.ring.hgt; s.dst = o.ring.u[0]; runPx(c, comp("space/witness_ring.comp"), s, s.w, s.h); barrier(c); Pipe* pb = comp("space/witness_back.comp");
    s.ax[0] = q.sky[0]; s.ax[1] = q.sky[1]; s.ax[2] = q.sky[2]; s.mode = 1; s.w = s.h = q.cubeSize; s.dst = q.cube.u[0]; run(c, pb, s, q.cubeSize / 8, q.cubeSize / 8, 6); barrier(c); genMips(c, q.cube); barrier(c);
    q.bF = o.out(q, cm.fwd()); q.bR = o.out(q, cm.right()); q.bU = o.out(q, cm.upv()); q.by = std::tan(cm.fov * kPi / 360) * q.wider; q.bx = q.by * f.w / f.h; s.mode = 0;
    if (q.zoom > 0) { q.zF = q.zoomAt == Shot::BELOW ? q.sky[1] * -1.f : F(norm(q.zoomAt == Shot::ISTANBUL ? o.ist - q.at : q.at * -1)); q.zR = ::norm(::cross(q.zF, q.sky[0])); q.zU = ::cross(q.zR, q.zF); auto k = s; k.ax[0] = q.zR; k.ax[1] = q.zU; k.ax[2] = q.zF; k.tx = k.ty = std::tan(float(q.zoom * kPi / 180)); k.w = k.h = q.zoomSize; k.dst = q.zoomed.u[0]; k.depth = -1; runPx(c, pb, k, k.w, k.h); barrier(c); genMips(c, q.zoomed); barrier(c); }
    s.w = f.w; s.h = f.h; s.dst = f.hdr.u[0]; s.depth = f.depth.u[0]; s.ax[0] = q.bR; s.ax[1] = q.bU; s.ax[2] = q.bF; s.tx = q.bx; s.ty = q.by; runPx(c, pb, s, f.w, f.h); barrier(c); stars(f); barrier(c);
    float r = .5f * cm.lens / cm.focus / (2 * q.by / f.h); struct { int src, dst, w, h; float r, cat, clip; } bl = {f.hdr.s, q.back.u[0], f.w, f.h, r, .22f, 1e4f}; runPx(c, comp("space/witness_blur.comp"), bl, f.w, f.h); barrier(c); return; }
  Cam cm = o.cam(o.pose(shot, f.t)); Params w = o.fill(shot, f.t, cm, f.w, f.h); float e = o.light(k, f.t);
  { f3 v = q.L; float z = ::dot(v, w.fwd); w.srcR = std::max(.8f * f.h / 720.f, .5f * w.lens / w.focus / w.px); w.src = {(::dot(v, w.right) / (z * w.tx) * .5f + .5f) * f.w, (.5f - ::dot(v, w.up) / (z * w.ty) * .5f) * f.h}; w.srcI = z > 0 && q.star > 0 ? q.star * e * (f.h * f.h / 518400.f) / (w.srcR * w.srcR) : 0; }
  { Cam c1 = o.cam(o.pose(shot, f.t + .005)); w.pos1 = c1.pos; w.fwd1 = c1.fwd(); w.right1 = c1.right(); w.up1 = c1.upv(); w.ty1 = std::tan(c1.fov * kPi / 360); w.tx1 = w.ty1 * f.w / f.h; }
  u64 wa = o.put(f.slot, w);
  if (q.moonShot) {
    D3 m = (o.moon - q.at) * std::exp(-.36 * (mus::bars(f.t) - 103)), sh = o.moon - norm(o.sun) * dot(o.moon, norm(o.sun)); const float la = -82.33f * kPi / 180, lo = 4.02f * kPi / 180; f3 x = {std::cos(la) * std::cos(lo), std::cos(la) * std::sin(lo), std::sin(la)}; const float* M = o.moonM; float x103 = float(f.t - at(103.25));
    struct { u64 b; f3 moon, axis; float frame[9]; int face, dst; float copper, call; f3 site; } pc{}; pc.b = wa; pc.moon = F(m); pc.axis = F(sh); memcpy(pc.frame, M, 36); pc.face = o.face.s; pc.dst = f.hdr.u[0]; pc.copper = .55f; pc.call = x103 > -1e-4f ? 40 * std::exp(-x103 / .12f) : 0; pc.site = {M[0] * x.x + M[3] * x.y + M[6] * x.z, M[1] * x.x + M[4] * x.y + M[7] * x.z, M[2] * x.x + M[5] * x.y + M[8] * x.z};
    runPx(c, comp("space/witness_moon.comp"), pc, f.w, f.h); barrier(c); stamp(c, "moon"); }
  else { struct { u64 b; int dst, depth, id; u64 list; } pc = {wa, o.layer.u[0], o.depth.u[0], o.aa.id.u[0], o.aa.list.a};
  if (q.there) { o.aa.begin(c); runPx(c, comp("space/witness.comp"), pc, f.w, f.h); barrier(c); stamp(c, "craft"); struct { u64 b; int src, id; u64 list; float contrast; } ed = {wa, o.layer.s, o.aa.id.s, o.aa.list.a, .10f}; runPx(c, comp("space/witness_edges.comp"), ed, f.w, f.h); barrier(c); o.aa.more(c, comp("space/witness_edge.comp"), pc); barrier(c); stamp(c, "craft edges"); }
  else { clear(c, o.layer); clear(c, o.depth, 1e30f); barrier(c); }
  struct { u64 b; int mode, src, depth, half_, coc, near_, far_, dst, live; } l = {wa, 0, o.layer.s, o.depth.s, o.half_.u[0], o.coc.u[0], 0, 0, 0, -1}; Pipe* pl = comp("space/witness_lens.comp"); runPx(c, pl, l, o.half_.w, o.half_.hgt); barrier(c); genMips(c, o.half_); genMips(c, o.coc); barrier(c);
  l.mode = 1; l.src = o.half_.s; l.depth = o.coc.s; l.coc = o.coc.s; l.near_ = o.near_.u[0]; l.far_ = o.far_.u[0]; runPx(c, pl, l, o.half_.w, o.half_.hgt); barrier(c); l.mode = 2; l.src = o.layer.s; l.depth = o.depth.s; l.near_ = o.near_.s; l.far_ = o.far_.s; l.dst = o.sharp.u[0]; runPx(c, pl, l, f.w, f.h); barrier(c); struct { u64 b; int src, depth, dst; } sh = {wa, o.sharp.s, o.depth.s, f.hdr.u[0]}; runPx(c, comp("space/witness_shutter.comp"), sh, f.w, f.h); barrier(c); stamp(c, "lens"); }
  clear(c, f.depth, 1e30f); Look& k_ = f.look; k_ = Look(); k_.exposure = q.exposure; k_.scale = 2048 / double(1 << k); k_.glare = q.glare; k_.grain = .03f;
  // whom the light will meet, and how far it is; the number stands still once it's there
  const double first = hits(k)[0]; const bool here = f.t >= at(first) - 1e-4; double b = std::min(mus::bars(f.t), first) - 93 - k, km = STEP * (double(1 << k) * (1 + b) - 1) * (k == 10 ? 384409 / 384164. : 1); char d[32]; snprintf(d, sizeof d, "%d", int(km + .5)); std::string num; for (int i = 0, n = int(strlen(d)); i < n; i++) { num += d[i]; if ((n - i - 1) % 3 == 0 && i + 1 < n) num += " "; } k_.text.push_back({num + " KM FROM ISTANBUL", 1856, 1018, 35, 1.9f, .92f, 0, 1});
  k_.text.push_back({q.name, 1856, 968, 43, 2.6f, here ? .95f : .6f, 0, 1});
}
