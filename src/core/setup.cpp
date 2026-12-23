// The window before the film: which card draws it, on which monitor, how large the picture is, full screen or not, with sound or without. The processor alone draws it, pixel by pixel into a
// plain window, so it works before the card has anything to do.
// Behind the choices lies the splash of bar 33, and light runs through it as it would there: assets/setup/way.png says for every pixel how far it is from the lamp to what one sees and on to the eye.
// A pulse has got as far as that way is long, so it lights the pillars nearby first and then the ones behind them, one row after the other.
#include "setup.h"
#include "world.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <map>
#include "../../third_party/stb/stb_image.h"
#include "../../third_party/stb/stb_truetype.h"

int needs(int w, int h) { return 11700 + int((double(w) * h - 1920. * 1080) * 500 / 1048576); }

namespace {
const float WIDE = 960, HIGH = 540;          // the window in units of its own; how many pixels one of them is, depends on the monitor (unit)
const float SPEED = 21, EVERY = 4.5f;        // of the light, metres a second, and how often a pulse leaves the lamp

struct Glyph { int w = 0, h = 0, x = 0, y = 0; float on = 0; std::vector<u8> px; };
struct Face { std::vector<u8> ttf; stbtt_fontinfo f; std::map<std::pair<int, int>, Glyph> glyphs; bool ok = false; } faces[2];      // 0 Plex Mono Light, 1 Plex Sans ExtraLight, as in the film
struct Canvas { int w = 0, h = 0; float unit = 1; std::vector<u8> back, grain; std::vector<u16> way; std::vector<u32> px; } C;

void load(int i, const char* file) { Face& a = faces[i]; a.ok = readFile(gpu::g.root + "/third_party/fonts/" + file, a.ttf) && stbtt_InitFont(&a.f, a.ttf.data(), 0); }
const Glyph& glyph(int face, int c, float size) {
  Face& a = faces[face]; Glyph& q = a.glyphs[{c, int(size * 16)}]; if (q.on) return q; const float s = stbtt_ScaleForMappingEmToPixels(&a.f, size); int on, left; stbtt_GetCodepointHMetrics(&a.f, c, &on, &left); q.on = on * s;
  if (u8* p = stbtt_GetCodepointBitmap(&a.f, s, s, c, &q.w, &q.h, &q.x, &q.y)) { q.px.assign(p, p + q.w * q.h); stbtt_FreeBitmap(p, nullptr); } return q;
}
std::vector<int> letters(const std::string& s) { std::vector<int> o; for (size_t i = 0; i < s.size();) { const u8 c = s[i++]; int n = c < 0x80 ? 0 : c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3, v = n ? c & (0x3f >> n) : c; while (n-- && i < s.size()) v = v << 6 | (s[i++] & 0x3f); o.push_back(v); } return o; }
void dot(int x, int y, float a, float v) { if (x < 0 || y < 0 || x >= C.w || y >= C.h) return; u32& p = C.px[size_t(y) * C.w + x]; u32 o = 0; for (int s = 0; s < 24; s += 8) { const float c = float(p >> s & 255); o |= u32(c + (v - c) * a) << s; } p = o; }
void box(float x0, float y0, float x1, float y1, float a) { for (int y = int(std::lround(y0 * C.unit)); y < int(std::lround(y1 * C.unit)); y++) for (int x = int(std::lround(x0 * C.unit)); x < int(std::lround(x1 * C.unit)); x++) dot(x, y, a, 240); }
// x, y: where the line begins, on its foot; gives back where it ends. a: how bright, v: of what grey
float text(int face, const std::string& s, float x, float y, float size, float a, float track = .5f, float v = 240) {
  if (!faces[face].ok) return x; float at = x * C.unit; const int foot = int(std::lround(y * C.unit));
  for (int c : letters(s)) { if (!stbtt_FindGlyphIndex(&faces[face].f, c)) c = '?'; const Glyph& q = glyph(face, c, size * C.unit); const int left = int(std::lround(at)) + q.x;
    if (a > 0) for (int j = 0; j < q.h; j++) for (int i = 0; i < q.w; i++) if (const u8 k = q.px[j * q.w + i]) dot(left + i, foot + q.y + j, a * std::pow(k / 255.f, .75f), v);      // the font is thin: a little more of its edges
    at += q.on + track * C.unit; }
  return at / C.unit;
}

// The picture behind it all, in the size that the window has now, darker on the left, where the words are
void fit(int w, int h) {
  C.w = w; C.h = h; C.unit = h / HIGH; const size_t n = size_t(w) * h; C.px.assign(n, 0); C.back.assign(n * 3, 0); C.way.assign(n, 65535); C.grain.resize(n); u32 r = 1; for (u8& q : C.grain) { r = r * 1664525 + 1013904223; q = u8(r >> 24); }
  int iw = 0, ih = 0, k, ww = 0, wh = 0; u8* im = stbi_load(assetPath("setup/setup.jpg").c_str(), &iw, &ih, &k, 3); u16* way = stbi_load_16(assetPath("setup/way.png").c_str(), &ww, &wh, &k, 1);
  if (im && way) for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
    const float u = (x + .5f) / w, v = (y + .5f) / h, l = std::min(std::max((u - .20f) / .50f, 0.f), 1.f), s = .22f + .78f * l * l * (3 - 2 * l), px = std::max(u * iw - .5f, 0.f), py = std::max(v * ih - .5f, 0.f); const int x0 = int(px), y0 = int(py), x1 = std::min(x0 + 1, iw - 1), y1 = std::min(y0 + 1, ih - 1); const size_t i = size_t(y) * w + x;
    for (int c = 0; c < 3; c++) { auto at = [&](int a, int b) { return float(im[(size_t(b) * iw + a) * 3 + c]); }; const float fx = px - x0, fy = py - y0; C.back[i * 3 + c] = u8(s * ((at(x0, y0) * (1 - fx) + at(x1, y0) * fx) * (1 - fy) + (at(x0, y1) * (1 - fx) + at(x1, y1) * fx) * fy) + .5f); }
    C.way[i] = way[size_t(int(v * wh)) * ww + int(u * ww)]; }
  stbi_image_free(im); stbi_image_free(way); for (Face& a : faces) a.glyphs.clear();
}
void light(double t) {
  static u32 k[4096]; const float front = float(std::fmod(t, EVERY)) * SPEED, before = front + EVERY * SPEED;      // the pulse before is still under way in the distance
  for (int i = 0; i < 4096; i++) { const float d = (i + .5f) * 16 / 200; float a = .30f; for (float f : {front, before}) if (const float x = f - d; x > 0 && (f == front || t > EVERY)) a += 1.5f * std::min(x / .35f, 1.f) * (.6f * std::exp(-x / 3) + .4f * std::exp(-x / 16)); k[i] = u32(256 * a); }
  for (size_t i = 0; i < C.px.size(); i++) { const u32 a = k[C.way[i] >> 4], q = C.grain[i]; const u8* b = &C.back[i * 3]; auto v = [&](int c) { return std::min((b[c] * a + q) >> 8, 255u); }; C.px[i] = v(0) << 16 | v(1) << 8 | v(2); }
}
}  // namespace

bool setup(Setup& s, const std::vector<gpu::Card>& cards) {
  struct Row { const char* name; std::vector<std::string> of; int at = 0; };
  static const struct { int w, h; const char *name, *note; } sizes[] = {{1280, 720, "1280 × 720, fast", "For slower cards."}, {1920, 1080, "1920 × 1080, as it was made", "A GeForce RTX 5080 shows 60 pictures a second."},
    {2560, 1440, "2560 × 1440, sharper", "A GeForce RTX 5080 shows 60 pictures a second, but not in the heaviest scenes."}, {3840, 2160, "3840 × 2160, sharpest", "Too much for a GeForce RTX 5080: 30 pictures a second in the heavier scenes."}};
  auto cut = [](const std::string& n) { return letters(n).size() > 30 ? n.substr(0, 28) + "…" : n; }; auto gb = [](u64 mb) { return std::to_string((mb + 512) >> 10) + " GB"; };
  Row rows[] = {{"GRAPHICS CARD", {}}, {"MONITOR", {}}, {"QUALITY", {}, 1}, {"MODE", {"full screen", "window"}}, {"SOUND", {"on", "off"}}}; const int N = std::size(rows); int focus = N;      // N: START
  for (auto& c : cards) rows[0].of.push_back(cut(c.name) + ", " + gb(c.mb)); for (auto& q : sizes) rows[2].of.push_back(q.name);
  int n = 0; SDL_DisplayID* ids = SDL_GetDisplays(&n); float mx = 0, my = 0; SDL_GetGlobalMouseState(&mx, &my); const SDL_Point mouse{int(mx), int(my)}; const SDL_DisplayID here = SDL_GetDisplayForPoint(&mouse); std::vector<SDL_DisplayID> monitors(ids, ids + n); SDL_free(ids); if (!n) return true;
  for (int i = 0; i < n; i++) { const SDL_DisplayMode* m = SDL_GetDesktopDisplayMode(monitors[i]); const char* name = SDL_GetDisplayName(monitors[i]); std::string l = cut(name ? name : "") ; if (n > 1) l = std::to_string(i + 1) + ": " + l;
    if (m) l += ", " + std::to_string(int(std::lround(m->w * m->pixel_density))) + " × " + std::to_string(int(std::lround(m->h * m->pixel_density))) + ", " + std::to_string(int(std::lround(m->refresh_rate))) + " Hz"; rows[1].of.push_back(l); if (monitors[i] == here) rows[1].at = i; }

  float big = std::max(SDL_GetDisplayContentScale(here), 1.f); SDL_Rect room{}; if (SDL_GetDisplayUsableBounds(here, &room) && room.w > 0) big = std::min({big, room.w * .95f / WIDE, room.h * .9f / HIGH});
  SDL_Window* win = SDL_CreateWindow("REAL TIME", int(WIDE * big), int(HIGH * big), SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN); if (!win) return true;      // then the film starts as if nobody had chosen anything
  SDL_SetWindowPosition(win, SDL_WINDOWPOS_CENTERED_DISPLAY(here), SDL_WINDOWPOS_CENTERED_DISPLAY(here)); SDL_ShowWindow(win); SDL_RaiseWindow(win); load(0, "IBMPlexMono-Light.ttf"); load(1, "IBMPlexSans-ExtraLight.ttf");
  const float X = 56, V = 226, TOP = 186, STEP = 38, BX = 56, BY = 438, BW = 168, BH = 46; auto rowAt = [&](float x, float y) { if (x >= BX && x < BX + BW && y >= BY && y < BY + BH) return N; const int i = int(std::floor((y - TOP + 25) / STEP)); return x > X - 16 && x < 720 && i >= 0 && i < N ? i : -1; };
  auto turn = [&](int by) { if (focus < N) { Row& r = rows[focus]; const int k = int(r.of.size()); r.at = (r.at + by + k) % k; } };
  bool go = false, on = true; const Uint64 t0 = SDL_GetTicksNS(); Uint64 pressed = 0;
  while (on && !go) {
    const auto& size = sizes[rows[2].at]; const u64 has = cards[rows[0].at].mb; const bool fits = has >= u64(needs(size.w, size.h)); SDL_Event e;
    while (SDL_PollEvent(&e)) switch (e.type) {
      case SDL_EVENT_QUIT: case SDL_EVENT_WINDOW_CLOSE_REQUESTED: on = false; break;
      case SDL_EVENT_MOUSE_MOTION: case SDL_EVENT_MOUSE_BUTTON_DOWN: { int w, h; SDL_GetWindowSize(win, &w, &h); const bool press = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN; if (!press && SDL_GetTicksNS() - t0 < 500000000) break; const float x = (press ? e.button.x : e.motion.x) * WIDE / w, y = (press ? e.button.y : e.motion.y) * HIGH / h; const int i = rowAt(x, y); if (i < 0) break; focus = i;
        if (press && e.button.button == SDL_BUTTON_LEFT && e.button.timestamp - pressed > 50000000) { pressed = e.button.timestamp;      // SDL reports a very short press, such as a tap on a touchpad, twice under X11
          if (i == N) go = fits; else turn(x > V - 26 && x < V - 4 ? -1 : 1); } } break;
      case SDL_EVENT_KEY_DOWN: switch (e.key.key) { case SDLK_ESCAPE: on = false; break; case SDLK_RETURN: case SDLK_KP_ENTER: go = fits; break; case SDLK_SPACE: if (focus == N) go = fits; else turn(1); break; case SDLK_RIGHT: turn(1); break; case SDLK_LEFT: turn(-1); break;
        case SDLK_DOWN: focus = (focus + 1) % (N + 1); break; case SDLK_UP: focus = (focus + N) % (N + 1); break; case SDLK_TAB: focus = (focus + (e.key.mod & SDL_KMOD_SHIFT ? N : 1)) % (N + 1); break; default: break; } break; }
    int w = 0, h = 0; SDL_GetWindowSizeInPixels(win, &w, &h); if (w < 1 || h < 1) { SDL_Delay(30); continue; } if (w != C.w || h != C.h) fit(w, h);
    light((SDL_GetTicksNS() - t0) * 1e-9 + .2); text(1, "REAL TIME", X - 3, 104, 62, 1, 9);
    for (int i = 0; i < N; i++) { const Row& r = rows[i]; const bool f = i == focus; const float y = TOP + i * STEP; text(0, r.name, X, y, 14, f ? .95f : .60f, 1.2f); const float end = text(0, r.of[r.at], V, y, 16, f ? 1 : .85f, 0);
      if (r.of.size() > 1) { text(0, "‹", V - 20, y, 19, f ? 1 : .45f); text(0, "›", end + 9, y, 19, f ? 1 : .45f); } if (f) box(X - 16, y - 16, X - 14, y + 5, 1); }
    const std::string note = fits ? size.note : "This card has " + gb(has) + " of memory. At this quality REAL TIME needs " + gb(needs(size.w, size.h) + 1535) + ".";      // the desktop takes some, too
    text(0, note, X, 398, 14, fits ? .60f : 1, 0);
    const bool f = focus == N; const float a = fits ? 1 : .35f; if (f && fits) box(BX, BY, BX + BW, BY + BH, .92f); else { box(BX, BY, BX + BW, BY + 1, a); box(BX, BY + BH - 1, BX + BW, BY + BH, a); box(BX, BY + 1, BX + 1, BY + BH - 1, a); box(BX + BW - 1, BY + 1, BX + BW, BY + BH - 1, a); }
    { const float x0 = BX + (BW - (text(0, "START", 0, 0, 20, 0, 5) - 5)) / 2; text(0, "START", x0, BY + 30, 20, a, 5, f && fits ? 8 : 240); }
    text(0, "While it plays:  Esc leave   F full screen or window   Space pause   ← → jump   ↑ ↓ brighter, darker", X, 517, 13, .55f, -.4f);
    if (SDL_Surface* to = SDL_GetWindowSurface(win)) { if (SDL_Surface* from = SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_XRGB8888, C.px.data(), w * 4)) { SDL_BlitSurface(from, nullptr, to, nullptr); SDL_DestroySurface(from); } SDL_UpdateWindowSurface(win); } SDL_Delay(15);
  }
  if (go) { s.card = rows[0].at; s.monitor = monitors[rows[1].at]; s.w = sizes[rows[2].at].w; s.h = sizes[rows[2].at].h; s.window = rows[3].at; s.sound = !rows[4].at; }
  SDL_DestroyWindow(win); C = {}; for (Face& a : faces) a = {}; return go;
}
