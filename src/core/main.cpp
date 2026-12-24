// REAL TIME: window, audio clock, capture, benchmark.
#include "cuts.h"
#include "os.h"
#include "setup.h"
#include "world.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#define STB_IMAGE_IMPLEMENTATION
#include "../../third_party/stb/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../../third_party/stb/stb_image_write.h"
using namespace gpu;

static int W = 1920, H = 1080;
static Img hdr, depthImg, ldr;
static double seconds() { using namespace std::chrono; return duration<double>(steady_clock::now().time_since_epoch()).count(); }

// ------------------------------------------------------------------ files
static std::vector<std::string> asked; static std::mutex askedM;                            // ASSETLOG=file: which assets a run asked for; it also keeps the compiled pipelines
std::string assetPath(const std::string& r) { { std::lock_guard<std::mutex> l(askedM); asked.push_back(r); } return g.root + "/assets/" + r; }
bool readFile(const std::string& p, std::vector<u8>& o) {
  FILE* f = fopen(p.c_str(), "rb"); if (!f) return false; fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f); o.resize(n); bool ok = fread(o.data(), 1, n, f) == size_t(n); fclose(f); return ok;
}
// The packed folder lists its files: better to say at once that one is missing than to show a wrong picture later
static void whole() {
  std::ifstream f(g.root + "/files.txt"); long long n; std::string p, first = "files.txt"; std::error_code e; int bad = !f && !std::filesystem::exists(g.root + "/assets", e);
  while (f >> n && std::getline(f >> std::ws, p)) if (const long long is = std::filesystem::file_size(g.root + "/" + p, e); e || (n && is != n)) if (!bad++) first = p;      // 0: of any size
  if (bad) quit("The folder of REAL TIME is not complete: " + first + (bad > 1 ? " and " + std::to_string(bad - 1) + " more files are" : " is") + " missing or cut short. Start get-data in the same folder: it downloads the film's data, 3.4 GB. If it has done so already, delete the folder assets first.");
}
bool loadRtm(const std::string& path, Mesh& m) {
  std::vector<u8> d; if (!readFile(path, d) || d.size() < 16 || memcmp(d.data(), "RTM1", 4)) { fprintf(stderr, "mesh missing: %s\n", path.c_str()); return false; }
  u32 v, t, f; memcpy(&v, &d[4], 4); memcpy(&t, &d[8], 4); memcpy(&f, &d[12], 4); const u8* p = &d[16]; bool ok = true;
  auto take = [&](auto& a, size_t n) { a.resize(n); size_t b = n * sizeof(a[0]); if (p + b > d.data() + d.size()) { fprintf(stderr, "mesh cut short: %s\n", path.c_str()); ok = false; return; } memcpy(a.data(), p, b); p += b; };
  take(m.p, v); if (f & 1) take(m.n, v); if (f & 2) take(m.uv, v); take(m.idx, size_t(t) * 3); if (f & 4) take(m.id, t); return ok;
}

// ------------------------------------------------------------------ timeline
struct Segment { double bar0, bar1; int world; };
// 108-114 is the canon: three beats on Earth, three on the Moon, four times
static const Segment segs[] = {{0, 63, 0}, {63, 88, 1}, {88, 108, 2}, {108, 108.75, 1}, {108.75, 109.5, 2}, {109.5, 110.25, 0}, {110.25, 111, 2}, {111, 111.75, 1}, {111.75, 112.5, 2}, {112.5, 113.25, 0}, {113.25, 120.5, 2}};
static World* worlds[3];
static int only = -1;                      // --world n: load just that one
static int worldAt(double t) { double b = mus::bars(t); for (auto& s : segs) if (b >= s.bar0 && b < s.bar1) return s.world; return 2; }

static std::map<std::string, std::vector<float>> times;
static float brighter = 1;                 // arrow keys up and down, for monitors and rooms that differ
static std::string info; static float gpuMs = 0;      // key I: pictures a second and the card's time for one, top left
// Cuts: the row of cuts.h in whose afterimage t lies, or -1
static int cutAt(double t) { double b = mus::bars(t); int k = -1; for (int i = 0; i < int(std::size(cuts)); i++) if (b >= cuts[i].bar - 1e-7 && b < cuts[i].bar + cuts[i].beats / 4) k = i; return k; }
static bool cutSoon(double t) { for (auto& q : cuts) if (double c = mus::bar(q.bar); c > t + 1e-6 && c < t + .1) return true; return false; }
static bool keepAll = false; static int heldFor = -1; static double lastT = -1;      // the cut whose old picture is held; the time of the last picture kept
static void draw(VkCommandBuffer c, int slot, double t, float shutter) {
  const int k = cutAt(t); if (k >= 0 && heldFor != k) { post::hold(c); heldFor = k; }
  Frame f; f.c = c; f.slot = slot; f.t = t; f.shutter = shutter; f.w = W; f.h = H; f.hdr = hdr; f.depth = depthImg;
  stampReset(c, slot); World* w = t < 0 ? nullptr : worlds[worldAt(t)];
  if (w) w->render(f); else { clear(c, hdr); clear(c, depthImg, 1e30f); f.look.fade = 0; }
  if (gpu::hook("CLEAN")) f.look.grain = 0;                                // measuring: no film grain
  f.look.gain = f.look.gain * brighter; if (!info.empty()) f.look.text.push_back({info, 64, 84, 28, 1.4f, .9f});
  const bool keep = keepAll || cutSoon(t); barrier(c); post::render(f, ldr, k < 0 ? 0 : float(mus::bars(t) - cuts[k].bar) * 4, k, keep); barrier(c); if (keep) lastT = t;
}
// Whoever comes to a moment just after a cut from elsewhere (a still, a jump in the film) must see the old picture first: the last one of the film's 60 a second
static void ready(int slot, double t) {
  const int k = cutAt(t); if (k < 0 || heldFor == k) return; const double c = mus::bar(cuts[k].bar), before = (std::ceil(c * 60 - 1e-6) - 1) / 60; if (lastT > c - .06 && lastT < c) return;
  ready(slot, before); waitIdle(); now([&](VkCommandBuffer b) { draw(b, slot, before, 1.f / 120); });
}

// ------------------------------------------------------------------ capture
static void grab(double t, std::vector<u8>& px, float shutter, int slot) { ready(slot, t); now([&](VkCommandBuffer c) { draw(c, slot, t, shutter); });      // slot: they take turns, as in the window
  px.resize(size_t(W) * H * 4); read(ldr, px.data(), px.size()); }
static void report(const char* title) {
  printf("%s (mean, least)\n", title); double sum = 0; std::vector<std::pair<double, std::string>> r;
  for (auto& k : times) { double s = 0; for (float x : k.second) s += x; s /= k.second.size(); r.push_back({s, k.first}); if (k.first != "total") sum += s; }
  std::sort(r.rbegin(), r.rend()); for (auto& x : r) { auto& v = times[x.second]; printf("  %-22s %7.3f %7.3f ms\n", x.second.c_str(), x.first, *std::min_element(v.begin(), v.end())); } times.clear();
}
static float lastMs = 0;                  // the card's time for the last picture that is done
static void collect(int slot) { double s = 0; for (auto& q : stamps(slot)) { times[q.name].push_back(float(q.ms)); s += q.ms; } if (s > 0) { times["total"].push_back(lastMs = float(s)); gpuMs += (float(s) - gpuMs) * .1f; } }
static double parseTime(const char* s) { return s[0] == 'b' ? mus::bar(atof(s + 1)) : atof(s); }

// ------------------------------------------------------------------ audio
static std::vector<int16_t> pcm; static std::atomic<long> audioPos{0}; static std::atomic<double> audioStamp{0}; static std::atomic<bool> audioOn{false};
static void SDLCALL feed(void*, SDL_AudioStream* st, int need, int) {
  long p = audioPos, n = need / 4; std::vector<int16_t> z(n * 2, 0);
  if (audioOn) { long a = std::max(0l, -p), b = std::min<long>(n, long(pcm.size() / 2) - p); if (b > a) memcpy(&z[a * 2], &pcm[(p + a) * 2], (b - a) * 4); audioPos = p + n; audioStamp = seconds(); }
  SDL_PutAudioStreamData(st, z.data(), int(n * 4));
}
static bool loadWav(const std::string& path) {
  std::vector<u8> d; if (!readFile(path, d) || d.size() < 44) return false; size_t o = 12; int ch = 2, bits = 16, fmt = 1;
  while (o + 8 <= d.size()) { u32 n; memcpy(&n, &d[o + 4], 4); const u8* q = &d[o + 8];
    if (!memcmp(&d[o], "fmt ", 4)) { u16 v[8]; memcpy(v, q, 16); fmt = v[0]; ch = v[1]; bits = v[7]; }
    if (!memcmp(&d[o], "data", 4)) { n = u32(std::min<size_t>(n, d.size() - o - 8)); size_t k = n / (bits / 8);
      pcm.resize(k); for (size_t i = 0; i < k; i++) { if (bits == 16) memcpy(&pcm[i], q + i * 2, 2); else if (bits == 24) pcm[i] = int16_t(q[i * 3 + 1] | q[i * 3 + 2] << 8); else if (fmt == 3) { float x; memcpy(&x, q + i * 4, 4); pcm[i] = int16_t(std::max(-1.f, std::min(1.f, x)) * 32767); } }
      return ch == 2; }
    o += 8 + n + (n & 1); }
  return false;
}

// ------------------------------------------------------------------ window
static SDL_Window* win; static VkSurfaceKHR surf; static VkSwapchainKHR sc; static std::vector<VkImage> scImg; static std::vector<VkSemaphore> scDone; static VkExtent2D scExt;
static bool vsync = true;
static void makeSwapchain() {
  waitIdle(); VkSurfaceCapabilitiesKHR cap; vkGetPhysicalDeviceSurfaceCapabilitiesKHR(g.phys, surf, &cap); int pw, ph; SDL_GetWindowSizeInPixels(win, &pw, &ph);
  scExt = cap.currentExtent.width != ~0u ? cap.currentExtent : VkExtent2D{u32(pw), u32(ph)}; if (!scExt.width || !scExt.height) { SDL_Delay(10); return; }      // put away into the task bar, under Windows: the film goes on unseen
  u32 n = 0; vkGetPhysicalDeviceSurfaceFormatsKHR(g.phys, surf, &n, nullptr); std::vector<VkSurfaceFormatKHR> fm(n); vkGetPhysicalDeviceSurfaceFormatsKHR(g.phys, surf, &n, fm.data()); VkSurfaceFormatKHR pick = fm[0];
  for (auto& f : fm) if (f.format == VK_FORMAT_B8G8R8A8_UNORM && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) pick = f;
  VkPresentModeKHR mode = VK_PRESENT_MODE_FIFO_KHR; if (!vsync) { u32 m = 0; vkGetPhysicalDeviceSurfacePresentModesKHR(g.phys, surf, &m, nullptr); std::vector<VkPresentModeKHR> pm(m); vkGetPhysicalDeviceSurfacePresentModesKHR(g.phys, surf, &m, pm.data()); for (auto x : pm) if (x == VK_PRESENT_MODE_MAILBOX_KHR) mode = x; }
  VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR}; ci.surface = surf; ci.minImageCount = std::max(cap.minImageCount, 3u); if (cap.maxImageCount) ci.minImageCount = std::min(ci.minImageCount, cap.maxImageCount);
  ci.imageFormat = pick.format; ci.imageColorSpace = pick.colorSpace; ci.imageExtent = scExt; ci.imageArrayLayers = 1; ci.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT; ci.preTransform = cap.currentTransform; ci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR; ci.presentMode = mode; ci.clipped = VK_TRUE; ci.oldSwapchain = sc;
  VkSwapchainKHR old = sc; check(vkCreateSwapchainKHR(g.dev, &ci, nullptr, &sc), "vkCreateSwapchainKHR"); if (old) vkDestroySwapchainKHR(g.dev, old, nullptr);
  vkGetSwapchainImagesKHR(g.dev, sc, &n, nullptr); scImg.resize(n); vkGetSwapchainImagesKHR(g.dev, sc, &n, scImg.data()); for (auto s : scDone) vkDestroySemaphore(g.dev, s, nullptr); scDone.resize(n); VkSemaphoreCreateInfo si{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO}; for (auto& s : scDone) vkCreateSemaphore(g.dev, &si, nullptr, &s);
}
static VkCommandBuffer cmd[2]; static VkFence fence[2]; static VkSemaphore got[2]; static int slot;
static bool fits(VkResult r, const char* what) { if (r == VK_ERROR_SURFACE_LOST_KHR) os::leave(0); if (r == VK_ERROR_OUT_OF_DATE_KHR) return false; check(r, what); return true; }      // false: the window has another size now. A window that is gone: somebody has closed it
static bool present(const std::function<void(VkCommandBuffer)>& f, bool times_ = true) {      // draws into ldr, shows it
  if (!sc) return false;      // put away since before the first picture
  await(fence[slot]); if (times_) collect(slot);
  u32 i = 0; VkResult r = vkAcquireNextImageKHR(g.dev, sc, 250000000, got[slot], 0, &i); if (!fits(r, "vkAcquireNextImageKHR")) return false;
  if (r == VK_TIMEOUT) return false;      // the desktop gives no picture back: it hides the window, or has lost its place (Wayland, see main). The keys must work meanwhile, and a new chain gets it going again
  vkResetFences(g.dev, 1, &fence[slot]);
  VkCommandBuffer c = cmd[slot]; VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}; bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT; vkBeginCommandBuffer(c, &bi); stampReset(c, slot); barrier(c); f(c);
  VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2}; b.srcStageMask = b.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT; b.srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT; b.dstAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT | VK_ACCESS_2_MEMORY_READ_BIT; b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; b.image = scImg[i]; b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
  VkDependencyInfo di{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; di.imageMemoryBarrierCount = 1; di.pImageMemoryBarriers = &b; vkCmdPipelineBarrier2(c, &di);
  VkClearColorValue k{}; VkImageSubresourceRange sr{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}; vkCmdClearColorImage(c, scImg[i], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &k, 1, &sr); barrier(c);
  int ww = scExt.width, hh = scExt.height, dw = ww, dh = int(int64_t(ww) * H / W); if (dh > hh) { dh = hh; dw = int(int64_t(hh) * W / H); }
  { VkImageBlit bl{}; bl.srcSubresource = bl.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; bl.srcOffsets[1] = {W, H, 1}; bl.dstOffsets[0] = {(ww - dw) / 2, (hh - dh) / 2, 0}; bl.dstOffsets[1] = {(ww + dw) / 2, (hh + dh) / 2, 1}; vkCmdBlitImage(c, ldr.h, VK_IMAGE_LAYOUT_GENERAL, scImg[i], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bl, VK_FILTER_LINEAR); }
  b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; b.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR; vkCmdPipelineBarrier2(c, &di); vkEndCommandBuffer(c);
  VkPipelineStageFlags st = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT; VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO}; si.waitSemaphoreCount = 1; si.pWaitSemaphores = &got[slot]; si.pWaitDstStageMask = &st; si.commandBufferCount = 1; si.pCommandBuffers = &c; si.signalSemaphoreCount = 1; si.pSignalSemaphores = &scDone[i]; std::unique_lock<std::mutex> ql(queueLock()); r = vkQueueSubmit(g.q, 1, &si, fence[slot]); if (r < 0) ql.unlock(); check(r, "vkQueueSubmit");
  VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR}; pi.waitSemaphoreCount = 1; pi.pWaitSemaphores = &scDone[i]; pi.swapchainCount = 1; pi.pSwapchains = &sc; pi.pImageIndices = &i; r = vkQueuePresentKHR(g.q, &pi); ql.unlock(); slot ^= 1; return fits(r, "vkQueuePresentKHR") && r == VK_SUCCESS;
}
static float prog0, prog1; static bool haveWin; static std::atomic<float> part[3]; static thread_local int loading = -1;      // a world that loads on its own thread only notes how far it is
// Why the program must end, in a window of its own: the program starts itself again and does nothing but show it. So the card's memory is free at once, and no thread that loads is in the way
static void tell(const char* why) { os::again("--sorry", why); }
static int sorry(std::string s) {
#ifdef _WIN32
  os::box(s.c_str());
#else
  for (size_t a = 0, b; a + 60 < s.size() && (b = s.rfind(' ', a + 60)) != s.npos && b > a; a = b + 1) s[b] = '\n';      // in short lines: with a long one SDL's own box (3.4.2 on X11) never comes back
  SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "REAL TIME", s.c_str(), nullptr);
#endif
  return 3;
}
void progress(float x) { if (loading >= 0) { part[loading] = x; return; } if (haveWin) { SDL_Event e; while (SDL_PollEvent(&e)) if (e.type == SDL_EVENT_QUIT || (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE)) os::leave(0); else if (e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) makeSwapchain(); if (!present([&](VkCommandBuffer c) { post::loading(c, slot, ldr, prog0 + (prog1 - prog0) * x); }, false)) makeSwapchain(); } }

int main(int argc, char** argv) {
  std::map<std::string, std::vector<std::string>> o; std::string k;
  for (int i = 1; i < argc; i++) { std::string a = argv[i]; if (a.rfind("--", 0) == 0) { k = a.substr(2); o[k]; } else o[k].push_back(a); }
  auto arg = [&](const char* n, int i, const char* def) { auto it = o.find(n); return it != o.end() && int(it->second.size()) > i ? it->second[i].c_str() : def; };
  std::string r = os::self(); r = r.substr(0, r.rfind('/')); g.root = std::filesystem::exists(r + "/files.txt") || std::filesystem::exists(r + "/assets") ? r : r.substr(0, r.rfind('/'));      // the packed folder, or the one that holds build/
  if (o.count("root")) g.root = arg("root", 0, ".");
  static const std::set<std::string> known = {"window", "from", "mute", "novsync", "every", "av", "shot", "out", "sheet", "cols", "at", "scout", "video", "codec", "bench", "cost", "before", "last", "size", "world", "validate", "root", "dev", "times", "sorry"};
  bool lost = argc > 1 && argv[1][0] != '-'; for (auto& x : o) if (!known.count(x.first)) lost = true;
  if (lost) { printf("rt [--window] [--from T] [--mute] [--novsync] [--every REFRESHES] [--av MS]\n   --shot T [T ...] [--out F] | --sheet T0 T1 N [--cols C] [--out F] | --at T T ... [--cols C] | --video T0 T1 FPS OUT [--before FILE] [--last FILE] | --bench T0 T1 [FPS] | --cost T0 T1 [BARS=.25 TRIES=10 SHOW_OVER_MS=9]\n   T in seconds or bBAR (b32.25)   --size W H  --world N  --validate --times FILE\n   without any option: a window to choose the card, the monitor and the quality\n"); return o.count("help") ? 0 : 2; }
  W = atoi(arg("size", 0, "1920")); H = atoi(arg("size", 1, "1080")); if (o.count("world")) only = atoi(arg("world", 0, "0"));
  haveWin = !o.count("shot") && !o.count("scout") && !o.count("at") && !o.count("sheet") && !o.count("video") && !o.count("bench") && !o.count("cost"); std::vector<const char*> ext;
  if (haveWin) {      // X11 first, on a Wayland desktop, too: there, with GNOME 50 and NVIDIA 595, the desktop stopped giving pictures back after some seconds (seen in every run in a headless one; SDL_VIDEO_DRIVER=wayland tries it)
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "x11,wayland,windows"); SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1"); if (!SDL_Init(SDL_INIT_VIDEO)) quit(std::string("REAL TIME finds no desktop to show itself on (") + SDL_GetError() + ").");
    if (o.count("sorry")) return sorry(arg("sorry", 0, "")); if (!getenv("NOBOX")) complain = tell;      // NOBOX=1: a script runs it, nobody can click
    if (!SDL_Vulkan_LoadLibrary(nullptr)) lacking("There is no driver for Vulkan here."); Uint32 c; auto e = SDL_Vulkan_GetInstanceExtensions(&c); ext.assign(e, e + c);
  }
  whole(); g.show = haveWin; init(ext, o.count("validate")); Setup chosen;
  if (haveWin) {
    if (argc == 1 && !getenv("NOBOX")) { if (!setup(chosen, cards())) os::leave(0); W = chosen.w; H = chosen.h; if (chosen.window) o["window"]; if (!chosen.sound) o["mute"]; }
    Sint64 at = SDL_WINDOWPOS_UNDEFINED;
#ifdef _WIN32      // the screen the mouse is on: elsewhere the desktop sees to that
    float mx = 0, my = 0; SDL_GetGlobalMouseState(&mx, &my); const SDL_Point mouse{int(mx), int(my)}; at = SDL_WINDOWPOS_CENTERED_DISPLAY(SDL_GetDisplayForPoint(&mouse));
#endif
    if (chosen.monitor) at = SDL_WINDOWPOS_CENTERED_DISPLAY(chosen.monitor);
    const SDL_PropertiesID q = SDL_CreateProperties(); SDL_SetStringProperty(q, SDL_PROP_WINDOW_CREATE_TITLE_STRING, "REAL TIME");
    for (auto [k, v] : {std::pair<const char*, Sint64>{SDL_PROP_WINDOW_CREATE_X_NUMBER, at}, {SDL_PROP_WINDOW_CREATE_Y_NUMBER, at}, {SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, 1280}, {SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, 720}, {SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER, SDL_WINDOW_VULKAN | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_RESIZABLE | (o.count("window") ? 0 : SDL_WINDOW_FULLSCREEN)}}) SDL_SetNumberProperty(q, k, v);
    win = SDL_CreateWindowWithProperties(q); if (!win) lacking(std::string("REAL TIME can't open a window for Vulkan (") + SDL_GetError() + ").");
    vsync = !o.count("novsync"); SDL_HideCursor(); atexit([] { os::leave(0); });      // Xlib ends the program by itself when the window is gone; nothing may be taken down then while other threads still use it
  }
  use(chosen.card); if (haveWin && only < 0) room(needs(W, H)); g.w = W; g.h = H; mus::load(g.root + "/music/out/events.txt");
  hdr = image2(W, H, VK_FORMAT_R16G16B16A16_SFLOAT, 1, true); depthImg = image2(W, H, VK_FORMAT_R32_SFLOAT, 1, true); ldr = image2(W, H, VK_FORMAT_R8G8B8A8_UNORM, 1, true);
  if (haveWin) {
    if (!SDL_Vulkan_CreateSurface(win, g.inst, nullptr, &surf)) quit(std::string("REAL TIME can't draw into its window (") + SDL_GetError() + ").");
    VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, g.cpool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 2}; vkAllocateCommandBuffers(g.dev, &ai, cmd); VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, nullptr, VK_FENCE_CREATE_SIGNALED_BIT}; VkSemaphoreCreateInfo si{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    for (int i = 0; i < 2; i++) { vkCreateFence(g.dev, &fi, nullptr, &fence[i]); vkCreateSemaphore(g.dev, &si, nullptr, &got[i]); } makeSwapchain();
  }
  double ta = 0, tb = mus::END; if (o.count("shot") || o.count("at")) { ta = 1e9; tb = 0; for (auto& s : o[o.count("at") ? "at" : "shot"]) { ta = std::min(ta, parseTime(s.c_str())); tb = std::max(tb, parseTime(s.c_str())); } } for (const char* m : {"sheet", "video", "bench", "cost"}) if (o.count(m)) { ta = parseTime(arg(m, 0, "0")); tb = parseTime(arg(m, 1, "1e9")); }
  double t0 = seconds(); post::load(W, H); if (haveWin || o.count("bench") || o.count("cost")) prebuild([](float x) { prog0 = 0; prog1 = 1; progress(x * .3f); });
  World* (*mk[3])() = {makeCistern, makeCity, makeSpace}; if (gpu::hook("SKYTEST")) mk[1] = makeSkyTest;
  std::vector<std::thread> th; std::atomic<int> left{0}; int jobs = 0;       // the worlds load side by side (SERIAL=1: one after another)
  for (int i = 0; i < 3; i++) { bool need = false; for (auto& s : segs) if (s.world == i && mus::bar(s.bar1) > ta && mus::bar(s.bar0) <= tb) need = true; if (only >= 0) need = i == only; if (!need) continue;
    th.emplace_back([&, i] { loading = i; double c0 = seconds(); if ((worlds[i] = mk[i]())) worlds[i]->load(); fprintf(stderr, "world %d: %.1f s\n", i, seconds() - c0); part[i] = 1; left--; }); left++; jobs++; if (getenv("SERIAL")) { th.back().join(); th.pop_back(); } }
  prog0 = .3f; prog1 = .9f; while (left > 0) { progress((part[0] + part[1] + part[2]) / std::max(jobs, 1)); std::this_thread::sleep_for(std::chrono::milliseconds(5)); } for (auto& t : th) t.join();
  if (haveWin) {                                                        // one frame of every half bar, unseen: everything is compiled and in the card's memory before the start
    float worst = 0; for (double b = 0; b < 120; b += .5) { double t = mus::bar(b + .26), c0 = seconds(); if (only >= 0 && worldAt(t) != only) continue; ready(0, t); now([&](VkCommandBuffer c) { draw(c, 0, t, 1.f / 120); }); collect(0); worst = std::max(worst, float(seconds() - c0)); prog0 = .9f; prog1 = 1; progress(float(b / 120)); }
    times.clear(); fprintf(stderr, "slowest warm-up frame %.1f ms\n", worst * 1000); }
  if (haveWin || o.count("bench")) loaded();
  fprintf(stderr, "loaded in %.1f s\n", seconds() - t0); std::vector<u8> px;

  if (o.count("shot")) { auto& v = o["shot"]; std::string out = arg("out", 0, "out/shot.png");
    for (size_t i = 0; i < v.size(); i++) { grab(parseTime(v[i].c_str()), px, 1.f / 120, i & 1); collect(i & 1); std::string f = out; if (v.size() > 1) f.insert(f.rfind('.'), "_" + v[i]); if (!stbi_write_png(f.c_str(), W, H, 4, px.data(), W * 4)) quit("REAL TIME can't write the file " + f + "."); } report("gpu"); }
  else if (o.count("sheet") || o.count("scout") || o.count("at")) {    // scout FILE: one picture per line "time x,y,z,atx,aty,atz,fov"; at T T ...: one per time
    std::vector<std::pair<double, std::string>> cams; if (o.count("scout")) { FILE* f = fopen(arg("scout", 0, ""), "r"); char l[256], ts[32], cs[200]; while (f && fgets(l, sizeof l, f)) if (sscanf(l, "%31s %199s", ts, cs) == 2) cams.push_back({parseTime(ts), cs}); }
    if (o.count("at")) for (auto& s : o["at"]) cams.push_back({parseTime(s.c_str()), ""});
    int cnt = cams.empty() ? atoi(arg("sheet", 2, "16")) : int(cams.size()), cols = atoi(arg("cols", 0, "4")), rows = (cnt + cols - 1) / cols, sw = W / 3, sh = H / 3; std::vector<u8> s(size_t(sw) * cols * sh * rows * 3);
    for (int i = 0; i < cnt; i++) { if (!cams.empty() && !cams[i].second.empty()) os::set("CAM", cams[i].second.c_str()); grab(cams.empty() ? ta + (tb - ta) * i / std::max(1, cnt - 1) * .999999 : cams[i].first, px, 1.f / 120, i & 1); int ox = i % cols * sw, oy = i / cols * sh;
      for (int y = 0; y < sh; y++) for (int x = 0; x < sw; x++) for (int c = 0; c < 3; c++) { int q = 0; for (int j = 0; j < 9; j++) q += px[((y * 3 + j / 3) * W + x * 3 + j % 3) * 4 + c]; s[(size_t(oy + y) * sw * cols + ox + x) * 3 + c] = u8(q / 9); } }
    if (const char* f = arg("out", 0, "out/sheet.png"); !stbi_write_png(f, sw * cols, sh * rows, 3, s.data(), sw * cols * 3)) quit(std::string("REAL TIME can't write the file ") + f + ".");
  }
  else if (o.count("video")) {
    double fps = atof(arg("video", 2, "60")); std::string out = arg("video", 3, "out/video.mp4"), wav = g.root + "/music/out/music.wav", cmdl = "ffmpeg -v error -y -f rawvideo -pix_fmt rgba -s " + std::to_string(W) + "x" + std::to_string(H) + " -r " + std::to_string(fps) + " -i - ";
    if (std::filesystem::exists(wav)) cmdl += "-ss " + std::to_string(std::max(0., ta)) + " -i " + os::quoted(wav) + " -c:a aac -b:a 320k -shortest "; cmdl += std::string("-vf scale=out_color_matrix=bt709:out_range=tv,format=yuv420p,setparams=color_primaries=bt709:color_trc=bt709 ") + arg("codec", 0, "-c:v h264_nvenc -preset p7 -cq 16 -b:v 0") + " -movflags +faststart " + os::quoted(out);
    FILE* p = os::pipe(cmdl); int cnt = int((tb - ta) * fps); if (o.count("before")) { std::vector<u8> d; if (readFile(arg("before", 0, ""), d) && d.size() == size_t(W) * H * 4) { write(post::kept(), d.data(), d.size()); lastT = ta - 1 / fps; } }      // before, last: files that carry the last picture of one part of the film over to the next, whose world is another
    for (int i = 0; i < cnt; i++) { keepAll = o.count("last") && i == cnt - 1; grab(ta + i / fps, px, float(.5 / fps), i & 1); if (!p || fwrite(px.data(), 1, px.size(), p) != px.size()) break; if (i % 60 == 0) { fprintf(stderr, "\r%d / %d", i, cnt); } } if (!p || os::close(p)) quit("ffmpeg has failed or isn't installed: " + out + " is not whole."); fprintf(stderr, "\n");
    if (keepAll) { read(post::kept(), px.data(), px.size()); if (FILE* f = fopen(arg("last", 0, "out/last.raw"), "wb")) { fwrite(px.data(), 1, px.size(), f); fclose(f); } }
  }
  else if (o.count("cost")) {                                            // the least gpu time of N tries, moment by moment: usable while others keep the card busy
    double step = mus::bar(atof(arg("cost", 2, ".25"))); int n = atoi(arg("cost", 3, "10")); std::vector<std::pair<float, double>> f; std::map<int, float> mx;
    for (double t = ta + step * .4; t < tb; t += step) { if (only >= 0 && worldAt(t) != only) continue; float best = 1e9; std::string what; ready(0, t); for (int i = 0; i < n; i++) { now([&](VkCommandBuffer c) { draw(c, 0, t, 1.f / 120); }); float ms = 0, top = 0; std::string w; for (auto& q : stamps(0)) { ms += float(q.ms); if (q.ms > top) top = float(q.ms), w = q.name; } if (ms > 0 && ms < best) { best = ms; char d[64]; snprintf(d, sizeof d, "%s %.1f", w.c_str(), top); what = d; } }
      f.push_back({best, t}); float& m = mx[int(mus::bars(t))]; m = std::max(m, best); if (best > atof(arg("cost", 4, "9"))) printf("  bar %.2f: %.1f ms (%s)\n", mus::bars(t), best, what.c_str()); fflush(stdout); }
    printf("most per bar:"); for (auto& x : mx) printf(" %d:%.1f", x.first, x.second); std::sort(f.begin(), f.end()); printf("\nmedian %.1f, 95 %% %.1f, most %.1f ms at bar %.2f; %zu moments\n", f[f.size() / 2].first, f[size_t(f.size() * .95)].first, f.back().first, mus::bars(f.back().second), f.size());
  }
  else if (o.count("bench")) {
    double fps = atof(arg("bench", 2, "60")); int cnt = std::max(1, int((tb - ta) * fps)); std::vector<std::pair<float, double>> f; double w0 = seconds();
    for (int i = 0; i < cnt; i++) { double t = ta + i / fps, c0 = seconds(); ready(0, t); now([&](VkCommandBuffer c) { draw(c, 0, t, float(.5 / fps)); }); collect(0); f.push_back({float((seconds() - c0) * 1000), t}); }
    report("mean gpu time per pass"); std::vector<float> s; for (auto& x : f) s.push_back(x.first); std::sort(s.begin(), s.end()); auto q = [&](double p) { return s[size_t(p * (s.size() - 1))]; };
    printf("frame wall time (cpu + gpu, one at a time): median %.2f  p95 %.2f  p99 %.2f  max %.2f ms over %d frames in %.1f s\n", q(.5), q(.95), q(.99), q(1), cnt, seconds() - w0); std::sort(f.rbegin(), f.rend()); printf("slowest at bars:"); for (int i = 0; i < std::min(cnt, 10); i++) printf(" %.2f(%.1f)", mus::bars(f[i].second), f[i].first); printf("\n");
    std::map<int, float> mx; for (auto& x : f) { float& m = mx[int(mus::bars(x.second))]; m = std::max(m, x.first); } printf("max per bar:"); for (auto& x : mx) printf(" %d:%.1f", x.first, x.second); printf("\n");
  }
  else {
    double from = o.count("from") ? parseTime(arg("from", 0, "0")) : -mus::WARNING; bool haveAudio = !o.count("mute"); SDL_AudioStream* as = nullptr;
    if (haveAudio && !loadWav(g.root + "/music/out/music.wav")) { haveAudio = false; fprintf(stderr, "There is no music (music/out/music.wav): it plays without sound.\n"); }
    if (haveAudio) { SDL_AudioSpec sp{SDL_AUDIO_S16LE, 2, 48000}; SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512"); if (SDL_InitSubSystem(SDL_INIT_AUDIO)) as = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &sp, feed, nullptr);
      if (as) { audioPos = long(from * 48000); audioOn = true; SDL_ResumeAudioStreamDevice(as); for (int i = 0; i < 600 && audioStamp == 0; i++) SDL_Delay(5); if (audioStamp == 0) audioStamp = seconds(); }      // the picture follows the sound's clock: it starts when the device asks for the first notes (headphones may have to wake up: 3 s at most)
      else { haveAudio = false; fprintf(stderr, "No sound device works here (%s): it plays without sound.\n", SDL_GetError()); } }
    // On a fast monitor every picture is shown for the same number of refreshes, so that there are at most 76 a second, and time moves in exact steps of that length: no judder
    int every = 1; double step = 0; auto pace = [&] { const SDL_DisplayMode* dm = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(win)); const double hz = dm && dm->refresh_rate > 1 ? dm->refresh_rate : 60;
      if (!o.count("novsync")) every = std::max(1, o.count("every") ? atoi(arg("every", 0, "1")) : int(std::ceil(hz / 76))), step = every / hz; fprintf(stderr, "monitor %.2f Hz, a new picture every %d refresh(es)\n", hz, every); }; pace();
    double av = atof(arg("av", 0, "0")) / 1000;           // how much later the picture comes, for loudspeakers or headphones that are late (Bluetooth)
    double clock = from, last = seconds(); bool run = true, paused = false; int fr = 0, fr0 = 0; double fpsT = seconds(), infoT = fpsT; bool showInfo = false; std::vector<f3> took;      // took: for --times, bar, milliseconds on the clock, on the card
    while (run) {
      SDL_Event e; double jump = 0; bool seek = false;
      while (SDL_PollEvent(&e)) { if (e.type == SDL_EVENT_QUIT) run = false; if (e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) makeSwapchain(); if (e.type == SDL_EVENT_WINDOW_DISPLAY_CHANGED || e.type == SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED) pace();
        if (e.type == SDL_EVENT_KEY_DOWN) switch (e.key.key) { case SDLK_ESCAPE: case SDLK_Q: run = false; break; case SDLK_RIGHT: jump = mus::bar(4); seek = true; break; case SDLK_LEFT: jump = -mus::bar(4); seek = true; break; case SDLK_SPACE: paused = !paused; audioStamp = seconds(); audioOn = !paused; break; case SDLK_PERIOD: av += .01; fprintf(stderr, "picture %+.0f ms\n", av * 1000); break; case SDLK_COMMA: av -= .01; fprintf(stderr, "picture %+.0f ms\n", av * 1000); break; case SDLK_UP: brighter = std::min(brighter * 1.12f, 4.f); break; case SDLK_DOWN: brighter = std::max(brighter / 1.12f, .25f); break; case SDLK_I: case 0x131: /* the I of a Turkish keyboard has no dot */ showInfo = !showInfo; info.clear(); break; case SDLK_F: SDL_SetWindowFullscreen(win, !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN)); break; default: break; } }
      double nowT = seconds(), dt = nowT - last; last = nowT; if (o.count("times")) took.push_back({float(mus::bars(clock)), float(dt * 1000), lastMs}); if (step > 0) { double k = std::max(1., std::round(dt / step)); if (std::abs(dt - k * step) < .45 * step) dt = k * step; }
      if (seek) { clock = std::max(0., clock + jump); if (as) SDL_LockAudioStream(as); audioPos = long(clock * 48000); audioStamp = seconds(); if (as) SDL_UnlockAudioStream(as); }
      if (!paused) { clock += dt; if (haveAudio) { double a = (audioPos - 1024) / 48000. + (nowT - audioStamp) - av; double err = a - clock; if (std::abs(err) > .08) clock = a; else clock += err * .02; } }
      const double t = std::max(-mus::WARNING, clock); if (t >= mus::END) break;
      if (nowT - infoT > .5) { if (showInfo) { char d[80]; snprintf(d, sizeof d, "%.0f FPS   GPU %.1f MS   BAR %d", (fr - fr0) / (nowT - infoT), gpuMs, int(mus::bars(t))); info = d; } fr0 = fr; infoT = nowT; }
      if (o.count("dev") && fr % 30 == 0) reload();
      ready(slot, t); if (!present([&](VkCommandBuffer c) { draw(c, slot, t, float(std::min(.5 * dt, 1. / 90))); })) makeSwapchain();
      for (int i = 1; i < every; i++) if (!present([](VkCommandBuffer) {})) makeSwapchain();      // the same picture again
      if (++fr % 240 == 0) { fprintf(stderr, "bar %.1f  %.1f fps\n", mus::bars(t), 240 / (seconds() - fpsT)); fpsT = seconds(); if (o.count("dev")) report("gpu"); else times.clear(); }
    }
    if (FILE* f = took.empty() ? nullptr : fopen(arg("times", 0, "out/times.txt"), "w")) { for (auto& q : took) fprintf(f, "%.4f %.2f %.2f\n", q.x, q.y, q.z); fclose(f); }
    audioOn = false; if (as) SDL_DestroyAudioStream(as); waitIdle(); SDL_Quit();
  }
  if (const char* e = getenv("ASSETLOG")) if (FILE* f = fopen(e, "w")) { keepPipelines(); std::sort(asked.begin(), asked.end()); asked.erase(std::unique(asked.begin(), asked.end()), asked.end()); for (auto& s : asked) fprintf(f, "%s\n", s.c_str()); fclose(f); }
  waitIdle(); fflush(stdout); os::leave(0);
}
