// Thin Vulkan layer: one device, one queue, one bindless descriptor set, buffers by device address,
// every image always in VK_IMAGE_LAYOUT_GENERAL, one kind of barrier. Shaders see all of it through
// shaders/common/bindless.glsl.
#pragma once
#include <cstdlib>
#include <vulkan/vulkan.h>
#include <cstdint>
#include <cstring>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;

namespace gpu {

struct Buf { VkBuffer h = 0; VkDeviceMemory m = 0; u64 a = 0, size = 0; void* p = nullptr; };   // a: device address, p: mapped
struct Img {
  VkImage h = 0; VkDeviceMemory m = 0; VkImageView v = 0; VkFormat f = VK_FORMAT_UNDEFINED;
  int w = 0, hgt = 0, d = 1, layers = 1, mips = 1;
  int s = -1;                 // index as sampled texture (all mips)
  std::vector<int> u;         // index as storage image, per mip
  std::vector<VkImageView> uv;
};
struct Pipe { VkPipeline p = 0; VkPipelineBindPoint bp; std::string name, vs, fs; std::function<VkPipeline()> make; long long stamp = 0; };
struct Accel { VkAccelerationStructureKHR h = 0; Buf buf; u64 a = 0; int idx = -1; };              // idx: bindless index (TLAS)

struct Ctx {
  VkInstance inst = 0; VkPhysicalDevice phys = 0; VkDevice dev = 0; VkQueue q = 0; u32 qf = 0;
  VkPipelineLayout layout = 0; VkDescriptorSet set = 0; VkDescriptorSetLayout setLayout = 0; VkDescriptorPool dpool = 0;
  VkCommandPool cpool = 0; VkPhysicalDeviceProperties2 props{}; VkPhysicalDeviceMemoryProperties mem{};
  VkPhysicalDeviceAccelerationStructurePropertiesKHR asProps{};
  float tsPeriod = 1; int w = 1920, h = 1080;   // w, h: size of the picture
  std::string root;           // project folder (where build/spv, assets/ and shaders/ are)
  bool show = false;          // somebody watches: the switches for looking and testing (hook) are ignored
  bool playing = false;       // everything is loaded: whatever is still created now would make a picture late, and is reported
};
extern Ctx g;
inline const char* hook(const char* name) { return g.show ? nullptr : getenv(name); }      // CAM=..., EXPO=... and the like, for pictures into files

// ---- set-up
void init(const std::vector<const char*>& instanceExts, bool validate);      // finds the cards; quits if none of them can play the film
struct Card { std::string name; u64 mb; };                // mb: memory of its own
std::vector<Card> cards();                                // those that can play it, the best first
void use(int card);                                       // one of them, from now on
void waitIdle();
extern void (*complain)(const char* why);                 // shows it in a window, if there is one
[[noreturn]] void quit(const std::string& why);           // the program can't go on: says why, in words for the person who started it, and ends
[[noreturn]] void lacking(const std::string& what);       // the same, with what card and driver it needs
void room(u64 megabytes);                                 // quits if the card can't have so much memory for this program
void check(VkResult, const char* what);                   // quits if the driver reports an error
void await(VkFence);                                      // until the card has done the work behind this fence; quits if it takes a minute
std::mutex& queueLock();                       // hold it around anything that touches g.q directly

// ---- buffers and images (create them while loading, never inside a frame: creation submits work of its own)
enum Mem { GPU, UPLOAD, READBACK };            // UPLOAD: device-local and mapped (resizable BAR), write only
Buf  buffer(u64 size, Mem mem = GPU, const void* init = nullptr);
template <class T> Buf buffer(const std::vector<T>& v) { return buffer(v.size() * sizeof(T), GPU, v.data()); }
void write(const Buf&, const void* data, u64 size, u64 offset = 0);        // blocking; any buffer
void read(const Buf&, void* data, u64 size, u64 offset = 0);               // blocking; any buffer
void free(Buf&);
struct ImgDesc { int w = 1, h = 1, d = 1, layers = 1, mips = 1; VkFormat f = VK_FORMAT_R16G16B16A16_SFLOAT; bool cube = false, target = false; };
Img  image(const ImgDesc&);                                                // cube: layers is a multiple of 6
Img  image2(int w, int h, VkFormat f, int mips = 1, bool target = false);
void write(const Img&, const void* data, u64 bytes, int layer = 0, int mip = 0);   // tight rows, one layer
void read(const Img&, void* data, u64 bytes, int layer = 0, int mip = 0);
void genMips(const Img&);                                                  // linear blits
void genMips(VkCommandBuffer, const Img&);
void free(Img&);
int  mipCount(int w, int h);
int  texelBytes(VkFormat);

// ---- pipelines. Names are paths under shaders/, e.g. "cistern/main.comp"
Pipe* comp(const char* name);
struct GfxDesc { const char *vs, *fs; std::vector<VkFormat> color; VkFormat depth = VK_FORMAT_UNDEFINED;
  int blend = 0;              // 0 none, 1 additive, 2 premultiplied alpha, 3 max
  bool depthWrite = true; VkPrimitiveTopology topo = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST; bool cull = false; u32 viewMask = 0; };
Pipe* gfx(const GfxDesc&);                 // no vertex input: fetch by device address; reversed depth (GREATER)
bool reload();                             // rebuild pipelines whose .spv changed
void loaded();                             // call once everything is loaded: gives back what only loading needs, and reports what is created from now on
void prebuild(const std::function<void(float)>& progress);      // all compute pipelines at once, on several threads, so that none is compiled while the demo runs
void keepPipelines();                      // writes what the driver has compiled to build/pipelines_*.bin, for the packed folder: a first start on a card and driver like these needn't compile for a minute; others ignore it

// ---- commands
void bind(VkCommandBuffer, Pipe*);
void push(VkCommandBuffer, const void* data, u32 size);                    // up to 256 bytes, all stages
void dispatch(VkCommandBuffer, Pipe*, const void* pc, u32 pcSize, u32 x, u32 y = 1, u32 z = 1);
template <class T> void run(VkCommandBuffer c, Pipe* p, const T& pc, u32 x, u32 y = 1, u32 z = 1) {
  static_assert(sizeof(T) <= 256); dispatch(c, p, &pc, sizeof(T), x, y, z); }
template <class T> void runPx(VkCommandBuffer c, Pipe* p, const T& pc, int w, int h, int local = 8) {
  run(c, p, pc, (w + local - 1) / local, (h + local - 1) / local, 1); }
void barrier(VkCommandBuffer);             // everything before is visible to everything after
struct Target { const Img* img; bool clear = true; float c[4] = {0, 0, 0, 0}; int layer = 0; int mip = 0; };
void beginRender(VkCommandBuffer, const std::vector<Target>& color, const Img* depth = nullptr, int w = 0, int h = 0, u32 viewMask = 0);
void endRender(VkCommandBuffer);
void now(const std::function<void(VkCommandBuffer)>&);                     // record, submit, wait
void clear(VkCommandBuffer, const Img&, float r = 0, float g = 0, float b = 0, float a = 0);

// ---- acceleration structures
struct TriGeo { u64 vtx; u32 stride; u32 nv; u64 idx; u32 nt; bool opaque = true; };
Accel blas(const std::vector<TriGeo>&, bool compact = true);               // static, blocking
void free(Accel&);
struct DynBlas { Accel as; Buf scratch; u32 maxNv = 0, maxNt = 0; };
DynBlas dynBlas(u32 maxNv, u32 maxNt, bool opaque = true);                 // rebuilt every frame, fast build
void build(VkCommandBuffer, DynBlas&, const TriGeo&);
struct Inst { float m[12]; u32 custom = 0; u32 mask = 0xff; u64 blas = 0; bool twoSided = true; };       // m: 3x4 row major
struct Tlas { Accel as; Buf inst, scratch; u32 maxN = 0; };
Tlas tlas(u32 maxInst);
void build(VkCommandBuffer, Tlas&, const std::vector<Inst>&, int slot = 0);  // slot: frame in flight (0 or 1), instances are written there

// ---- timing
void stampReset(VkCommandBuffer, int slot);
void stamp(VkCommandBuffer, const char* name);         // time since the previous stamp is charged to name
struct Stamp { std::string name; double ms; };
std::vector<Stamp> stamps(int slot);                   // of the last finished frame in that slot

}  // namespace gpu
