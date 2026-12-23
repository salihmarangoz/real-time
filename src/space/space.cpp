// Parts 6 and 7: the edge of space, the countdown, real time, the Moon, the end.
// Lengths in km, Earth-fixed frame of 18 November 2040, 19:11 UTC, positions in double precision here,
// single precision on the GPU.
#include "../core/aa.h"
#include "../core/world.h"
#include "moon.h"
#include "sprites.h"
#include "tops.h"
#include "witness.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <tuple>
using namespace gpu;

namespace {
struct d3 { double x = 0, y = 0, z = 0; operator f3() const { return {float(x), float(y), float(z)}; } };
d3 operator+(d3 a, d3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
d3 operator-(d3 a, d3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
d3 operator*(d3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(d3 a, d3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
d3 cross(d3 a, d3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double len(d3 a) { return std::sqrt(dot(a, a)); }
d3 norm(d3 a) { return a * (1 / len(a)); }
const double RE = 6371, C = 299792.458, DEG = 3.14159265358979 / 180;
d3 geo(double lat, double lon, double alt = 0) { double a = lat * DEG, o = lon * DEG; return d3{std::cos(a) * std::cos(o), std::cos(a) * std::sin(o), std::sin(a)} * (RE + alt); }
// a step from p along the ground: east, north, up in km
d3 from(d3 p, double e, double n, double u) { d3 U = norm(p), E = norm(cross({0, 0, 1}, U)), N = cross(U, E); return p + E * e + N * n + U * u; }

double lens(double mm) { return 2 * std::atan(10.125 / mm) / DEG; }                      // vertical angle of view, 36 mm film
double at(double bar) { return mus::bar(bar); }

struct GStroke { f3 p; float R = 0, amp = 0; };
struct Params {                                  // matches shaders/space/scene.glsl (scalar layout)
  f3 pos, fwd, right, up; float tx, ty; int proj, w, h, frame; float exposure, px; f3 sun; float sunE; f3 moon; float moonE; float icrs[9], moonM[9];
  f3 S; float flash, falloff; WaveRef wave; GStroke el[4]; float elves, airglow, lights, ambient, haze, stars, milky;
  int tDay, tNight, tCloud, tHeight, tNoise, tTrans, tMulti, tMilky, tMoon, tDayR, tNightR, tHeightR, tInner, tStorm, tStormD, tHorizon; f4 region, inner; f3 stormC, stormE, stormN; float moonFlash, spot, shell, shellMove, shellGain; int nFar, tTops, nPuff; float rate; f4 far[24]; f4 puff[24]; float puffK[24];
}; static_assert(sizeof(Params) <= 4096, "one slot of the parameter buffer");
struct Ring { d3 p; double t = 0; float amp = 0; };                // a stroke below the ionosphere, t: when it struck (seconds of demo time)
struct Sprite { int shape; double e, n; double t; float gain = 1, speed = 24; };          // which of the grown shapes, where (km from the cistern), when it starts; its streamers run speed km per second of demo time
struct Cell { double t, e, n, alt; float gain = 1; };         // a stroke inside the anvil: when, where from the camera's place on it (km)
struct Far { d3 dir; float I; };                 // lightning somewhere else in the world: where, how bright now
struct Setup {                                   // what a shot decides
  d3 pos, at, up; double fov = 40, roll = 0; int proj = 0; double scale = 1; float exposure = 1;
  d3 S; float flash = 0, falloff = 1; Ring el[4]; float elves = 0, airglow = 0, lights = 1, ambient = 0, haze = 0, stars = 0, milky = 0, sunE = 0, moonE = 0, moonFlash = 0; std::vector<Sprite> sprite; Look look; bool onMoon = false, blank = false; float spot = 0, shell = 0, shellGain = 0; MoonLook ground; std::vector<Far> thunder; std::vector<Cell> cell; bool onTop = false; f3 at_; float sky = 0; int witness = 0;
};
// Above the storm, km on its map (tops.h): the strokes whose pulse opens a red ring 2.85 beats later, 89 km above them, and the sprites: which of the grown shapes, where, when
const struct { double b; float e, n; } RINGS[] = {{88, 196, -36}, {89.25, 34, -9}, {91.25, 100, -30}};
const struct { int shape; float e, n; double b; float size; } SPRITES[] = {{0, 150, -44, 91, 1.4f}, {1, 178, -78, 91.25, 1}, {3, 158, -70, 91.5, .7f}, {6, 164, -62, 91.5, .7f}, {4, 146, -14, 92, 1.2f}, {2, 166, -104, 92.25, .8f}, {5, 160, 24, 92.5, .75f}};
struct Hit { double t; f3 c; double rise, hold, tail; };                              // one flash of the source, seconds
struct Shot { double b0, b1; std::vector<Hit> hits; double range; std::function<void(double, double, Setup&)> f; Groove g; };       // (u in 0..1, t in seconds, out)

struct Space : World {
  Aa aa; Pipe *pMain, *pEdge, *pPoint, *pStreamer; std::vector<std::pair<Buf, u32>> shapes; Img day, night, cloud, height, dayR, nightR, heightR, inner, stormTop, stormDepth, horizon, noise, trans, multi, milky, moonMap; Buf params, stars; u32 nStars = 0; Wave wave; std::vector<Shot> shots; std::map<std::string, std::vector<double>> eph; Moon lunar; Witness witness; Tops tops;
  d3 moon, sun, sunKm, ist; f4 regionBox, innerBox; float icrs[9], moonM[9];
  f3 earthDir, stormDir; float earthR; d3 sitePos, siteAx[3];            // the camera's place on the Moon: position, and east, up, south in the Earth-fixed frame

  bool lite = gpu::hook("LITE");                    // for quick work on the countdown: maps of half the size, no Moon
  // a map without header from assets/space; alpha: a second, one-byte map for the fourth channel
  Img raw(const char* file, int w, int h, VkFormat f, const char* alpha = nullptr) {
    std::vector<u8> d, a; if (!readFile(assetPath(std::string("space/") + file), d) || d.size() != size_t(w) * h * texelBytes(f)) { fprintf(stderr, "space: %s missing\n", file); return Img{}; }
    if (alpha && readFile(assetPath(std::string("space/") + alpha), a)) for (size_t i = 0; i < size_t(w) * h; i++) d[i * 4 + 3] = a[i];
    if (lite) { int n = texelBytes(f); std::vector<u8> q(size_t(w / 2) * (h / 2) * n); w /= 2; h /= 2; for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) memcpy(&q[(size_t(y) * w + x) * n], &d[(size_t(y) * 4 * w + x * 2) * n], n); d.swap(q); }
    Img i = image2(w, h, f, mipCount(w, h)); write(i, d.data(), d.size()); genMips(i); return i; }
  // The storm: height and depth of its cloud, and for every direction from Istanbul the steepest slope met up to each distance, for shadows (see stormShade)
  void stormMaps() {
    const int M = 8192, A = 4096, R = 1024; std::vector<u8> t, q; if (!readFile(assetPath("space/storm/top_lin.r16"), t) || !readFile(assetPath("space/storm/depth_sqrt.r8"), q) || t.size() != size_t(M) * M * 2 || q.size() != size_t(M) * M) { fprintf(stderr, "space: storm missing\n"); return; }
    stormTop = image2(M, M, VK_FORMAT_R16_UNORM, mipCount(M, M)); write(stormTop, t.data(), t.size()); genMips(stormTop); stormDepth = image2(M, M, VK_FORMAT_R8_UNORM, mipCount(M, M)); write(stormDepth, q.data(), q.size()); genMips(stormDepth);
    std::vector<float> h(size_t(A) * R); const u16* z = (const u16*)t.data();
    for (int a = 0; a < A; a++) { double an = 2 * kPi * (a + .5) / A, c = std::cos(an), s = std::sin(an), m = -9; for (int i = 0; i < R; i++) { double r = 600. * (i + .5) / R; int x = int((r * c / 1200 + .5) * M), y = int((.5 - r * s / 1200) * M); if (x >= 0 && y >= 0 && x < M && y < M && r > 6) { size_t k = size_t(y) * M + x; double d = q[k] / 255., top = d * d * 200 > .8 ? z[k] / 4000. : 0; m = std::max(m, (top - r * r / (2 * RE) - 16) / r); } h[size_t(a) * R + i] = float(m); } }
    horizon = image2(R, A, VK_FORMAT_R32_SFLOAT); write(horizon, h.data(), h.size() * 4);
  }
  Buf table(const char* file, u32& n) { std::vector<u8> d; if (!readFile(assetPath(std::string("space/") + file), d)) { fprintf(stderr, "space: %s missing\n", file); n = 0; return buffer(16); } n = u32(d.size() / 20); return buffer(d); }

  void load() override {
    std::ifstream e(assetPath("space/ephem.txt")); std::string line; while (std::getline(e, line)) { std::istringstream s(line); std::string k; s >> k; double x; while (s >> x) eph[k].push_back(x); }
    auto v = [&](const char* k) { auto& a = eph[k]; if (a.size() < 3) { fprintf(stderr, "space: ephem.txt lacks %s\n", k); a = {1, 0, 0}; } return d3{a[0], a[1], a[2]}; }; moon = v("moon"); sunKm = v("sun"); sun = norm(sunKm); ist = geo(41.008, 28.978);
    auto m = [&](const char* k, float* o) { auto& a = eph[k]; a.resize(9); for (int i = 0; i < 9; i++) o[i] = float(a[i % 3 * 3 + i / 3]); }; m("icrs", icrs); m("moonframe", moonM);
    auto box = [](double w, double s, double e, double n) { return f4(float(w * DEG), float(s * DEG), float(e * DEG), float(n * DEG)); }; const VkFormat C4 = VK_FORMAT_R8G8B8A8_SRGB, R16 = VK_FORMAT_R16_UNORM, R8 = VK_FORMAT_R8_UNORM;
    day = raw("earth/day_world.rgba8", 8192, 4096, C4, "earth/water_world_lin.r8"); progress(.1f); night = raw("earth/night_world_lin.r16", 16384, 8192, R16); progress(.2f); cloud = raw("earth/clouds_world_lin.r8", 16384, 8192, R8); height = raw("earth/height_world_lin.r16", 8192, 4096, R16); progress(.3f);
    dayR = raw("cat_day_region.rgba8", 4800, 2880, C4); nightR = raw("earth/night_region_lin.r16", 9600, 5760, R16); heightR = raw("earth/height_region_lin.r16", 9600, 5760, R16); milky = raw("cat_milky.rgba16f", 4096, 2048, VK_FORMAT_R16G16B16A16_SFLOAT); moonMap = raw("cat_moon.rgba8", 2048, 1024, C4); inner = raw("earth/night_inner_lin.r16", 8192, 8192, R16); regionBox = box(10, 28, 50, 52); innerBox = box(23, 36.5, 35, 45.5); progress(.5f);
    stormMaps(); progress(.6f);
    ImgDesc nd; nd.w = nd.h = nd.d = 128; nd.f = VK_FORMAT_R8G8B8A8_UNORM; noise = image(nd); trans = image2(256, 64, VK_FORMAT_R16G16B16A16_SFLOAT); multi = image2(32, 32, VK_FORMAT_R16G16B16A16_SFLOAT); params = buffer(4096 * 2, UPLOAD);
    { struct { int d, n; } pc = {noise.u[0], 128}; now([&](VkCommandBuffer c) { run(c, comp("common/noise3d.comp"), pc, 32, 32, 32); }); int t = trans.u[0]; now([&](VkCommandBuffer c) { run(c, comp("space/trans.comp"), t, 32, 8); }); Params p{}; p.tTrans = trans.s; memcpy(params.p, &p, sizeof p); struct { u64 b; int d; } q = {params.a, multi.u[0]}; now([&](VkCommandBuffer c) { run(c, comp("space/multi.comp"), q, 4, 4); }); }
    tops.load(flashes(), g.w, g.h);
    stars = table("cat_stars.bin", nStars); progress(.8f); wave.init(); aa.init(g.w, g.h);
    pMain = comp("space/main.comp"); pEdge = comp("space/main_edge.comp"); GfxDesc d; d.vs = "space/points.vert"; d.fs = "space/points.frag"; d.color = {VK_FORMAT_R16G16B16A16_SFLOAT}; d.blend = 1; d.topo = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP; pPoint = gfx(d); d.vs = "space/streamer.vert"; d.fs = "space/streamer.frag"; pStreamer = gfx(d);
    for (auto [k, seed, size] : {std::tuple{JELLY, 11u, 1.f}, {CARROT, 23u, 1.f}, {CARROT, 37u, .8f}, {COLUMN, 5u, 1.f}, {JELLY, 58u, 1.f}, {CARROT, 71u, 1.15f}, {COLUMN, 19u, .85f}}) { auto n = makeSprite(k, seed, size); shapes.push_back({buffer(n), u32(n.size())}); }
    site(); witness.load(w3(ist), w3(moon), moonM, w3(sun)); script(); for (auto& s : shots) { s.g.init(mus::bar(s.b0) - 14, mus::bar(s.b1) + 1, .001); for (auto& h : s.hits) s.g.flash(h.t, h.c, h.rise, h.hold, h.tail); s.g.done(); }
    for (int i = 1; i <= Witness::SHOTS; i++) if (witness.wants(i)) witness.prepare(i, [&](Frame& f) { render(f); });
  }
  // the sky over the camera's place on the Moon, in its own frame: x east, y up, z south
  void site() {
    const double lat = -82.33 * DEG, lon = 4.02 * DEG; auto& m = eph["moonframe"]; auto turn = [&](d3 v) { return d3{m[0] * v.x + m[1] * v.y + m[2] * v.z, m[3] * v.x + m[4] * v.y + m[5] * v.z, m[6] * v.x + m[7] * v.y + m[8] * v.z}; };
    d3 U = turn({std::cos(lat) * std::cos(lon), std::cos(lat) * std::sin(lon), std::sin(lat)}), E = turn({-std::sin(lon), std::cos(lon), 0}), N = cross(U, E), S = N * -1, P = moon + U * 1737.4; auto loc = [&](d3 v) { return f3(float(dot(v, E)), float(dot(v, U)), float(dot(v, S))); };
    MoonSky k; d3 e = norm(P * -1), ey = norm(d3{0, 0, 1} - e * e.z), ex = cross(e, ey); k.earth = loc(e); k.ex = loc(ex); k.ey = loc(ey); k.radius = float(std::asin(6376. / len(P))); k.sun = loc(norm(sunKm - P)); k.flash = loc(norm(ist - P)); { d3 pole = {0, -.39778, .91748}, q = d3{icrs[0] * pole.x + icrs[3] * pole.y + icrs[6] * pole.z, icrs[1] * pole.x + icrs[4] * pole.y + icrs[7] * pole.z, icrs[2] * pole.x + icrs[5] * pole.y + icrs[8] * pole.z}, a = norm(cross(q, e)); k.ecliptic = {float(dot(a, ex)), float(dot(a, ey))}; }
    d3 X[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}; for (int i = 0; i < 3; i++) { f3 a = loc(X[i]), b = loc({icrs[i * 3], icrs[i * 3 + 1], icrs[i * 3 + 2]}); memcpy(&k.ecef[i * 3], &a, 12); memcpy(&k.icrs[i * 3], &b, 12); }
    earthDir = k.earth; stormDir = k.flash; earthR = k.radius; sitePos = P; siteAx[0] = E; siteAx[1] = U; siteAx[2] = S; fprintf(stderr, "site: Earth %.2f degrees high, azimuth %.1f from north\n", std::asin(k.earth.y) / DEG, std::atan2(k.earth.x, -k.earth.z) / DEG); if (!lite) lunar.load(k, night, noise, milky);
  }
  // Lightning around the world on that night, about 45 flashes a second (Christian et al. 2003), those on the night side: a few strokes
  // within a third of a second each. t in seconds of real time
  std::vector<Far> thunder(double t) {
    struct R { double lat, lon, dlat, dlon; int n; }; static const R region[] = {{-2, 22, 7, 11, 9}, {-12, 30, 6, 6, 4}, {-1, 104, 5, 8, 7}, {-4, 122, 5, 11, 7}, {9, 84, 5, 7, 4}, {-15, 131, 3, 6, 3}, {38, 19, 3, 5, 2}, {-19, 47, 5, 2, 2}, {4, 73, 4, 6, 2}}; std::vector<Far> v; u32 h = 1;
    for (auto& r : region) for (int i = 0; i < r.n; i++, h += 97) {      // every storm cell flashes again and again, at its own pace
      double pace = 1.1 + 2.4 * hash1(h), n = std::floor(t / pace + hash1(h + 1)), x = t - (n - hash1(h + 1)) * pace; u32 k = h * 7919u + u32(int(n) + 100000) * 104729u; x -= hash1(k) * .5 * pace; if (x < 0 || x > .5) continue; float I = 0; int strokes = 1 + int(hash1(k + 1) * 4); double s = 0; for (int j = 0; j < strokes; j++) { if (x >= s) I += (j ? .6f : 1.f) * float(std::exp(-(x - s) / .035)); s += .04 + .09 * hash1(k + 9 + j); }
      if (I > .01f) v.push_back({norm(geo(r.lat + r.dlat * (2 * hash1(h + 2) - 1) + .4 * hash1(k + 5), r.lon + r.dlon * (2 * hash1(h + 3) - 1) + .4 * hash1(k + 6))), I * (.25f + 1.5f * std::pow(hash1(k + 7), 3.f))}); }
    return v;
  }
  // What the Earth played three beats ago, as light: the music's own events, and the growl's own light. b0: when the shot starts. Where the music has nothing yet,
  // a phrase written by hand stands in (sixteenth, strength)
  float phrase(double t, double b0) {
    const double wait = mus::beat(3), a = at(b0) - wait, s = t - wait; float L = 0; bool any = false; struct Tr { const char* k; float gain, tail; };
    for (auto [k, gain, tail] : {Tr{"strike", 1.2f, .13f}, {"kick", 1, .085f}, {"snare", .8f, .06f}, {"stab", .5f, .09f}, {"call", 1, .12f}, {"answer", 1, .16f}, {"plink", .8f, .1f}, {"thud", .4f, .07f}}) for (auto& e : mus::events(k)) if (e.t >= a - .001 && e.t < a + wait - .001) { any = true; if (e.t <= s) L += gain * e.vel * float(std::exp(-(s - e.t) / tail)); }
    if (any) {                                           // a bass note stops dead, its light dies away
      float bass = 0; for (double x = 0; x < .3 && s - x > a; x += 1 / 240.) bass = std::max(bass, mus::curve("growl", s - x) * float(std::exp(-x / .07))); return L + .5f * bass; }
    struct N { double b0; int at; float v; };
    for (auto [b, k, v] : {N{108.75, 0, 1.2f}, {108.75, 3, .5f}, {108.75, 6, .8f}, {108.75, 8, .95f}, {108.75, 11, .6f}, {110.25, 0, 1}, {110.25, 2, .45f}, {110.25, 4, .6f}, {110.25, 6, .8f}, {110.25, 8, 1}, {110.25, 11, .85f}, {111.75, 0, 1.3f}, {111.75, 2, .5f}, {111.75, 4, .7f}, {111.75, 6, .9f}, {111.75, 7, .5f}, {111.75, 8, 1.2f}, {111.75, 9, .5f}, {111.75, 10, .7f}, {111.75, 11, 1}, {113.25, 4, 1}}) { double x = t - at(b0) - mus::beat(k / 4.); if (b == b0 && x >= 0) L += v * float(std::exp(-x / .095)); } return L;
  }
  // A place on the flat map of the storm (tops.h) and the map's east and north there, carried along the way from its middle, which lies 9 km west of the cistern
  struct Spot { d3 p, e, n; };
  Spot over(double e, double n, double alt) { d3 U = norm(from(ist, -9, -2, 0)), E = norm(cross({0, 0, 1}, U)), N = cross(U, E); double s = std::max(std::hypot(e, n), 1e-6), a = s / RE; e /= s; n /= s; d3 D = E * e + N * n, W = cross(U, D), u = U * std::cos(a) + D * std::sin(a), d = D * std::cos(a) - U * std::sin(a); return {u * (RE + alt), d * e - W * n, d * n + W * e}; }
  static std::vector<Flash> flashes();
  void script();
  static Witness::D3 w3(d3 a) { return {a.x, a.y, a.z}; }
  void points(Frame& f, const Setup& q) {
    if (q.stars <= 0) return; struct { u64 b, d; int depth; float size; } pp = {params.a + 4096 * u64(f.slot), stars.a, f.depth.s, .62f}; beginRender(f.c, {{&f.hdr, false}}); bind(f.c, pPoint);
    push(f.c, &pp, sizeof pp); vkCmdDraw(f.c, 4, nStars, 0, 0); endRender(f.c); barrier(f.c); stamp(f.c, "stars");
  }
  void render(Frame& f) override {
    double b = mus::bars(f.t); Shot* s = nullptr; for (auto& q : shots) if (b >= q.b0 && b < q.b1) s = &q; if (!s) { clear(f.c, f.hdr); clear(f.c, f.depth, 1e30f); f.look.fade = 0; return; }
    auto at = [&](double t) { Setup o; double u = (mus::bars(t) - s->b0) / (s->b1 - s->b0); s->f(std::min(std::max(u, 0.), 1.), t, o); if (len(o.up) == 0) o.up = norm(o.pos); return o; };
    Setup q = at(f.t), q0 = at(f.t - f.shutter); if (const char* e = gpu::hook("CAM")) { double la, lo, al, tla, tlo, tal, fv; if (sscanf(e, "%lf,%lf,%lf,%lf,%lf,%lf,%lf", &la, &lo, &al, &tla, &tlo, &tal, &fv) == 7) { q.pos = geo(la, lo, al); q.at = geo(tla, tlo, tal); q.fov = fv; q.up = std::abs(dot(norm(q.pos), norm(q.at - q.pos))) > .99 ? d3{0, 0, 1} : norm(q.pos); q0 = q; } }
    if (q.blank) { clear(f.c, f.hdr); clear(f.c, f.depth, 1e30f); barrier(f.c); f.look = q.look; f.look.exposure = 1; f.look.grain = .02f; return; }
    if (q.onMoon) {
      lunar.render(f, q.ground, q0.ground); const Cam& c = q.ground.cam; auto out = [&](f3 v) { return f3(siteAx[0] * v.x + siteAx[1] * v.y + siteAx[2] * v.z); }; Params p{}; p.pos = sitePos; p.fwd = out(c.fwd()); p.right = out(c.right()); p.up = out(c.upv()); p.ty = std::tan(c.fov * kPi / 360); p.tx = p.ty * f.w / f.h; p.w = f.w; p.h = f.h; p.exposure = q.ground.exposure; p.px = 2 * p.ty / f.h; p.stars = q.stars; p.tTrans = trans.s;
      memcpy((u8*)params.p + 4096 * f.slot, &p, sizeof p); points(f, q); f.look = q.look; f.look.exposure = q.ground.exposure; f.look.scale = q.scale; return; }
    const double rate = C / q.scale; wave.update(f.c, f.slot, s->g, f.t, f.shutter, rate, float(s->range));
    auto cam = [&](Setup& o) { Cam c; c.pos = o.pos - q.pos; c.at = c.pos + f3(norm(o.at - o.pos)); c.up = o.up; c.fov = float(o.fov); if (o.roll) c.roll(float(o.roll)); return c; }; Cam c = cam(q), c0 = cam(q0);
    Params p{}; p.pos = q.pos; p.fwd = c.fwd(); p.right = c.right(); p.up = c.upv(); p.proj = q.proj; p.ty = float(std::tan(q.fov * DEG / (q.proj ? 4 : 2))); p.tx = p.ty * f.w / f.h; p.w = f.w; p.h = f.h; p.frame = int(f.t * 60); p.exposure = q.exposure; p.px = p.ty * (q.proj ? 4 : 2) / f.h;
    p.sun = sun; p.sunE = q.sunE; p.moon = moon - q.pos; p.moonE = q.moonE; memcpy(p.icrs, icrs, 36); memcpy(p.moonM, moonM, 36); p.S = q.S; p.flash = q.flash; p.falloff = q.falloff; p.wave = ref(wave);
    for (int i = 0; i < 4; i++) p.el[i] = {q.el[i].p, float(std::max(0., f.t - q.el[i].t) * rate), q.el[i].amp}; p.elves = q.elves; p.airglow = q.airglow; p.lights = q.lights; p.ambient = q.ambient; p.haze = q.haze; p.stars = q.stars; p.milky = q.milky;
    p.tDay = day.s; p.tNight = night.s; p.tCloud = cloud.s; p.tHeight = height.s; p.tNoise = noise.s; p.tTrans = trans.s; p.tMulti = multi.s; p.tMilky = milky.s; p.tMoon = moonMap.s; p.tDayR = dayR.s; p.tNightR = nightR.s; p.tHeightR = heightR.s; p.tInner = inner.s; p.tStorm = stormTop.s; p.tStormD = stormDepth.s; p.tHorizon = horizon.s; p.stormC = norm(geo(41, 28.98)); p.stormE = norm(cross({0, 0, 1}, norm(geo(41, 28.98)))); p.stormN = cross(p.stormC, p.stormE); p.region = regionBox; p.inner = innerBox; p.moonFlash = q.moonFlash; p.spot = q.spot; p.shell = q.shell; p.shellMove = float(C * f.shutter); p.shellGain = q.shellGain; for (auto& a : q.thunder) if (p.nFar < 24) p.far[p.nFar++] = f4(f3(a.dir), a.I);
    p.rate = float(rate); p.tTops = -1; if (q.onTop) { Spot h = over(q.at_.x, q.at_.y, q.at_.z); auto in = [&](f3 a) { return f3(dot(a, f3(h.e)), dot(a, f3(h.n)), dot(a, f3(norm(h.p)))); }; p.tTops = tops.view.s;
      TopsLook k{q.at_, in(p.fwd), in(p.right), in(p.up), p.tx, p.ty, f.t, q.scale, f.shutter, q.sky, q.lights, nightR.s, {}, regionBox, {}}; { d3 m = over(0, 0, 0).p; k.mid = {float(std::atan2(m.y, m.x)), float(std::asin(m.z / len(m)))}; } for (auto& a : RINGS) k.red.push_back({{a.e, a.n}, ::at(a.b), .019f, 80, 36, 88, 0}); for (auto& a : SPRITES) k.red.push_back({{a.e, a.n}, ::at(a.b), .055f * a.size, 55, 14, 60, 1.5f}); tops.render(f.c, f.slot, k); }
    { const double D = 4e4 / q.scale;            // light wandering through ice: km^2 per second of demo time
      struct Puff { f4 p; float k; }; std::vector<Puff> v;
      for (auto& a : q.cell) for (auto [late, share] : {std::pair{0., 1.f}, {.14, .6f}, {.45, .38f}}) { double x = f.t - a.t - late + .05; if (x > .0501 && x < 6) v.push_back({f4(f3(from(ist, a.e, a.n, a.alt)), float(a.gain * share * 9 * std::pow(x / .1, -1.5) * std::exp(-x / 2.5))), float(1 / (4 * D * x + 30))}); }
      std::sort(v.begin(), v.end(), [](const Puff& a, const Puff& b) { return a.p.w > b.p.w; }); for (auto& a : v) if (a.p.w -= .003f; p.nPuff < 24 && a.p.w > 0) { p.puffK[p.nPuff] = a.k; p.puff[p.nPuff++] = a.p; } }      // the weakest fade out, none may vanish while it is seen
    memcpy((u8*)params.p + 4096 * f.slot, &p, sizeof p); const u64 pa = params.a + 4096 * u64(f.slot); if (q.witness) { witness.render(f, q.witness, pa, [&](Frame& g) { points(g, q); }); return; }
    struct { u64 b; int hdr, depth, id; u64 list; } pc = {pa, f.hdr.u[0], f.depth.u[0], aa.id.u[0], aa.list.a};
    aa.begin(f.c); runPx(f.c, pMain, pc, f.w, f.h); barrier(f.c); stamp(f.c, "space"); aa.find(f.c, f.hdr, q.exposure); aa.more(f.c, pEdge, pc); barrier(f.c); stamp(f.c, "edges");
    points(f, q);
    if (!q.sprite.empty()) {
      beginRender(f.c, {{&f.hdr, false}}); bind(f.c, pStreamer);
      for (auto& a : q.sprite) { double age = f.t - a.t; if (age <= 0 || age > 9) continue; auto& sh = shapes[a.shape]; d3 at = from(ist, a.e, a.n, 0), U = norm(at), E = norm(cross({0, 0, 1}, U)); struct { u64 b, n; f3 E, N, U, C; float run, age, gain; int depth, last; } pp = {pa, sh.first.a, E, cross(U, E), U, at, float(age * a.speed), float(age), a.gain, f.depth.s, int(sh.second)}; push(f.c, &pp, sizeof pp); vkCmdDraw(f.c, 4, sh.second - 1, 0, 0); }
      endRender(f.c); barrier(f.c); stamp(f.c, "sprites"); }
    f.cam = c; f.cam0 = q.proj ? c : c0; f.look = q.look; f.look.exposure = q.exposure; f.look.scale = q.scale;
  }
};

std::vector<Flash> Space::flashes() {      // each on its beat; only those of 88.0 have begun behind the cut, so that the first picture shows the whole anvil alight
  std::vector<Flash> v = {{at(88) - .10, 14, -7, 9.8f, 3.8f, 60, 9, 1.8f, 3}, {at(88) - .05, 196, -36, 10, 3, 60, 8}, {at(88.5), 4, 23, 9.4f, 1.2f, 140, 7}, {at(90), 21, -6, 10.4f, 2.6f, 150, 9, 1.15f, 1.4f}, {at(90.5), 44, -10, 10, 1.6f, 100, 8}, {at(90.75), 6, 22, 9.4f, .8f, 140, 7}};
  struct { double b; float e, n, z, gain; } run[] = {{89.25, 20, -10, 9.8f, 1.2f}, {89.375, 34, 24, 5.8f, 1}, {89.5, 58, -8, 10, 1.5f}, {89.625, 60, 44, 9.6f, 1.4f}, {89.75, 82, -56, 10, 1.7f}, {89.8125, 112, 12, 10, 1.8f}, {89.875, 150, -40, 10, 2.4f}, {89.9375, 200, 10, 10, 3}};      // one cell after the other, out to the horizon
  for (auto& a : run) v.push_back({at(a.b), a.e, a.n, a.z, a.gain, 40, 7});
  struct { double b; float e, n, gain; } under[] = {{91, 150, -44, 4}, {91.25, 178, -78, 3.5f}, {91.5, 160, -66, 3.5f}, {92, 146, -14, 4}, {92.25, 166, -104, 4}, {92.5, 160, 24, 3.5f}, {91.125, 62, -4, 1.2f}, {91.75, 60, 44, 1.2f}, {92.125, 82, -56, 1.4f}, {92.75, 58, -8, 1.2f}};      // under every sprite its stroke
  for (auto& a : under) v.push_back({at(a.b), a.e, a.n, 10, a.gain, 70, a.gain > 3 ? 14.f : 8.f, 0, a.gain > 3 ? 5.f : 1.f}); return v;
}
void Space::script() {
  auto add = [&](double a, double b, double range, std::vector<Hit> h, std::function<void(double, double, Setup&)> f) { shots.push_back({a, b, h, range, f, {}}); };
  auto night = [](Setup& s) { s.exposure = 1; s.airglow = .0011f; s.stars = 3e-5f; s.milky = .22f; s.moonE = .5f; s.lights = .8f; s.ambient = .0018f; s.look.grain = .03f; s.look.glare = .07f; };      // levels as a fast lens and a sensitive film would see them
  // ---- the edge of space, 1 : 4096, 31.3 km of light per beat
  // Above the storm. Every flash inside the cloud is in one list (flashes()); the strokes whose pulse opens a ring 2.85 beats later, 89 km above them, are in el
  auto ring = [=, this](Setup& s, int i) { s.el[0] = {over(RINGS[i].e, RINGS[i].n, 1).p, at(RINGS[i].b), 1}; };
  auto top = [=, this](Setup& s, f3 where, double az, double tilt, double mm) { night(s); s.scale = 4096; s.onTop = true; s.at_ = where; s.sky = .009f; s.lights = .043f; Spot h = over(where.x, where.y, where.z); d3 U = norm(h.p); az *= DEG; tilt *= DEG;
    s.pos = h.p; s.up = U; s.at = s.pos + (h.e * std::sin(az) + h.n * std::cos(az)) * std::cos(tilt) + U * std::sin(tilt); s.fov = lens(mm); s.elves = .16f; s.stars = 4e-5f; };
  // high and wide, Istanbul in a gap below: flash after flash as far as the horizon, and the whole ring from its first moment
  add(88, 90, 900, {}, [=, this](double u, double t, Setup& s) { top(s, {float(-38 + 8 * u), float(15 - 2 * u), float(28.6 - .8 * u)}, 100, -9 + .6 * u, 20); ring(s, 0); });
  // nearer, over one anvil: the ring of 89.1 opens above our heads and runs to the horizon
  add(90, 91, 900, {}, [=, this](double u, double t, Setup& s) { top(s, {float(-24 + 2.4 * u), float(10 - .6 * u), 26}, 112, 6, 15); ring(s, 1); });
  add(91, 93, 900, {}, [=, this](double u, double t, Setup& s) {
    top(s, {float(-6 + 1.5 * u), 6, 33}, 106, 3.2, 28); auto on = [&](double e, double n) { d3 p = over(e, n, 0).p - ist, U = norm(ist), E = norm(cross({0, 0, 1}, U)); return std::pair{dot(p, E), dot(p, cross(U, E))}; };
    for (auto& a : SPRITES) { auto [x, y] = on(a.e, a.n); s.sprite.push_back({a.shape, x, y, at(a.b == 91 ? 90.93 : a.b), 1}); } ring(s, 2); });      // the first one has begun behind the cut
  // ---- the countdown: one cut a bar, TIME halves. One stroke strikes at 93.0 and we chase its light: first over the storm itself, then from one spacecraft to
  // the next, as far as the Moon (witness.cpp): when bar 93 + k begins it is 250 (2^k - 1) km out
  { const f3 cold(.60f, .77f, 1.f); std::vector<Hit> hits = {{at(93), cold * 2.6f, .03, .02, .08}, {at(93.25), cold * 2.4f, .03, .02, .08}}, light = hits; for (auto& h : hits) light.push_back({h.t, h.c * .09f, .03, .3, .9});      // the current that flows on
    add(93, 94, 1350, light, [=, this](double u, double t, Setup& s) {
      night(s); s.scale = 2048; d3 U = norm(ist), E = norm(cross({0, 0, 1}, U)), N = cross(U, E); double az = (218 + 2.6 * (u - .5)) * DEG, el = 27 * DEG; s.pos = ist + (E * (std::sin(az) * std::cos(el)) + N * (std::cos(az) * std::cos(el)) + U * std::sin(el)) * 294; s.fov = lens(24);
      d3 v = norm(ist - s.pos), up = norm(s.pos), r = norm(cross(v, up)), q = cross(r, v); double ty = std::tan(s.fov * DEG / 2), tx = ty * 16 / 9; s.at = s.pos + norm(v + r * (.10 * tx) + q * (.42 * ty)); s.up = up;
      s.flash = 3.4f; s.falloff = 1.35f; s.haze = .25f; s.elves = .036f; s.sunE = 1; s.airglow = .00032f; s.S = geo(41.008, 28.978, 16); for (int i = 0; i < 2; i++) { s.el[i] = {geo(41.008, 28.978, 1), hits[i].t, i ? .5f : 1}; s.cell.push_back({hits[i].t, 0, 0, 10, 1}); }
      { float k = 0; for (int i = 0; i < 2; i++) if (double x = t - hits[i].t; x >= -1e-3) k += (i ? .45f : 1) * float(std::exp(-std::max(x, 0.) / .085)); s.spot = 70000 * k; }      // the bolt itself blinds the lens for a moment, before its light has spread
      for (Cell a : {Cell{.375, 22, -92, 10, .5f}, {.5, -92, 63, 11, .8f}, {.625, 217, -50, 11, .6f}, {.75, -73, -84, 11, .8f}, {.875, -108, 111, 11, .5f}}) { a.t = at(93 + a.t); s.cell.push_back(a); } }); }      // other towers of the same storm answer
  for (int i = 1; i <= Witness::SHOTS; i++) if (witness.wants(i)) add(Witness::from(i), Witness::to(i), 4000, {{at(Witness::from(i)) - 10, f3(1), .001, 100, 1}}, [=, this](double u, double t, Setup& s) {
    night(s); s.witness = i; auto v = witness.view(i, t); s.pos = {v.pos.x, v.pos.y, v.pos.z}; s.at = s.pos + d3{v.at.x, v.at.y, v.at.z}; s.up = {v.up.x, v.up.y, v.up.z}; s.fov = v.fov; s.flash = v.storm; s.falloff = v.fall; s.S = geo(41.008, 28.978, 16); s.airglow = v.glow; });
  // ---- on the Moon: locked frames, the light comes towards us. pan, tilt: where the lens looks, degrees from the Earth's azimuth and from the level
  auto stand = [=, this](Setup& s, double t, f3 pos, double pan, double tilt, double mm) {
    s.onMoon = true; s.scale = 1; s.stars = 3e-6f; MoonLook& m = s.ground; double a = std::atan2(earthDir.x, -earthDir.z) + pan * DEG, e = tilt * DEG; m.cam.pos = pos; m.cam.at = pos + f3(float(std::sin(a) * std::cos(e)), float(std::sin(e)), float(-std::cos(a) * std::cos(e))); m.cam.fov = float(lens(mm));
    m.exposure = 4; m.ringSee = mm > 100 ? 9e-5f : 2.4e-4f; m.corona = mm > 100 ? .45f : .28f; m.milky = .018f; m.cities = .5f; m.t = t; s.look.glare = .07f; s.look.ca = .0002f; };
  auto play = [=, this](Setup& s, double t, double b0, float gain) { float L = phrase(t, b0) * gain; s.ground.flash = f3(.52f, .75f, 1.f) * (32 * L); s.ground.point = 4000 * L; };
  auto weather = [=, this](Setup& s, double t) { for (auto& a : thunder(t)) { d3 v = norm(a.dir * RE - sitePos); if (dot(v, a.dir) < 0) s.ground.far.push_back(f4(f3(float(dot(v, siteAx[0])), float(dot(v, siteAx[1])), float(dot(v, siteAx[2]))), a.I * .15f)); } };
  // Nothing moves here but the storm over Istanbul, far away in the black disc: it flickers, more and more, with the thuds that lead to 108.0, and the ground answers faintly
  auto storm = [=](double t) { float L = 0; int k = 0; for (auto& e : mus::events("thud")) if (e.t > at(106.4) && e.t < at(108)) { k++; for (int j = 0; j < 3; j++) { double x = t - e.t - j * (.045 + .02 * hash1(k * 7 + j)); if (x > -1e-4) L += e.vel * (j == 0 ? 1.f : .35f + .5f * hash1(k * 13 + j)) * float(std::exp(-x / .035)); } } return L; };
  // ---- real time: Earth and Moon to scale. Both are equally far from us, so they appear as they are: 30 Earths apart. We stand a little
  // behind them on the night side: the Sun leaves the Earth a thin crescent and the Moon none of its light
  auto wide = [=, this](Setup& s) {
    night(s); s.scale = 1; d3 M = norm(moon), V = norm(ist - M * dot(ist, M)); s.pos = moon * .5 + V * 118000.; s.at = moon * .5; s.up = cross(V, M); s.proj = 1; s.fov = 80.8; s.look.ca = 0; s.sunE = 13; s.lights = 4; s.airglow = .0012f; s.moonE = 2.2f; s.stars = 1.1e-5f; s.milky = .062f; s.S = geo(41.008, 28.978, 9); s.falloff = 0; };
  // A lightning flash is a bundle of strokes, here eight of them, 53 ms apart: a 32nd. That flicker leaves the Earth, and three beats later the Moon
  // shows it again. Averaged over a sixtieth of a second, so that no stroke falls between two pictures
  auto flicker = [](double x, double glow) { static const double g[8] = {1, .5, .72, .42, .62, .36, .52, .3}, T = 1 / 60., f = .010; double v = 0; for (int j = 0; j < 8; j++) { double y = x - j * mus::beat(1) / 8; if (y > 0) v += g[j] * f / T * (std::exp(-std::max(0., y - T) / f) - std::exp(-y / f)); }
    return float(v + (x > 0 ? glow * std::exp(-std::max(0., x - mus::beat(1)) / .25) : 0)); };      // between the strokes the channel glows on
  auto number = [](double v) { char d[32]; snprintf(d, sizeof d, "%d", int(v)); std::string e; int n = int(strlen(d)); for (int i = 0; i < n; i++) { e += d[i]; if ((n - i - 1) % 3 == 0 && i + 1 < n) e += " "; } return e; };
  add(104, 106.5, 500000, {}, [=, this](double u, double t, Setup& s) {
    wide(s); s.thunder = thunder(t); double x = t - at(105.25), km = std::min(std::max(x, 0.) * C, 384409.); s.moonFlash = 80 * flicker(t - at(106), .03); s.spot = 700 * flicker(x, .003); s.shell = float(x * C); s.shellGain = .30f;
    auto px = [&](d3 p) { d3 F = norm(s.at - s.pos), R = norm(cross(F, s.up)), v = p - s.pos; return float(960 + 540 * dot(v, R) / ((len(v) + dot(v, F)) * std::tan(s.fov * DEG / 4))); };      // the line on which the demo loaded: now one sees what it is. Its head is where the light is
    auto shown = [&](double a, double b) { return smooth(0, .25f, float(t - at(a))) * (1 - smooth(-.3f, 0, float(t - at(b)))); };
    { const float E = px({0, 0, 0}), M = px(moon); s.look.text.push_back({"EARTH", E, 626, 27, 3, .85f * shown(104.12, 106.5), 0, .5f}); s.look.text.push_back({"MOON", M, 626, 27, 3, .85f * shown(104.37, 106.5), 0, .5f}); float way = shown(104.62, 105.2); s.look.text.push_back({"384 409 KM", .5f * (E + M), 524, 34, 3, .85f * way, 0, .5f}); if (way > 0) { s.look.rule[0] = E + 44; s.look.rule[1] = M - 26; s.look.rule[2] = 540; s.look.rule[3] = .12f * way; } }
    if (x < 0) return;
    d3 S = geo(41.008, 28.978, 0), way = norm(moon - S); float at0 = px(S + way * 9000.), head = px(S + way * km), off = smooth(2.2f, 1.2f, float((t - at(106)) / mus::beat(1))); if (head > at0) { s.look.rule[0] = at0; s.look.rule[1] = head; s.look.rule[2] = 540; s.look.rule[3] = .52f * off; }
    const float X = std::max(head, at0) + 14 * (1 - smooth(0, .3f, float(km / 384409))), side = smooth(0, 1, float(km / 384409)); char sec[16]; snprintf(sec, sizeof sec, "%.2f S", std::min(x, 384409. / C)); s.look.text.push_back({number(km) + " KM", X, 518, 34, 1.4f, 1, 0, side}); s.look.text.push_back({sec, X, 582, 34, 1.4f, 1, 0, side}); });
  add(106.5, 108, 10, {}, [=, this](double u, double t, Setup& s) { stand(s, t, {0, 1.7f, 0}, -13, -5, 28); weather(s, t); { float L = storm(t) * float(.3 + .7 * u); s.ground.flash = f3(.52f, .75f, 1.f) * (1.8f * L); s.ground.point = 2500 * L; }
    const Cam& c = s.ground.cam; f3 e = norm(earthDir); float z = dot(e, c.fwd()) * std::tan(c.fov * kPi / 360); s.look.text.push_back({"EARTH", 960 + 540 * dot(e, c.right()) / z + 48, 549 - 540 * dot(e, c.upv()) / z, 27, 3, .85f * smooth(0, .25f, float(t - at(106.75))) * (1 - smooth(-.4f, 0, float(t - at(107.9)))), 0, 0}); });      // the black disc is where all of this has happened
  add(108.75, 109.5, 10, {}, [=, this](double u, double t, Setup& s) { stand(s, t, {0, 1.7f, 0}, -13, -5, 28); play(s, t, 108.75, 1); });
  add(110.25, 111, 10, {}, [=, this](double u, double t, Setup& s) { stand(s, t, {0, .5f, 0}, 10, 3, 35); play(s, t, 110.25, 1); });
  add(111.75, 112.5, 10, {}, [=, this](double u, double t, Setup& s) { stand(s, t, {0, 1.7f, 0}, -1.2, 7.3, 200); const float L = phrase(t, 111.75), k = L * L * L; play(s, t, 111.75, 1); s.ground.ridge = true; s.ground.point = 2600 * k; s.ground.flash = 1.35f * s.ground.flash * std::min(L, 1.5f); s.look.glare = .06f + .05f * std::min(k, 1.6f);
    const Cam& c = s.ground.cam; const float z = std::tan(c.fov * kPi / 360); auto at_ = [&](f3 d) { return f2{960 + 540 * dot(d, c.right()) / (dot(d, c.fwd()) * z), 549 - 540 * dot(d, c.upv()) / (dot(d, c.fwd()) * z)}; }; const f2 e = at_(norm(earthDir)), i = at_(norm(stormDir));
    s.look.text.push_back({"ISTANBUL", e.x + 540 * std::tan(earthR) / z + 34, i.y, 32, 3, .85f * smooth(0, .15f, float(t - at(111.78))), 0, 0}); });      // so near a light seems to be there or not: it has to go out between the notes
  add(113.25, 114, 10, {}, [=, this](double u, double t, Setup& s) { stand(s, t, {0, 1.7f, 0}, -13, -5, 28); play(s, t, 113.25, .10f); });      // the last answer, hardly there
  static constexpr float TITLE = 264, TRACK = 52, WIDTH = 698, TITLE_Y = 372;      // the title on the end card: size, spacing, half its width, its baseline
  // The two words of the title, one at the Earth, one at the Moon; k: how far they have come in from the edges, to where they stand, large, on the end card
  auto title = [](Setup& s, bool real, bool time, float k) { auto word = [&](const char* w, float x, float anchor) { s.look.text.push_back({w, x, mix(577.f, TITLE_Y, k), mix(104.f, TITLE, k), mix(44.f, TRACK, k), 1, 1, anchor, f3(1)}); }; if (real) word("REAL", mix(250.f, 960 - WIDTH, k), 0); if (time) word("TIME", mix(1714.f, 960 + WIDTH, k), 1); };
  add(114, 117, 500000, {}, [=, this](double u, double t, Setup& s) {      // the two of them, waiting; then the last flash and its answer; then the picture goes and the words come together
    wide(s); s.thunder = thunder(t); { const float up = smooth(0, .5f, float(t - at(114))); s.stars *= up; s.milky *= up; } double x = t - at(115.25); s.moonFlash = 60 * flicker(t - at(116), .25); s.spot = 700 * flicker(x, .003); s.shell = float(x * C); s.shellGain = .30f;
    s.look.fade = 1 - smooth(116.375f, 116.9f, float(mus::bars(t))); title(s, x >= 0, t >= at(116), smoother(116.375f, 117, float(mus::bars(t)))); });
  add(117, 120, 10, {}, [=](double u, double t, Setup& s) {
    s.blank = true; float a = smooth(0, .4f, float(t - at(117))); auto line = [&](const char* x, float y, float size, float track, int font, float k) { s.look.text.push_back({x, 960, y, size, track, a * k, font, .5f}); };
    title(s, true, true, 1); line("Ready to run this on your GPU in real time?", 498, 40, 1.4f, 0, .85f); line("github.com/salihmarangoz/real-time", 560, 40, 1.4f, 0, .95f);      // large enough for a phone
    const char* who[][2] = {{"code, pictures, music", "Opus 5.6"}, {"visual check", "Astra 6.3"}, {"supervisor", "Salih Marangoz"}}; for (int i = 0; i < 3; i++) { float y = 696 + 54.f * i; s.look.text.push_back({who[i][0], 940, y, 35, 1, a * .62f, 0, 1}); s.look.text.push_back({who[i][1], 980, y, 35, 1, a * .95f, 0, 0}); }
    line("Map data © OpenStreetMap contributors, ODbL  ·  Medusa Rondanini scan by Cosmo Wenman, CC BY 4.0, modified  ·  Night lights: HKU, CC BY 4.0", 936, 21, .5f, 0, .62f);
    line("NASA  ·  NOAA  ·  ESA Hipparcos, Gaia, WorldCover  ·  EC JRC/Google  ·  Copernicus  ·  Overture Maps  ·  NASA Astromaterials 3D", 968, 21, .5f, 0, .62f); line("All credits: CREDITS.md", 1000, 21, .5f, 0, .62f); });
}
}  // namespace
World* makeSpace() { return new Space; }
