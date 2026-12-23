// From the linear picture to the screen: motion blur, focus, glare by convolution with the lens's own diffraction
// pattern (FFT), film curve, grain, the small text.
#include "../core/cuts.h"
#include "../core/world.h"
#include "../core/sync.h"
#include <atomic>
#include <complex>
#include <map>
#include <cstdio>
#include <thread>
#define STB_TRUETYPE_IMPLEMENTATION
#include "../../third_party/stb/stb_truetype.h"
using namespace gpu;

namespace post {
typedef std::complex<float> cf;
static const int FW = 2048, FH = 1024;
static int W, H, SW, SH;
static Img tmp[2], halfA, halfB, halfC, halfD, tileA, tileB, spec, kern, atlas[2];
static Pipe *pIn, *pFft, *pMul, *pFocus, *pFilm, *pText;
static Buf glyphs;
struct GlyphInfo { float x0, y0, x1, y1, u0, v0, u1, v1, adv; };
static std::map<int, GlyphInfo> gi[2];

template <class F> static void parallel(int n, F f) { int T = std::max(1u, std::min(16u, std::thread::hardware_concurrency())); std::vector<std::thread> th; for (int t = 0; t < T; t++) th.emplace_back([=] { for (int i = t; i < n; i += T) f(i); }); for (auto& t : th) t.join(); }
static void fft(cf* a, int n, int st) {
  for (int i = 1, j = 0; i < n; i++) { int b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[i * st], a[j * st]); }
  for (int l = 2; l <= n; l <<= 1) { cf w = std::polar(1.f, -2 * kPi / l); for (int i = 0; i < n; i += l) { std::complex<double> k(1); for (int j = 0; j < l / 2; j++) { cf u = a[(i + j) * st], v = a[(i + j + l / 2) * st] * cf(k); a[(i + j) * st] = u + v; a[(i + j + l / 2) * st] = u - v; k *= std::complex<double>(w); } } }
}
static f3 wave(float l) {                        // linear sRGB of a wavelength in nm (Wyman, Sloan and Shirley's fit)
  auto g = [&](float m, float a, float b) { float t = (l - m) / (l < m ? a : b); return std::exp(-.5f * t * t); };
  float X = 1.056f * g(599.8f, 37.9f, 31) + .362f * g(442, 16, 26.7f) - .065f * g(501.1f, 20.4f, 26.2f), Y = .821f * g(568.8f, 46.9f, 40.5f) + .286f * g(530.9f, 16.3f, 31.1f), Z = 1.217f * g(437, 11.8f, 36) + .681f * g(459, 26, 13.8f);
  return {std::max(0.f, 3.2406f * X - 1.5372f * Y - .4986f * Z), std::max(0.f, -.9689f * X + 1.8758f * Y + .0415f * Z), std::max(0.f, .0557f * X - .2040f * Y + 1.0570f * Z)};
}
// The lens's point spread function without its core, energy 1: diffraction star of a worn nine-blade aperture, veil, near glow
static void makeKernel() {
  const int N = 1024; std::vector<cf> a(N * N); uint32_t s = 5; auto rnd = [&] { return hash1(s++); };
  struct Sc { float x, y, c, s, l, w; }; std::vector<Sc> sc; for (int i = 0; i < 34; i++) { float an = rnd() * kPi, cx = rnd() * 2 - 1, cy = rnd() * 2 - 1, l = .1f + .5f * rnd(), w = .003f + .004f * rnd(); sc.push_back({cx, cy, std::cos(an), std::sin(an), l, w}); }
  struct Du { float x, y, r; }; std::vector<Du> du; for (int i = 0; i < 220; i++) { float x = rnd() * 2 - 1, y = rnd() * 2 - 1, r = rnd(); du.push_back({x, y, .004f + .016f * r * r * r}); }
  parallel(N, [&](int y) { for (int x = 0; x < N; x++) {
    float px = (x + .5f - N / 2) / (N * .22f), py = (y + .5f - N / 2) / (N * .22f), r = std::sqrt(px * px + py * py); if (r > 1.05f) continue;
    float an = std::atan2(py, px) + .21f + 10 * kPi, sg = 2 * kPi / 9, k = std::cos(sg / 2) / std::cos(std::fmod(an, sg) - sg / 2), v = 1 - smooth(mix(1.f, k, .8f) - .006f, mix(1.f, k, .8f) + .006f, r);
    for (auto& q : sc) { float dx = px - q.x, dy = py - q.y, l = std::abs(dx * q.s - dy * q.c), m = std::abs(dx * q.c + dy * q.s); v *= 1 - .45f * (1 - smooth(q.w * .4f, q.w, l)) * (1 - smooth(q.l * .8f, q.l, m)); }
    for (auto& q : du) { float dx = px - q.x, dy = py - q.y; v *= 1 - .7f * (1 - smooth(q.r * .5f, q.r, std::sqrt(dx * dx + dy * dy))); }
    a[y * N + x] = v; } });
  parallel(N, [&](int y) { fft(&a[y * N], N, 1); }); parallel(N, [&](int x) { fft(&a[x], N, N); });
  std::vector<float> P(N * N); for (int i = 0; i < N * N; i++) { int x = (i % N + N / 2) % N, y = (i / N + N / 2) % N; P[y * N + x] = std::norm(a[i]); }
  const int L = 40; f3 col[L]; float lam[L]; for (int i = 0; i < L; i++) { lam[i] = 405 + 290.f * (i + .5f) / L; col[i] = wave(lam[i]); }
  std::vector<f4> K(size_t(FW) * FH); std::vector<f3> star(size_t(FW) * FH);
  parallel(FH, [&](int y) { for (int x = 0; x < FW; x++) {
    float dx = (x - FW / 2) * 360.f / SH, dy = (y - FH / 2) * 360.f / SH, r = std::sqrt(dx * dx + dy * dy); f3 c; if (r < .5f) continue;
    for (int i = 0; i < L; i++) { float l = lam[i] + (hash1(y * FW + x + i * 7919u) - .5f) * 290 / L, u = dx * 550 / l + N / 2, v = dy * 550 / l + N / 2; if (u < 1 || v < 1 || u >= N - 2 || v >= N - 2) continue;
      int iu = int(u), iv = int(v); float fu = u - iu, fv = v - iv; float p = mix(mix(P[iv * N + iu], P[iv * N + iu + 1], fu), mix(P[iv * N + N + iu], P[iv * N + N + iu + 1], fu), fv); c += col[i] * (p * (550 / l) * (550 / l)); }
    float e = std::max(std::abs(x - FW / 2) / float(FW / 2), std::abs(y - FH / 2) / float(FH / 2)); star[size_t(y) * FW + x] = c * smooth(2, 9, r) * (1 - smooth(.7f, .98f, e)); } });
  auto normalise = [&](std::vector<f3>& v, f3 tint) { double s0 = 0, s1 = 0, s2 = 0; for (auto& q : v) { s0 += q.x; s1 += q.y; s2 += q.z; } for (auto& q : v) q = {float(q.x / s0) * tint.x, float(q.y / s1) * tint.y, float(q.z / s2) * tint.z}; };
  // the middle was left out above (it is the picture itself); without a filling a point of light gets a dark ring, so the brightest ring's value goes on inwards
  { f3 sum[16]; int cnt[16] = {}; auto each = [&](auto fn) { for (int y = -16; y <= 16; y++) for (int x = -16; x <= 16; x++) { int r = int(std::sqrt(float(x * x + y * y)) + .5f); if (r < 16) fn(star[size_t(y + FH / 2) * FW + x + FW / 2], r); } };
    each([&](f3& s, int r) { sum[r] += s; cnt[r]++; }); f3 top, at; for (int r = 0; r < 16; r++) { f3 m = sum[r] * (1.f / cnt[r]); for (int k = 0; k < 3; k++) { float v = (&m.x)[k]; if (v > (&top.x)[k]) { (&top.x)[k] = v; (&at.x)[k] = float(r); } } }
    each([&](f3& s, int r) { for (int k = 0; k < 3; k++) if (r <= int((&at.x)[k])) (&s.x)[k] = (&top.x)[k]; }); }
  normalise(star, f3(1)); std::vector<f3> veil(star.size()), glow(star.size());
  for (int y = 0; y < FH; y++) for (int x = 0; x < FW; x++) { float dx = (x - FW / 2) * 360.f / SH, dy = (y - FH / 2) * 360.f / SH, r2 = dx * dx + dy * dy, e = std::max(std::abs(x - FW / 2) / float(FW / 2), std::abs(y - FH / 2) / float(FH / 2)), win = 1 - smooth(.6f, .98f, e); veil[size_t(y) * FW + x] = f3(win * std::pow(1 + r2 / 90, -1.15f)); glow[size_t(y) * FW + x] = f3(std::exp(-r2 / 60) + .3f * std::exp(-r2 / 700)); }
  normalise(veil, f3(1, .97f, .95f)); normalise(glow, f3(1.15f, .95f, .85f));
  for (int y = 0; y < FH; y++) for (int x = 0; x < FW; x++) { size_t i = size_t(y) * FW + x; f3 c = star[i] * .34f + veil[i] * .36f + glow[i] * .30f; K[size_t((y + FH / 2) % FH) * FW + (x + FW / 2) % FW] = f4(c, 0); }
  write(kern, K.data(), K.size() * 16);
}
struct FftPC { int src, dst, axis, n, inverse, lines; };
static void fft2(VkCommandBuffer c, const Img& i, bool inv, int rows) {
  FftPC r{i.u[0], i.u[0], 0, FW, inv, 0}, k{i.u[0], i.u[0], 1, FH, inv, 0};
  if (!inv) { run(c, pFft, r, rows); barrier(c); run(c, pFft, k, FW); } else { run(c, pFft, k, FW); barrier(c); run(c, pFft, r, rows); } barrier(c);
}
// SDF, PAD: glyph size in the atlas, and its margin; caps: only what a title needs, so that it can stand there large
static void makeAtlas(int which, const char* file, const float SDF, const float PAD, bool caps) {
  std::vector<u8> ttf; if (!readFile(g.root + "/third_party/fonts/" + file, ttf)) { fprintf(stderr, "font missing: %s\n", file); return; }
  stbtt_fontinfo f; stbtt_InitFont(&f, ttf.data(), 0); float s = stbtt_ScaleForPixelHeight(&f, SDF); const int A = 2048; std::vector<u8> px(A * A, 0); int x = 1, y = 1, rowH = 0;
  std::vector<int> set; for (int ch = 32; ch < (caps ? 91 : 0x180); ch++) if (ch < 127 || ch >= 160) set.push_back(ch); if (!caps) for (int ch : {0x2013, 0x2014, 0x2019, 0x2192, 0x2212}) set.push_back(ch);
  for (int ch : set) { if (!stbtt_FindGlyphIndex(&f, ch)) continue; int w = 0, h = 0, ox = 0, oy = 0, adv, lsb; u8* d = stbtt_GetCodepointSDF(&f, s, ch, int(PAD), 128, 128 / PAD, &w, &h, &ox, &oy); stbtt_GetCodepointHMetrics(&f, ch, &adv, &lsb);
    if (x + w + 1 > A) { x = 1; y += rowH + 1; rowH = 0; } if (y + h + 1 > A) break; for (int j = 0; j < h; j++) memcpy(&px[(y + j) * A + x], d + j * w, w);
    gi[which][ch] = {float(ox) / SDF, float(oy) / SDF, float(ox + w) / SDF, float(oy + h) / SDF, float(x) / A, float(y) / A, float(x + w) / A, float(y + h) / A, adv * s / SDF}; x += w + 1; rowH = std::max(rowH, h); if (d) stbtt_FreeSDF(d, nullptr); }
  atlas[which] = image2(A, A, VK_FORMAT_R8_UNORM); write(atlas[which], px.data(), px.size());
}
struct Glyph { float rect[4], uv[4]; f4 color; };
static std::vector<int> decode(const std::string& s) { std::vector<int> o; for (size_t i = 0; i < s.size();) { u8 c = s[i]; int n = c < 0x80 ? 0 : c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3, v = n ? c & (0x3f >> n) : c; i++; while (n-- && i < s.size()) v = v << 6 | (s[i++] & 0x3f); o.push_back(v); } return o; }
static void addText(std::vector<Glyph>& o, const Look::Text& t, float u) {
  auto s = decode(t.s); auto& G = gi[t.font]; float size = t.size * u, track = t.track * u, w = -track; for (int c : s) if (G.count(c)) w += G[c].adv * size + track; float x = t.x * u - w * t.anchor, y = t.y * u;
  for (int c : s) { if (!G.count(c)) continue; auto& q = G[c]; if (c != ' ') o.push_back({{x + q.x0 * size, y + q.y0 * size, x + q.x1 * size, y + q.y1 * size}, {q.u0, q.v0, q.u1, q.v1}, f4(t.color, t.alpha)}); x += q.adv * size + track; } }

static std::atomic<bool> ready{false};
// The place, small above the number: bright when it changes, then it steps back
static void places(double b, float big, float hud, std::vector<Look::Text>& o) {
  static const struct { double from; const char* where; } p[] = {{4.15, "BASILICA CISTERN, UNDER ISTANBUL"}, {18, "IN MEDUSA'S TEAR"}, {22.05, "IN THE LIGHT ITSELF"}, {30.45, "BASILICA CISTERN, UNDER ISTANBUL"}, {52, "IN A DROP OF THE SPLASH"}, {56, "BASILICA CISTERN, UNDER ISTANBUL"}, {63, "OLD TOWN, ABOVE THE CISTERN"}, {63.5, "OLD TOWN, FROM ACROSS THE WATER"}, {66, "HAGIA SOPHIA"},
    {67, "A HOUSE IN ISTANBUL"}, {68.05, "ITS STOREROOM"}, {72, "BOSPHORUS BRIDGE"}, {73, "GOLDEN HORN"}, {75, "GALATA TOWER"}, {76, "BLUE MOSQUE"}, {77, "GRAND BAZAAR"}, {78, "OVER ISTANBUL"}, {79, "OLD TOWN, FROM ACROSS THE WATER"}, {80, "HAGIA SOPHIA"}, {81, "IN THE STORM CLOUD, 4 KM UP"}, {86, "ISTANBUL"}, {87.5, "IN THE STORM CLOUD, 4 KM UP"},
    {88, "OVER THE STORM, 28 KM UP"}, {91, "OVER THE STORM, 33 KM UP"}, {93, ""}, {104.05, "TRUE SCALE, TRUE SPEED"}, {106.25, ""}};
  const char* w = ""; double from = 0; for (auto& q : p) if (b >= q.from) { w = q.where; from = q.from; } if (!*w) return;
  o.push_back({w, 64, 966 - 32 * big, 35, 1.9f, hud * smooth(0, .05f, float(b - from)) * (.60f + .35f * std::exp(-float(std::max(b - from - .6, 0.)) / .5f))});
}
// The captions: the same sentence at every scale, light crosses something, and under it how big that is, or why.
// Every one stands long enough for 15 letters a second, after half a second of finding it
static void captions(double b, std::vector<Look::Text>& o) {
  static const struct { double from, to; const char *what, *how; bool sky = false; } c[] = {      // sky: at the top right, where the ground below turns white. These come and go with their cut
    {2.5, 4.2, "SLOW ENOUGH TO SEE LIGHT MOVE", " "},          // the second line belongs to the number, which is large here
    {4.3, 7.8, "LIGHT CROSSES A CISTERN", "138 M"},
    {8.05, 9.97, "THE LAMP IS OFF", "ITS LAST LIGHT RUNS ON"},
    {10.1, 11.8, "THE CISTERN FROM ABOVE", ""},
    {13.05, 13.98, "COLUMN OF TEARS", ""},
    {14.1, 15.6, "THE WATER SHOWS THE PAST", ""},
    {16.1, 17.73, "MEDUSA", "UPSIDE DOWN UNDER A COLUMN"},
    {18.1, 20.5, "LIGHT CROSSES HER TEAR", "5 MM"},
    {22.1, 23.95, "LIGHT IS A WAVE", "CRESTS 0.0004 MM APART"},
    {24.03, 26.06, "LIGHT + LIGHT = DARKNESS", "SEE THE DARK LINES"},
    {26.1, 27.98, "COLOURED GLASS", "ONE COLOUR GETS THROUGH"},
    {28.05, 29.1, "TIME SPEEDS UP", ""},
    {29.15, 30.45, "WAVES TOO FAST TO SEE", ""},
    {33.1, 35.9, "THE SPLASH IS A LENS", "IT PAINTS THE CEILING"},
    {40, 41.9, "LAMPS GO ON ONE BY ONE", "AS FAST AS LIGHT"},
    {41.95, 43.98, "SWITCHED FASTER THAN LIGHT", "IT CAN'T KEEP UP"},
    {44.02, 46.05, "THREE LASER LAMPS", "WATER SPLITS THEIR LIGHT"},
    {46.15, 47.75, "EVERY COLOUR HAS ITS OWN SHADOW", ""},
    {48.1, 49.4, "THE SAME SPLASH, CLOSER", ""},
    {49.5, 51.4, "LIGHT CROSSES A SPLASH", "4 CM"},
    {51.68, 53.9, "THREE LASERS, ONE DROP OF WATER", "3 MM"},
    {55.05, 56.46, "RED + GREEN + BLUE = WHITE", ""},
    {56.6, 58.16, "ONE DROP MAKES A RAINBOW", ""},
    {62.02, 62.97, "THE WAY OUT", ""},
    {64.1, 65.95, "LIGHT CROSSES ISTANBUL", "4 KM"},
    {68.3, 70.42, "ONE SMALL HOLE", "THE CITY COMES IN UPSIDE DOWN"},
    {73.06, 74.95, "LIGHTNING FLASHES UPWARD", "FROM GROUND TO CLOUD"},
    {78.1, 79.95, "LIGHTNING CUTS THE POWER", ""},
    {81.25, 83.5, "LIGHTNING FROM THE INSIDE", ""},
    {86.02, 87.45, "ONE STORM, SEEN EVERYWHERE", ""},
    {88.3, 90.9, "LIGHT CROSSES THE SKY", "LIGHTNING DRAWS A RED RING"},
    {91.1, 92.95, "RED SPRITES", "REAL LIGHTNING, 50 KM TALL"},
    {93, 94, "FOLLOW THE FLASH", "TO THE MOON"},
    {105.05, 106.47, "LIGHT CROSSES TO THE MOON", ""},
    {106.5, 107.95, "ON THE MOON", "EARTH HIDES THE SUN"},
    {108, 108.75, "ISTANBUL", "", true},
    {108.75, 109.5, "THE MOON", "1.28 SECONDS LATER", true},
    {109.5, 110.25, "UNDER ISTANBUL", "", true},
    {110.25, 111, "THE MOON", "1.28 SECONDS LATER", true},
    {111, 111.75, "ISTANBUL", "", true},
    {111.75, 112.5, "THE MOON", "1.28 SECONDS LATER", true},
    {112.5, 113.25, "UNDER ISTANBUL", "", true},
    {113.25, 114, "THE MOON", "1.28 SECONDS LATER", true}};
  for (auto& q : c) if (b >= q.from && b < q.to) { float a = q.sky ? 1 : smooth(float(q.from), float(q.from) + .06f, float(b)) * (1 - smooth(float(q.to) - .1f, float(q.to), float(b))), y = q.sky ? 100 : *q.how ? 966 : 1018; o.push_back({q.what, 1856, y, 46, 2.6f, .95f * a, 0, 1}); if (*q.how) o.push_back({q.how, 1856, y + 52, 35, 1.9f, .9f * a, 0, 1}); }
}
// While it loads
static void notice(std::vector<Look::Text>& o) { o.push_back({"CONTAINS FLASHING LIGHTS", 64, 1018, 35, 1.9f, .85f}); o.push_back({"BEST IN THE DARK, AND LOUD", 1856, 1018, 35, 1.9f, .85f, 0, 1}); }
// Before the film, on black, in a recording too: time enough to read it and to stop
static void warning(double t, std::vector<Look::Text>& o) {
  const float a = smooth(0, .3f, float(t + mus::WARNING)) * (1 - smooth(-.4f, -.1f, float(t))); o.push_back({"FLASHING LIGHTS", 960, 520, 72, 10, .95f * a, 0, .5f});
  o.push_back({"THIS FILM CAN TRIGGER SEIZURES", 960, 600, 36, 2.2f, .85f * a, 0, .5f}); o.push_back({"IN PEOPLE WITH PHOTOSENSITIVE EPILEPSY", 960, 650, 36, 2.2f, .85f * a, 0, .5f});
}
// The number is a character of its own: where TIME leaps it steps forward. 0: small in its corner, 1: large
static float bigTime(double b) {
  static const struct { double from, full, till, gone; float size; } m[] = {{2.0, 2.2, 3.1, 3.7, 1}, {17.1, 17.4, 18.1, 18.6, .6f}, {21.45, 21.5, 22.3, 22.8, .7f}, {27.9, 28, 30.5, 30.9, .6f}, {57.58, 57.75, 58.4, 59, .8f}, {62.98, 63, 63.4, 63.9, .8f}, {87.98, 88, 88.4, 89, .6f}};
  float r = 0; for (auto& q : m) if (b > q.from && b < q.gone) r = std::max(r, q.size * smooth(float(q.from), float(q.full), float(b)) * (1 - smooth(float(q.till), float(q.gone), float(b))));
  if (b >= 93 && b < 105) r = std::max(r, .8f * std::exp(-5 * float(b - std::floor(b))));      // the countdown: every bar half, down to 1
  return r;
}
// How much slower. From a million on in words: nobody counts fourteen zeros. While it runs, two digits are all one can read; only the powers of two of the way to the Moon are exact
static std::string number(double v) {
  if (v > 100 && std::abs(v / std::exp2(std::round(std::log2(v))) - 1) > 1e-6) { double q = std::pow(10, std::floor(std::log10(v)) - 1); v = std::round(v / q) * q; }
  static const struct { double v; const char* name; } unit[] = {{1e12, " TRILLION"}, {1e9, " BILLION"}, {1e6, " MILLION"}}; char d[64];
  for (auto& u : unit) if (v >= u.v * .9995) { snprintf(d, sizeof d, v / u.v < 9.95 ? "%.2g" : "%.0f", v / u.v); return std::string(d) + u.name; }
  snprintf(d, sizeof d, "%lld", (long long)(v + .5)); std::string e; int n = strlen(d); for (int i = 0; i < n; i++) { e += d[i]; if ((n - i - 1) % 3 == 0 && i + 1 < n) e += ' '; } return e;
}
static void rule(VkCommandBuffer c, const Img& ldr, float x0, float x1, float y, float v) {      // a hairline, as in 'words' in 1/1080 of the height
  float u = ldr.hgt / 1080.f; int a = int(x0 * u), b = std::max(int(x1 * u), a + 1); if (v <= 0) return; beginRender(c, {{&ldr, false}}); VkClearAttachment k{VK_IMAGE_ASPECT_COLOR_BIT, 0, {}}; for (int i = 0; i < 4; i++) k.clearValue.color.float32[i] = i < 3 ? v : 1;
  VkClearRect r{{{a, int(y * u)}, {u32(std::min(b, int(ldr.w)) - a), u32(std::max(1.f, u))}}, 0, 1}; vkCmdClearAttachments(c, 1, &k, 1, &r); endRender(c); barrier(c);
}
static void words(VkCommandBuffer c, int slot, const Img& ldr, std::vector<Look::Text>& txt) {
  std::stable_sort(txt.begin(), txt.end(), [](auto& a, auto& b) { return a.font < b.font; }); std::vector<Glyph> o; u32 cut = 0; for (auto& t : txt) { if (t.alpha > 0) addText(o, t, H / 1080.f); if (t.font == 0) cut = o.size(); }
  if (o.empty()) return; if (o.size() > 2048) o.resize(2048); cut = std::min<u32>(cut, o.size()); u64 off = sizeof(Glyph) * 2048 * slot; memcpy((u8*)glyphs.p + off, o.data(), o.size() * sizeof(Glyph)); struct { u64 g; f2 res; int atlas; float edge; int shade; } q = {glyphs.a + off, {float(W), float(H)}, atlas[0].s, .474f, 1};
  beginRender(c, {{&ldr, false}}); bind(c, pText);      // first all the shadows, then all the letters: no letter darkens its neighbour
  for (int k = 1; k >= 0; k--) { q.shade = k; if (cut) { q.atlas = atlas[0].s; q.edge = .474f; push(c, &q, sizeof q); vkCmdDraw(c, 4, cut, 0, 0); } if (o.size() > cut) { q.atlas = atlas[1].s; q.edge = .5f; push(c, &q, sizeof q); vkCmdDraw(c, 4, u32(o.size()) - cut, 0, cut); } } endRender(c);
}
// A thin line on its way from where the Earth will stand (bars 104-106) to where the Moon will
void loading(VkCommandBuffer c, int slot, const Img& ldr, float x) {
  clear(c, ldr, 0, 0, 0, 1); barrier(c); rule(c, ldr, 133, 133 + 1653 * std::min(std::max(x, 0.f), 1.f), 540, .62f);
  if (ready) { std::vector<Look::Text> v; notice(v); words(c, slot, ldr, v); }
}

// ---- what stays in the eye after a cut
static Img lastPicture, held; static Pipe* pAfter; struct AfterPC { int src, dst, mode; float u, grow; f2 at; float round; int both; };
Img& kept() { return lastPicture; }
void hold(VkCommandBuffer c) { AfterPC p{lastPicture.s, held.u[0], 0, 0, 0, {0, 0}, 0, 0}; runPx(c, pAfter, p, W, H); barrier(c); genMips(c, held); barrier(c); }
static void linger(VkCommandBuffer c, const Img& ldr, float beats, const Cut& k) { AfterPC p{held.s, ldr.u[0], 1, beats / k.beats, k.grow, {k.x, k.y}, k.round, k.both}; runPx(c, pAfter, p, W, H); barrier(c); stamp(c, "afterimage"); }

void load(int w, int h) {
  W = w; H = h; const int cell = std::max(2, (h + 539) / 540); SW = w / cell; SH = h / cell;      // a cell of the glare's grid: 2 pixels, more above 1080 lines, so that half of the grid stays empty and no glow comes in again on the other side
  for (auto& t : tmp) t = image2(W, H, VK_FORMAT_R16G16B16A16_SFLOAT, 1, true); halfA = image2((W + 1) / 2, (H + 1) / 2, VK_FORMAT_R16G16B16A16_SFLOAT, 4); halfB = image2((W + 1) / 2, (H + 1) / 2, VK_FORMAT_R16G16B16A16_SFLOAT); halfC = image2(halfA.w, halfA.hgt, VK_FORMAT_R16G16_SFLOAT, 4); halfD = image2(halfA.w, halfA.hgt, VK_FORMAT_R16G16B16A16_SFLOAT);
  const int tile = 32 * ((H + 1079) / 1080); tileA = image2((W + tile - 1) / tile, (H + tile - 1) / tile, VK_FORMAT_R16G16B16A16_SFLOAT); tileB = image2(tileA.w, tileA.hgt, VK_FORMAT_R16G16B16A16_SFLOAT);
  spec = image2(FW, FH, VK_FORMAT_R32G32B32A32_SFLOAT); kern = image2(FW, FH, VK_FORMAT_R32G32B32A32_SFLOAT);
  pIn = comp("post/glare_in.comp"); pFft = comp("post/fft.comp"); pMul = comp("post/glare_mul.comp"); pFocus = comp("post/focus.comp"); pFilm = comp("post/film.comp"); pAfter = comp("post/afterimage.comp"); lastPicture = image2(W, H, VK_FORMAT_R8G8B8A8_UNORM); held = image2(W, H, VK_FORMAT_R16G16B16A16_SFLOAT, H > 1080 ? 8 : 7);
  GfxDesc d; d.vs = "post/text.vert"; d.fs = "post/text.frag"; d.color = {VK_FORMAT_R8G8B8A8_UNORM}; d.blend = 2; d.topo = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP; pText = gfx(d); glyphs = buffer(sizeof(Glyph) * 2048 * 2, UPLOAD);
  makeKernel(); now([](VkCommandBuffer c) { fft2(c, kern, false, FH); }); makeAtlas(0, "IBMPlexMono-Light.ttf", 48, 14, false); makeAtlas(1, "IBMPlexSans-ExtraLight.ttf", 320, 10, true); ready = true;
}

void render(Frame& f, const Img& ldr, float beats, int cut, bool keep) {
  VkCommandBuffer c = f.c; Look& k = f.look; Img cur = f.hdr; const Cam &m = f.cam, &m0 = f.cam0; float ty = std::tan(m.fov * kPi / 360), tx = ty * W / H;
  struct { f3 pos, fwd, right, up, pos0, fwd0, right0, up0; float tx, ty; int src, depth, dst, mode; float lens, focus, maxPx; int w, h, half; u32 frame; int over, coc, front; float apart; } p = {m.pos, m.fwd(), m.right(), m.upv(), m0.pos, m0.fwd(), m0.right(), m0.upv(), tx, ty, cur.s, f.depth.s, tmp[0].u[0], 0, m.lens, m.focus > 0 ? m.focus : len(m.at - m.pos), W * .035f, W, H, 0, u32(std::lround(f.t * 60)), f.over.s, 0, 0, f.apart ? k.exposure : 0};
  if (len(m.pos - m0.pos) + len(m.fwd() - m0.fwd()) + len(m.upv() - m0.upv()) > 1e-6f) { p.mode = 4; p.dst = tileA.u[0]; runPx(c, pFocus, p, tileA.w * 1, tileA.hgt); barrier(c); p.mode = 5; p.src = tileA.s; p.dst = tileB.u[0]; runPx(c, pFocus, p, tileB.w, tileB.hgt); barrier(c); p.mode = 0; p.src = cur.s; p.half = tileB.s; p.dst = tmp[0].u[0]; runPx(c, pFocus, p, W, H); barrier(c); cur = tmp[0]; stamp(c, "motion blur"); }
  if (m.lens > 0) { int hw = (W + 1) / 2, hh = (H + 1) / 2, src = cur.s; Img& o = cur.h == tmp[0].h ? tmp[1] : tmp[0]; p.maxPx = W * k.bokeh; p.src = src; p.dst = halfA.u[0]; p.coc = halfC.u[0]; p.mode = 1; runPx(c, pFocus, p, hw, hh); barrier(c); genMips(c, halfA); genMips(c, halfC); barrier(c);
    p.src = halfA.s; p.half = src; p.coc = halfC.s; p.dst = halfB.u[0]; p.front = halfD.u[0]; p.mode = 2; runPx(c, pFocus, p, hw, hh); barrier(c); p.src = src; p.half = halfB.s; p.front = halfD.s; p.dst = o.u[0]; p.mode = 3; runPx(c, pFocus, p, W, H); barrier(c); cur = o; stamp(c, "focus"); }
  if (f.after) { f.after(cur); barrier(c); stamp(c, "light in the air"); }
  struct { int src, dst, sw, sh; float exposure, limit; int taps; } gi_ = {cur.s, spec.u[0], SW, SH, k.exposure, 4000, (H / SH + 1) / 2}; runPx(c, pIn, gi_, FW, FH); barrier(c); fft2(c, spec, false, SH);
  struct { int img, kernel, w, h; } mu = {spec.u[0], kern.u[0], FW, FH}; runPx(c, pMul, mu, FW / 2 + 8, FH); barrier(c); fft2(c, spec, true, SH + 1); stamp(c, "glare");      // one row more: the last row of the picture is interpolated with it
  struct { int src, glare, dst, w, h; float exposure, glareAmount, vignette, grain, ca, saturation, contrast, fade, white; f2 gs; f3 lift, gamma, gain; u32 frame; } q = {cur.s, spec.s, ldr.u[0], W, H, k.exposure, k.glare, k.vignette, k.grain, k.ca, k.saturation, k.contrast, k.fade, k.white, {float(SW) / FW, float(SH) / FH}, k.lift, k.gamma, k.gain, u32(f.t * 60 + 1000)};
  runPx(c, pFilm, q, W, H); barrier(c); stamp(c, "film");
  if (cut >= 0) linger(c, ldr, beats, cuts[cut]);
  if (keep) { VkImageCopy r{{VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, {}, {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, {}, {u32(W), u32(H), 1}}; vkCmdCopyImage(c, ldr.h, VK_IMAGE_LAYOUT_GENERAL, lastPicture.h, VK_IMAGE_LAYOUT_GENERAL, 1, &r); barrier(c); }

  std::vector<Look::Text> txt = k.text;
  if (k.scale > 0 && k.hud > 0) { double b = mus::bars(f.t); float big = bigTime(b); Look::Text t{k.scale > 1.5 ? "SLOW MOTION  " + number(k.scale) + " ×" : "NO SLOW MOTION", 64, 1018, 40 + 26 * big}; t.alpha = (.85f + .15f * big) * k.hud * (b < 113.9 ? 1 : 0); txt.push_back(t); places(b, big, k.hud, txt); }
  captions(mus::bars(f.t), txt); if (f.t < 0) warning(f.t, txt);
  rule(c, ldr, k.rule[0], k.rule[1], k.rule[2], k.rule[3]); words(c, f.slot, ldr, txt); stamp(c, "text");
}
}  // namespace post
