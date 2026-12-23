#include "gpu.h"
#include "os.h"
#include <thread>
#include <map>
#include <filesystem>
#include <chrono>
#include <atomic>
#include <mutex>
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace gpu {
Ctx g;

#define VK(x) check((x), #x)
void (*complain)(const char*) = nullptr;
void quit(const std::string& why) { static std::mutex once; once.lock(); fprintf(stderr, "%s\n", why.c_str()); if (complain) complain(why.c_str()); os::leave(3); }
void lacking(const std::string& what) { quit(what + " REAL TIME needs a graphics card with ray tracing (made for a GeForce RTX 5080) and a driver with Vulkan 1.4 (NVIDIA: 570 or newer)."); }
void check(VkResult r, const char* what) {
  if (r >= 0) return; char d[400];
  if (r == VK_ERROR_OUT_OF_DEVICE_MEMORY) snprintf(d, sizeof d, "The graphics card's memory is full: REAL TIME needs 13 GB of it for itself. Please close other programs that use the card (games, browsers, AI tools) and start again.");
  else snprintf(d, sizeof d, "The graphics card's driver has stopped the program (error %d in %.60s). Please start it again; if that doesn't help, install a newer driver.", int(r), what);
  quit(d);
}

// With a limit: should the card or its driver ever get stuck, a recording or a check must fail and be made again, not stand still
void await(VkFence f) {
  VkResult r = vkWaitForFences(g.dev, 1, &f, VK_TRUE, 60000000000ull); check(r, "vkWaitForFences");
  if (r == VK_TIMEOUT) quit("The graphics card hasn't answered for a minute, most likely because its memory is full. Please close other programs that use the card (games, browsers, AI tools) and start again.");
}

#define FNS(X) X(vkCreateAccelerationStructureKHR) X(vkDestroyAccelerationStructureKHR) X(vkCmdBuildAccelerationStructuresKHR) \
  X(vkGetAccelerationStructureBuildSizesKHR) X(vkGetAccelerationStructureDeviceAddressKHR) \
  X(vkCmdWriteAccelerationStructuresPropertiesKHR) X(vkCmdCopyAccelerationStructureKHR)
#define X(n) static PFN_##n p##n;
FNS(X)
#undef X

static const u32 N_TEX = 4096, N_IMG = 4096, N_AS = 64, N_STAMP = 256;
static u32 nTex, nImg, nAs;
static std::vector<u32> freeTex, freeImg;
static VkQueryPool qpool;
static std::vector<const char*> stampNames[2];
static std::vector<Pipe*> pipes;
static bool adds;             // the card can add floats atomically. Only the three shaders that bake for the packed folder need that (module() leaves them out); AMD's cards before the RX 9000 and Intel's Arc A can't
// Worlds load side by side, each on a thread of its own: descriptor slots, the list of pipelines and the queue are shared, everything else isn't
static std::mutex mSlots, mPipes, mQueue;
static void openCache();
std::mutex& queueLock() { return mQueue; }

static VKAPI_ATTR VkBool32 VKAPI_CALL onMessage(VkDebugUtilsMessageSeverityFlagBitsEXT s, VkDebugUtilsMessageTypeFlagsEXT,
                                                const VkDebugUtilsMessengerCallbackDataEXT* d, void*) {
  if (s >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) fprintf(stderr, "[vk] %s\n", d->pMessage);
  return VK_FALSE;
}

static bool has(VkPhysicalDevice p, const char* s) { u32 n = 0; vkEnumerateDeviceExtensionProperties(p, nullptr, &n, nullptr); std::vector<VkExtensionProperties> v(n); vkEnumerateDeviceExtensionProperties(p, nullptr, &n, v.data()); for (auto& e : v) if (!strcmp(e.extensionName, s)) return true; return false; }
// Which of the heaps is the card's own memory: the largest that lies on the card (without resizable BAR another one of 256 MB does, too)
static u32 own(const VkPhysicalDeviceMemoryProperties& m) { u32 h = ~0u; for (u32 i = 0; i < m.memoryHeapCount; i++) if (m.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT && (h == ~0u || m.memoryHeaps[i].size > m.memoryHeaps[h].size)) h = i; return h; }
// What this machine has, the best first: a card that has all of it, better a discrete one, and of two of those the one with more memory; not Mesa's llvmpipe: Ubuntu installs it with libvulkan1, it has all of it, and the processor would draw for hours
struct Found { VkPhysicalDevice h; std::string name, lacks; u64 size, rank; }; static std::vector<Found> found; static std::vector<const char*> de;
std::vector<Card> cards() { std::vector<Card> o; for (auto& f : found) if (f.lacks.empty()) o.push_back({f.name, f.size >> 20}); return o; }
void init(const std::vector<const char*>& instExts, bool validate) {
  VkApplicationInfo ai{VK_STRUCTURE_TYPE_APPLICATION_INFO}; ai.apiVersion = VK_API_VERSION_1_4; ai.pApplicationName = "real time";
  std::vector<const char*> ie = instExts, layers;
  if (validate) { ie.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME); layers.push_back("VK_LAYER_KHRONOS_validation"); }
  VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO}; ici.pApplicationInfo = &ai;
  ici.enabledExtensionCount = ie.size(); ici.ppEnabledExtensionNames = ie.data();
  ici.enabledLayerCount = layers.size(); ici.ppEnabledLayerNames = layers.data();
  VkDebugUtilsMessengerCreateInfoEXT dm{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
  dm.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
  dm.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT;
  dm.pfnUserCallback = onMessage;
  if (validate) ici.pNext = &dm;
  if (vkCreateInstance(&ici, nullptr, &g.inst) != VK_SUCCESS) lacking("There is no driver for Vulkan here.");
  if (validate) {
    auto f = (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(g.inst, "vkCreateDebugUtilsMessengerEXT");
    VkDebugUtilsMessengerEXT m; if (f) f(g.inst, &dm, nullptr, &m);
  }
  u32 n = 0; vkEnumeratePhysicalDevices(g.inst, &n, nullptr); std::vector<VkPhysicalDevice> pd(n); vkEnumeratePhysicalDevices(g.inst, &n, pd.data());
  de = {VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME, VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME, VK_KHR_RAY_QUERY_EXTENSION_NAME,
    VK_KHR_RAY_TRACING_POSITION_FETCH_EXTENSION_NAME};
  if (!instExts.empty()) de.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
  for (auto p : pd) { VkPhysicalDeviceProperties pr; vkGetPhysicalDeviceProperties(p, &pr); if (pr.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU) continue; std::string l; const u32 v = pr.apiVersion; if (v < VK_API_VERSION_1_4) l = "Vulkan 1.4 (its driver has " + std::to_string(VK_API_VERSION_MAJOR(v)) + "." + std::to_string(VK_API_VERSION_MINOR(v)) + ")"; else for (auto e : de) if (l.empty() && !has(p, e)) l = std::string(strstr(e, "ray") || strstr(e, "acceleration") ? "ray tracing" : "something") + " (" + e + ")";
    VkPhysicalDeviceAccelerationStructurePropertiesKHR as{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR}; VkPhysicalDeviceProperties2 p2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, &as};
    if (l.empty()) { vkGetPhysicalDeviceProperties2(p, &p2); if (const u32 k = as.maxDescriptorSetUpdateAfterBindAccelerationStructures; k < N_AS) l = "room for " + std::to_string(N_AS) + " acceleration structures (it has " + std::to_string(k) + ")"; }      // Intel's Arc
    VkPhysicalDeviceMemoryProperties m; vkGetPhysicalDeviceMemoryProperties(p, &m); const u64 size = m.memoryHeaps[own(m)].size; found.push_back({p, pr.deviceName, l, size, (u64(l.empty() * 2 + (pr.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)) << 60) + size}); }
  std::stable_sort(found.begin(), found.end(), [](const Found& a, const Found& b) { return a.rank > b.rank; });
  if (found.empty()) lacking("There is no graphics card with Vulkan here."); if (const Found& f = found[0]; !f.lacks.empty()) lacking("The graphics card here, " + f.name + ", lacks " + f.lacks + ".");
}
void use(int card) {
  const std::string name = found[card].name; g.phys = found[card].h;
  g.asProps = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR};
  g.props = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, &g.asProps};
  vkGetPhysicalDeviceProperties2(g.phys, &g.props); vkGetPhysicalDeviceMemoryProperties(g.phys, &g.mem);
  g.tsPeriod = g.props.properties.limits.timestampPeriod;

  u32 nq = 0; vkGetPhysicalDeviceQueueFamilyProperties(g.phys, &nq, nullptr); std::vector<VkQueueFamilyProperties> qp(nq);
  vkGetPhysicalDeviceQueueFamilyProperties(g.phys, &nq, qp.data());
  for (u32 i = 0; i < nq; i++) if ((qp[i].queueFlags & (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT)) == (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT)) { g.qf = i; break; }
  float prio = 1; VkDeviceQueueCreateInfo qi{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO}; qi.queueFamilyIndex = g.qf; qi.queueCount = 1; qi.pQueuePriorities = &prio;

  bool uil = has(g.phys, "VK_KHR_unified_image_layouts"); if (uil) de.push_back("VK_KHR_unified_image_layouts");

  VkPhysicalDeviceShaderAtomicFloatFeaturesEXT fa{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_ATOMIC_FLOAT_FEATURES_EXT}, its = fa; VkPhysicalDeviceFeatures2 can{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &its};
  if (has(g.phys, VK_EXT_SHADER_ATOMIC_FLOAT_EXTENSION_NAME)) vkGetPhysicalDeviceFeatures2(g.phys, &can); adds = its.shaderBufferFloat32AtomicAdd && its.shaderImageFloat32AtomicAdd; if (adds) de.push_back(VK_EXT_SHADER_ATOMIC_FLOAT_EXTENSION_NAME);
  fa.shaderBufferFloat32Atomics = fa.shaderBufferFloat32AtomicAdd = fa.shaderImageFloat32Atomics = fa.shaderImageFloat32AtomicAdd = VK_TRUE;
  VkPhysicalDeviceRayTracingPositionFetchFeaturesKHR fp{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_POSITION_FETCH_FEATURES_KHR, adds ? &fa : nullptr}; fp.rayTracingPositionFetch = VK_TRUE;
  VkPhysicalDeviceRayQueryFeaturesKHR fr{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR, &fp}; fr.rayQuery = VK_TRUE;
  VkPhysicalDeviceAccelerationStructureFeaturesKHR fs{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR, &fr};
  fs.accelerationStructure = VK_TRUE; fs.descriptorBindingAccelerationStructureUpdateAfterBind = VK_TRUE;
  VkPhysicalDeviceUnifiedImageLayoutsFeaturesKHR ful{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_UNIFIED_IMAGE_LAYOUTS_FEATURES_KHR, &fs}; ful.unifiedImageLayouts = VK_TRUE;
  void* chain = uil ? (void*)&ful : (void*)&fs;
  VkPhysicalDeviceVulkan14Features f14{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES, chain}; f14.maintenance5 = VK_TRUE; f14.maintenance6 = VK_TRUE;
  VkPhysicalDeviceVulkan13Features f13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, &f14};
  f13.synchronization2 = f13.dynamicRendering = f13.maintenance4 = f13.shaderDemoteToHelperInvocation = VK_TRUE;
  VkPhysicalDeviceVulkan12Features f12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, &f13};
  f12.bufferDeviceAddress = f12.descriptorIndexing = f12.runtimeDescriptorArray = f12.descriptorBindingPartiallyBound = f12.scalarBlockLayout = VK_TRUE;
  f12.shaderSampledImageArrayNonUniformIndexing = f12.shaderStorageImageArrayNonUniformIndexing = f12.shaderStorageBufferArrayNonUniformIndexing = VK_TRUE;
  f12.descriptorBindingSampledImageUpdateAfterBind = f12.descriptorBindingStorageImageUpdateAfterBind = f12.descriptorBindingUpdateUnusedWhilePending = VK_TRUE;
  f12.shaderFloat16 = f12.shaderInt8 = f12.storageBuffer8BitAccess = f12.hostQueryReset = f12.timelineSemaphore = f12.shaderOutputLayer = VK_TRUE;
  f12.shaderBufferInt64Atomics = f12.samplerFilterMinmax = VK_TRUE;
  VkPhysicalDeviceVulkan11Features f11{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES, &f12};
  f11.storageBuffer16BitAccess = f11.multiview = f11.shaderDrawParameters = VK_TRUE;
  VkPhysicalDeviceFeatures2 f2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &f11};
  auto& f = f2.features; f.shaderInt64 = f.shaderInt16 = f.samplerAnisotropy = f.shaderStorageImageReadWithoutFormat = f.shaderStorageImageWriteWithoutFormat = VK_TRUE;
  f.multiDrawIndirect = f.independentBlend = f.fragmentStoresAndAtomics = f.vertexPipelineStoresAndAtomics = f.fillModeNonSolid = f.wideLines = f.largePoints = VK_TRUE;
  f.shaderImageGatherExtended = f.textureCompressionBC = f.imageCubeArray = f.geometryShader = f.sampleRateShading = f.depthClamp = f.shaderClipDistance = VK_TRUE;
  VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &f2}; dci.queueCreateInfoCount = 1; dci.pQueueCreateInfos = &qi;
  dci.enabledExtensionCount = de.size(); dci.ppEnabledExtensionNames = de.data();
  VkResult r = vkCreateDevice(g.phys, &dci, nullptr, &g.dev); if (r == VK_ERROR_FEATURE_NOT_PRESENT) lacking("The graphics card here, " + name + ", or its driver lacks a feature.");
  check(r == VK_ERROR_INITIALIZATION_FAILED ? VK_ERROR_OUT_OF_DEVICE_MEMORY : r, "vkCreateDevice");      // NVIDIA says so when the memory is full to the last
  vkGetDeviceQueue(g.dev, g.qf, 0, &g.q);
#define X(n) p##n = (PFN_##n)vkGetDeviceProcAddr(g.dev, #n);
  FNS(X)
#undef X
  VkCommandPoolCreateInfo cpi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO}; cpi.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT; cpi.queueFamilyIndex = g.qf;
  VK(vkCreateCommandPool(g.dev, &cpi, nullptr, &g.cpool));

  // samplers; the order is repeated in shaders/common/bindless.glsl
  std::vector<VkSampler> smp;
  auto sampler = [&](VkFilter fl, VkSamplerAddressMode u, VkSamplerAddressMode v, float aniso, bool cmp) {
    VkSamplerCreateInfo s{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO}; s.magFilter = s.minFilter = fl;
    s.mipmapMode = fl == VK_FILTER_LINEAR ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
    s.addressModeU = u; s.addressModeV = v; s.addressModeW = v; s.maxLod = VK_LOD_CLAMP_NONE; s.anisotropyEnable = aniso > 1; s.maxAnisotropy = aniso;
    s.compareEnable = cmp; s.compareOp = VK_COMPARE_OP_LESS_OR_EQUAL; s.borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
    VkSampler h; VK(vkCreateSampler(g.dev, &s, nullptr, &h)); smp.push_back(h); };
  const auto R = VK_SAMPLER_ADDRESS_MODE_REPEAT, C = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, B = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
  sampler(VK_FILTER_LINEAR, R, R, 1, false); sampler(VK_FILTER_LINEAR, C, C, 1, false); sampler(VK_FILTER_NEAREST, C, C, 1, false);
  sampler(VK_FILTER_LINEAR, R, R, 16, false); sampler(VK_FILTER_LINEAR, C, C, 1, true); sampler(VK_FILTER_LINEAR, R, C, 16, false);
  sampler(VK_FILTER_LINEAR, C, C, 16, false); sampler(VK_FILTER_NEAREST, R, R, 1, false); sampler(VK_FILTER_LINEAR, B, B, 1, false);

  VkDescriptorSetLayoutBinding b[4] = {{0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, N_TEX, VK_SHADER_STAGE_ALL}, {1, VK_DESCRIPTOR_TYPE_SAMPLER, (u32)smp.size(), VK_SHADER_STAGE_ALL, smp.data()},
    {2, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, N_IMG, VK_SHADER_STAGE_ALL}, {3, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, N_AS, VK_SHADER_STAGE_ALL}};
  const VkDescriptorBindingFlags bf = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT;
  VkDescriptorBindingFlags bfs[4] = {bf, 0, bf, bf};
  VkDescriptorSetLayoutBindingFlagsCreateInfo bfi{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO}; bfi.bindingCount = 4; bfi.pBindingFlags = bfs;
  VkDescriptorSetLayoutCreateInfo sl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, &bfi}; sl.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT; sl.bindingCount = 4; sl.pBindings = b;
  VK(vkCreateDescriptorSetLayout(g.dev, &sl, nullptr, &g.setLayout));
  VkDescriptorPoolSize ps[4] = {{VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, N_TEX}, {VK_DESCRIPTOR_TYPE_SAMPLER, (u32)smp.size()}, {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, N_IMG}, {VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, N_AS}};
  VkDescriptorPoolCreateInfo pi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO}; pi.flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT; pi.maxSets = 1; pi.poolSizeCount = 4; pi.pPoolSizes = ps;
  VK(vkCreateDescriptorPool(g.dev, &pi, nullptr, &g.dpool));
  VkDescriptorSetAllocateInfo da{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO}; da.descriptorPool = g.dpool; da.descriptorSetCount = 1; da.pSetLayouts = &g.setLayout;
  VK(vkAllocateDescriptorSets(g.dev, &da, &g.set));
  VkPushConstantRange pr{VK_SHADER_STAGE_ALL, 0, 256};
  VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO}; pl.setLayoutCount = 1; pl.pSetLayouts = &g.setLayout; pl.pushConstantRangeCount = 1; pl.pPushConstantRanges = &pr;
  VK(vkCreatePipelineLayout(g.dev, &pl, nullptr, &g.layout));
  VkQueryPoolCreateInfo qc{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO}; qc.queryType = VK_QUERY_TYPE_TIMESTAMP; qc.queryCount = N_STAMP * 2;
  VK(vkCreateQueryPool(g.dev, &qc, nullptr, &qpool)); vkResetQueryPool(g.dev, qpool, 0, N_STAMP * 2); openCache();
}
void waitIdle() { std::lock_guard<std::mutex> l(mQueue); vkDeviceWaitIdle(g.dev); }
void room(u64 mb) {
  const u32 h = own(g.mem);
  if (const u64 all = g.mem.memoryHeaps[h].size >> 20; all < mb) quit("The graphics card here, " + std::string(g.props.properties.deviceName) + ", has " + std::to_string((all + 512) >> 10) + " GB of memory. At this size of the picture REAL TIME needs " + std::to_string((mb + 2047) >> 10) + ".");
#ifdef _WIN32      // Linux says no when the memory is full. Windows gives more than there is and moves it in and out while the film plays, which then stands more than it runs: so ask before.
  // The budget is what Windows would leave to this program right now, and it grows a little for the one in front: a tenth less is no reason to say no
  VkPhysicalDeviceMemoryBudgetPropertiesEXT b{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT}; VkPhysicalDeviceMemoryProperties2 m{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2, &b}; if (!has(g.phys, VK_EXT_MEMORY_BUDGET_EXTENSION_NAME)) return;
  vkGetPhysicalDeviceMemoryProperties2(g.phys, &m); if (b.heapBudget[h] >> 20 < mb * 9 / 10) check(VK_ERROR_OUT_OF_DEVICE_MEMORY, "");
#endif
}

// ------------------------------------------------------------------ memory
static u32 memType(u32 bits, VkMemoryPropertyFlags want, VkMemoryPropertyFlags without = 0) {
  for (u32 i = 0; i < g.mem.memoryTypeCount; i++) if ((bits >> i & 1) && (g.mem.memoryTypes[i].propertyFlags & (want | without)) == want) return i;
  return ~0u;
}
static VkDeviceMemory alloc(VkMemoryRequirements r, u32 type, bool addr, u32 other = ~0u) {      // other: where else it may lie
  VkMemoryAllocateFlagsInfo fi{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO}; fi.flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT;
  VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, addr ? &fi : nullptr}; ai.allocationSize = r.size; ai.memoryTypeIndex = type;
  VkDeviceMemory m; VkResult e = vkAllocateMemory(g.dev, &ai, nullptr, &m); if (e == VK_ERROR_OUT_OF_DEVICE_MEMORY && other != ~0u) { ai.memoryTypeIndex = other; e = vkAllocateMemory(g.dev, &ai, nullptr, &m); } check(e, "vkAllocateMemory"); if (g.playing) fprintf(stderr, "late: %.1f MB of memory\n", r.size / 1e6); return m;
}
Buf buffer(u64 size, Mem mem, const void* init) {
  Buf b; b.size = std::max<u64>(size, 16);
  VkBufferCreateInfo ci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; ci.size = b.size;
  ci.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT |
             VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR | VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR;
  VK(vkCreateBuffer(g.dev, &ci, nullptr, &b.h));
  VkMemoryRequirements r; vkGetBufferMemoryRequirements(g.dev, b.h, &r); r.alignment = std::max<u64>(r.alignment, 256);
  const auto HV = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
  u32 t = ~0u;
  if (mem == GPU) t = memType(r.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
  if (mem == UPLOAD) t = memType(r.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | HV);
  if (mem == READBACK) t = memType(r.memoryTypeBits, HV | VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
  if (t == ~0u) t = memType(r.memoryTypeBits, HV);
  // Without resizable BAR (older computers) the processor can write to 256 MB of the card only: what doesn't fit in there lies in the computer's memory, and the card fetches it
  b.m = alloc(r, t, true, mem == UPLOAD ? memType(r.memoryTypeBits, HV, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) : ~0u); VK(vkBindBufferMemory(g.dev, b.h, b.m, 0));
  if (mem != GPU) VK(vkMapMemory(g.dev, b.m, 0, VK_WHOLE_SIZE, 0, &b.p));
  VkBufferDeviceAddressInfo ba{VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO}; ba.buffer = b.h; b.a = vkGetBufferDeviceAddress(g.dev, &ba);
  if (init && size) write(b, init, size);
  return b;
}
void free(Buf& b) { if (!b.h) return; vkDestroyBuffer(g.dev, b.h, nullptr); vkFreeMemory(g.dev, b.m, nullptr); b = Buf{}; }

// What goes to the card and back passes through 64 MB per thread: a loading thread's go when it ends, the main thread's when all is loaded
struct Pass { Buf b; ~Pass() { free(b); } }; static thread_local Pass there, back;
static Buf staging() { if (!there.b.h) there.b = buffer(64ull << 20, UPLOAD); return there.b; }
static Buf reading() { if (!back.b.h) back.b = buffer(64ull << 20, READBACK); return back.b; }
void loaded() { free(there.b); free(back.b); g.playing = true; }
void write(const Buf& b, const void* data, u64 size, u64 off) {
  if (b.p) { memcpy((char*)b.p + off, data, size); return; }
  Buf s = staging();
  for (u64 o = 0; o < size;) { u64 n = std::min(size - o, s.size); memcpy(s.p, (const char*)data + o, n);
    now([&](VkCommandBuffer c) { VkBufferCopy r{0, off + o, n}; vkCmdCopyBuffer(c, s.h, b.h, 1, &r); }); o += n; }
}
void read(const Buf& b, void* data, u64 size, u64 off) {
  Buf s = reading();
  for (u64 o = 0; o < size;) { u64 n = std::min(size - o, s.size);
    now([&](VkCommandBuffer c) { VkBufferCopy r{off + o, 0, n}; vkCmdCopyBuffer(c, b.h, s.h, 1, &r); }); memcpy((char*)data + o, s.p, n); o += n; }
}

int mipCount(int w, int h) { int n = 1; while ((w | h) >> n) n++; return n; }
int texelBytes(VkFormat f) {
  switch (f) {
    case VK_FORMAT_R8_UNORM: return 1;
    case VK_FORMAT_R8G8_UNORM: case VK_FORMAT_R16_UNORM: case VK_FORMAT_R16_SFLOAT: return 2;
    case VK_FORMAT_R8G8B8A8_UNORM: case VK_FORMAT_R8G8B8A8_SRGB: case VK_FORMAT_B8G8R8A8_UNORM: case VK_FORMAT_R32_SFLOAT: case VK_FORMAT_R32_UINT: case VK_FORMAT_R16G16_SFLOAT:
    case VK_FORMAT_R16G16_UNORM: case VK_FORMAT_B10G11R11_UFLOAT_PACK32: case VK_FORMAT_E5B9G9R9_UFLOAT_PACK32: case VK_FORMAT_A2B10G10R10_UNORM_PACK32: case VK_FORMAT_D32_SFLOAT: return 4;
    case VK_FORMAT_R16G16B16A16_SFLOAT: case VK_FORMAT_R16G16B16A16_UNORM: case VK_FORMAT_R32G32_SFLOAT: case VK_FORMAT_R32G32_UINT: return 8;
    case VK_FORMAT_R32G32B32A32_SFLOAT: case VK_FORMAT_R32G32B32A32_UINT: return 16;
    case VK_FORMAT_BC1_RGB_UNORM_BLOCK: case VK_FORMAT_BC1_RGB_SRGB_BLOCK: case VK_FORMAT_BC4_UNORM_BLOCK: return -8;      // per 4x4 block
    case VK_FORMAT_BC3_UNORM_BLOCK: case VK_FORMAT_BC5_UNORM_BLOCK: case VK_FORMAT_BC7_UNORM_BLOCK: case VK_FORMAT_BC7_SRGB_BLOCK: case VK_FORMAT_BC6H_UFLOAT_BLOCK: return -16;
    default: fprintf(stderr, "texelBytes: format %d\n", f); abort();
  }
}
static void put(int binding, int idx, VkDescriptorType type, VkImageView v) {
  VkDescriptorImageInfo ii{0, v, VK_IMAGE_LAYOUT_GENERAL}; VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
  w.dstSet = g.set; w.dstBinding = binding; w.dstArrayElement = idx; w.descriptorCount = 1; w.descriptorType = type; w.pImageInfo = &ii; vkUpdateDescriptorSets(g.dev, 1, &w, 0, nullptr);
}
static VkImageAspectFlags aspect(VkFormat f) { return f == VK_FORMAT_D32_SFLOAT ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT; }
Img image(const ImgDesc& d) {
  Img im; im.f = d.f; im.w = d.w; im.hgt = d.h; im.d = d.d; im.layers = d.layers; im.mips = d.mips;
  VkFormatProperties fp; vkGetPhysicalDeviceFormatProperties(g.phys, d.f, &fp);
  bool sto = fp.optimalTilingFeatures & VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT, dep = d.f == VK_FORMAT_D32_SFLOAT;
  VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO}; ci.imageType = d.d > 1 ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D; ci.format = d.f;
  ci.extent = {(u32)d.w, (u32)d.h, (u32)d.d}; ci.mipLevels = d.mips; ci.arrayLayers = d.layers; ci.samples = VK_SAMPLE_COUNT_1_BIT; ci.tiling = VK_IMAGE_TILING_OPTIMAL;
  ci.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
  if (sto) ci.usage |= VK_IMAGE_USAGE_STORAGE_BIT;
  if (dep) ci.usage |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT; else if (d.target) ci.usage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
  if (d.cube) ci.flags |= VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
  VK(vkCreateImage(g.dev, &ci, nullptr, &im.h));
  VkMemoryRequirements r; vkGetImageMemoryRequirements(g.dev, im.h, &r);
  im.m = alloc(r, memType(r.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT), false); VK(vkBindImageMemory(g.dev, im.h, im.m, 0));
  VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; vi.image = im.h; vi.format = d.f; vi.subresourceRange = {aspect(d.f), 0, (u32)d.mips, 0, (u32)d.layers};
  vi.viewType = d.d > 1 ? VK_IMAGE_VIEW_TYPE_3D : d.cube ? (d.layers > 6 ? VK_IMAGE_VIEW_TYPE_CUBE_ARRAY : VK_IMAGE_VIEW_TYPE_CUBE) : d.layers > 1 ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D;
  VK(vkCreateImageView(g.dev, &vi, nullptr, &im.v));
  auto slot = [](std::vector<u32>& fr, u32& n, u32 max) { if (!fr.empty()) { u32 i = fr.back(); fr.pop_back(); return (int)i; } if (n >= max) { fprintf(stderr, "out of descriptors\n"); abort(); } return (int)n++; };
  { std::lock_guard<std::mutex> l(mSlots); im.s = slot(freeTex, nTex, N_TEX); put(0, im.s, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, im.v); }
  for (int m = 0; m < d.mips; m++) {                    // per-mip views: storage and attachments
    if (!sto && !d.target && !dep) break;
    vi.subresourceRange = {aspect(d.f), (u32)m, 1, 0, (u32)d.layers}; vi.viewType = d.d > 1 ? VK_IMAGE_VIEW_TYPE_3D : d.layers > 1 ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D;
    VkImageView v; VK(vkCreateImageView(g.dev, &vi, nullptr, &v)); im.uv.push_back(v);
    if (sto) { std::lock_guard<std::mutex> l(mSlots); int i = slot(freeImg, nImg, N_IMG); im.u.push_back(i); put(2, i, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, v); }
  }
  now([&](VkCommandBuffer c) {
    VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2}; b.srcStageMask = b.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT; b.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
    b.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED; b.newLayout = VK_IMAGE_LAYOUT_GENERAL; b.image = im.h; b.subresourceRange = {aspect(d.f), 0, (u32)d.mips, 0, (u32)d.layers};
    VkDependencyInfo di{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; di.imageMemoryBarrierCount = 1; di.pImageMemoryBarriers = &b; vkCmdPipelineBarrier2(c, &di);
  });
  return im;
}
Img image2(int w, int h, VkFormat f, int mips, bool target) { ImgDesc d; d.w = w; d.h = h; d.f = f; d.mips = mips; d.target = target; return image(d); }
void free(Img& i) {
  if (!i.h) return; { std::lock_guard<std::mutex> l(mSlots); freeTex.push_back(i.s); for (int k : i.u) freeImg.push_back(k); }
  for (auto v : i.uv) vkDestroyImageView(g.dev, v, nullptr); vkDestroyImageView(g.dev, i.v, nullptr); vkDestroyImage(g.dev, i.h, nullptr); vkFreeMemory(g.dev, i.m, nullptr); i = Img{};
}
static void imgCopy(const Img& im, void* rd, const void* wr, u64 bytes, int layer, int mip) {
  int w = std::max(1, im.w >> mip), h = std::max(1, im.hgt >> mip), dd = std::max(1, im.d >> mip), tb = texelBytes(im.f), bh = 1; u64 row;
  if (tb < 0) { row = (u64)((w + 3) / 4) * -tb; bh = 4; } else row = (u64)w * tb;
  Buf s = rd ? reading() : staging(); int rows = (h + bh - 1) / bh, per = (int)std::min<u64>(rows, s.size / row);
  if (bytes != row * rows * dd) { fprintf(stderr, "image copy: %llu bytes given, %llu needed\n", (unsigned long long)bytes, (unsigned long long)(row * rows * dd)); abort(); }
  if (dd > 1 && row * rows <= s.size) {                  // a volume: as many whole slices at a time as fit
    int most = (int)(s.size / (row * rows)); for (int z = 0; z < dd; z += most) { int n = std::min(most, dd - z); u64 off = (u64)z * rows * row, len = (u64)n * rows * row;
      VkBufferImageCopy r{}; r.imageSubresource = {aspect(im.f), (u32)mip, (u32)layer, 1}; r.imageOffset = {0, 0, z}; r.imageExtent = {(u32)w, (u32)h, (u32)n}; if (!rd) memcpy(s.p, (const char*)wr + off, len);
      now([&](VkCommandBuffer c) { if (rd) vkCmdCopyImageToBuffer(c, im.h, VK_IMAGE_LAYOUT_GENERAL, s.h, 1, &r); else vkCmdCopyBufferToImage(c, s.h, im.h, VK_IMAGE_LAYOUT_GENERAL, 1, &r); }); if (rd) memcpy((char*)rd + off, s.p, len); }
    return; }
  for (int z = 0; z < dd; z++) for (int y = 0; y < rows; y += per) {
    int n = std::min(per, rows - y); u64 off = (u64)z * rows * row + y * row;
    VkBufferImageCopy r{}; r.imageSubresource = {aspect(im.f), (u32)mip, (u32)layer, 1}; r.imageOffset = {0, y * bh, z}; r.imageExtent = {(u32)w, (u32)std::min(n * bh, h - y * bh), 1};
    if (!rd) memcpy(s.p, (const char*)wr + off, n * row);
    now([&](VkCommandBuffer c) { if (rd) vkCmdCopyImageToBuffer(c, im.h, VK_IMAGE_LAYOUT_GENERAL, s.h, 1, &r); else vkCmdCopyBufferToImage(c, s.h, im.h, VK_IMAGE_LAYOUT_GENERAL, 1, &r); });
    if (rd) memcpy((char*)rd + off, s.p, n * row);
  }
}
void write(const Img& i, const void* d, u64 n, int layer, int mip) { imgCopy(i, nullptr, d, n, layer, mip); }
void read(const Img& i, void* d, u64 n, int layer, int mip) { imgCopy(i, d, nullptr, n, layer, mip); }
void genMips(VkCommandBuffer c, const Img& im) {
  for (int m = 1; m < im.mips; m++) {
    VkImageBlit b{}; b.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, (u32)m - 1, 0, (u32)im.layers}; b.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, (u32)m, 0, (u32)im.layers};
    b.srcOffsets[1] = {std::max(1, im.w >> (m - 1)), std::max(1, im.hgt >> (m - 1)), std::max(1, im.d >> (m - 1))}; b.dstOffsets[1] = {std::max(1, im.w >> m), std::max(1, im.hgt >> m), std::max(1, im.d >> m)};
    barrier(c); vkCmdBlitImage(c, im.h, VK_IMAGE_LAYOUT_GENERAL, im.h, VK_IMAGE_LAYOUT_GENERAL, 1, &b, VK_FILTER_LINEAR);
  }
  barrier(c);
}
void genMips(const Img& im) { now([&](VkCommandBuffer c) { genMips(c, im); }); }

// ------------------------------------------------------------------ pipelines
static std::string spv(const std::string& name) { return g.root + "/build/spv/" + name + ".spv"; }
static long long mtime(const std::string& p) { std::error_code e; const auto t = std::filesystem::last_write_time(p, e); return e ? 0 : std::chrono::file_clock::to_sys(t).time_since_epoch().count(); }
static VkShaderModule module(const std::string& name) {
  FILE* f = fopen(spv(name).c_str(), "rb"); if (!f) { fprintf(stderr, "shader missing: %s\n", spv(name).c_str()); return 0; }
  fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f); std::vector<u32> d((n + 3) / 4); if (fread(d.data(), 1, n, f) != (size_t)n) n = 0; fclose(f);
  if (!adds) for (size_t i = 5; i + 1 < d.size() && (d[i] & 0xffff) == 17; i += 2) if (d[i + 1] == 6033) return 0;      // a shader's code begins with a list (17) of what it needs of the card, 6033: to add floats atomically
  VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO}; ci.codeSize = n; ci.pCode = d.data(); VkShaderModule m = 0;
  if (n < 20 || vkCreateShaderModule(g.dev, &ci, nullptr, &m) != VK_SUCCESS) return 0; return m;
}
static long long stampOf(Pipe* p) { return p->vs.empty() ? mtime(spv(p->name)) : std::max(mtime(spv(p->vs)), p->fs.empty() ? 0 : mtime(spv(p->fs))); }
static Pipe* add(Pipe* p) { p->p = p->make(); if (!p->p) quit("The shader " + p->name + " can't be used: its file in build/spv is missing, or the graphics card's driver is too old for it."); p->stamp = stampOf(p); std::lock_guard<std::mutex> l(mPipes); pipes.push_back(p); return p; }
static std::map<std::string, VkPipeline> ready; static VkPipelineCache compiled;
static std::string kept() {      // the driver's compiled code has a mark of its own, which depends on the driver, the card and, with NVIDIA, on whether DISPLAY is set: a file for each
  VkPhysicalDeviceProperties p; vkGetPhysicalDeviceProperties(g.phys, &p); std::string s = g.root + "/build/pipelines_"; char h[3]; for (int i = 8; i < 16; i++) { snprintf(h, 3, "%02x", p.pipelineCacheUUID[i]); s += h; } return s + ".bin";
}
static void openCache() {
  std::vector<u8> d; if (FILE* f = fopen(kept().c_str(), "rb")) { fseek(f, 0, SEEK_END); d.resize(ftell(f)); rewind(f); d.resize(fread(d.data(), 1, d.size(), f)); fclose(f); }
  VkPipelineCacheCreateInfo ci{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO}; ci.initialDataSize = d.size(); ci.pInitialData = d.data(); if (vkCreatePipelineCache(g.dev, &ci, nullptr, &compiled) != VK_SUCCESS) { ci.initialDataSize = 0; VK(vkCreatePipelineCache(g.dev, &ci, nullptr, &compiled)); }
}
void keepPipelines() { size_t n = 0; vkGetPipelineCacheData(g.dev, compiled, &n, nullptr); std::vector<u8> d(n); vkGetPipelineCacheData(g.dev, compiled, &n, d.data()); if (FILE* f = fopen(kept().c_str(), "wb")) { fwrite(d.data(), 1, n, f); fclose(f); } }
// UNIT in bindless.glsl
static const VkSpecializationInfo* unit() { static const float v = std::max(1.f, g.h / 1080.f); static const VkSpecializationMapEntry at{0, 0, 4}; static const VkSpecializationInfo is{1, &at, 4, &v}; return &is; }
static VkPipeline makeComp(const std::string& name) {
  if (g.playing) fprintf(stderr, "late: pipeline %s\n", name.c_str());
  VkShaderModule m = module(name); if (!m) return 0;
  VkComputePipelineCreateInfo ci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO}; ci.layout = g.layout; ci.stage = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_COMPUTE_BIT, m, "main", unit()};
  VkPipeline r = 0; if (vkCreateComputePipelines(g.dev, compiled, 1, &ci, nullptr, &r) != VK_SUCCESS) r = 0; vkDestroyShaderModule(g.dev, m, nullptr); return r;
}
void prebuild(const std::function<void(float)>& progress) {
  std::vector<std::string> v; std::string d = g.root + "/build/spv/"; for (auto& e : std::filesystem::recursive_directory_iterator(d)) { std::string s = e.path().generic_string(); if (s.size() > 9 && s.substr(s.size() - 9) == ".comp.spv") v.push_back(s.substr(d.size(), s.size() - d.size() - 4)); }
  std::vector<VkPipeline> r(v.size()); std::atomic<size_t> next{0}, done{0}; std::vector<std::thread> th; for (int i = 0; i < 8; i++) th.emplace_back([&] { for (size_t k; (k = next++) < v.size(); done++) r[k] = makeComp(v[k]); });
  while (done < v.size()) { progress(float(done) / v.size()); std::this_thread::sleep_for(std::chrono::milliseconds(8)); } for (auto& t : th) t.join(); for (size_t i = 0; i < v.size(); i++) if (r[i]) ready[v[i]] = r[i];
}
Pipe* comp(const char* name) {
  { std::lock_guard<std::mutex> l(mPipes); for (Pipe* p : pipes) if (p->name == name) return p; }      // two threads that ask for the same new one at once get one each, which does no harm
  Pipe* p = new Pipe; p->name = name; p->bp = VK_PIPELINE_BIND_POINT_COMPUTE;
  p->make = [p]() -> VkPipeline { { std::lock_guard<std::mutex> l(mPipes); auto it = ready.find(p->name); if (it != ready.end()) { VkPipeline r = it->second; ready.erase(it); return r; } } return makeComp(p->name); };
  return add(p);
}
Pipe* gfx(const GfxDesc& d0) {
  Pipe* p = new Pipe; p->name = std::string(d0.vs) + "+" + (d0.fs ? d0.fs : ""); p->vs = d0.vs; p->fs = d0.fs ? d0.fs : ""; p->bp = VK_PIPELINE_BIND_POINT_GRAPHICS; GfxDesc d = d0;
  p->make = [p, d]() -> VkPipeline {
    if (g.playing) fprintf(stderr, "late: pipeline %s\n", p->name.c_str());
    VkShaderModule mv = module(p->vs), mf = p->fs.empty() ? 0 : module(p->fs); if (!mv || (!mf && !p->fs.empty())) return 0;
    VkPipelineShaderStageCreateInfo st[2] = {{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, mv, "main", unit()}, {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, mf, "main", unit()}};
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO}; ia.topology = d.topo;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO}; vp.viewportCount = vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO}; rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = d.cull ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE; rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE; rs.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO}; ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO}; ds.depthTestEnable = d.depth != VK_FORMAT_UNDEFINED; ds.depthWriteEnable = d.depthWrite; ds.depthCompareOp = VK_COMPARE_OP_GREATER_OR_EQUAL;
    VkPipelineColorBlendAttachmentState ba{}; ba.colorWriteMask = 15; ba.blendEnable = d.blend != 0; ba.srcColorBlendFactor = ba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    ba.dstColorBlendFactor = ba.dstAlphaBlendFactor = d.blend == 2 ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_ONE; ba.colorBlendOp = ba.alphaBlendOp = d.blend == 3 ? VK_BLEND_OP_MAX : VK_BLEND_OP_ADD;
    std::vector<VkPipelineColorBlendAttachmentState> bas(d.color.size(), ba);
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO}; cb.attachmentCount = bas.size(); cb.pAttachments = bas.data();
    VkDynamicState dy[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR}; VkPipelineDynamicStateCreateInfo dn{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO}; dn.dynamicStateCount = 2; dn.pDynamicStates = dy;
    VkPipelineRenderingCreateInfo ri{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO}; ri.viewMask = d.viewMask; ri.colorAttachmentCount = d.color.size(); ri.pColorAttachmentFormats = d.color.data(); ri.depthAttachmentFormat = d.depth;
    VkGraphicsPipelineCreateInfo ci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &ri}; ci.stageCount = mf ? 2 : 1; ci.pStages = st; ci.pVertexInputState = &vi; ci.pInputAssemblyState = &ia; ci.pViewportState = &vp;
    ci.pRasterizationState = &rs; ci.pMultisampleState = &ms; ci.pDepthStencilState = &ds; ci.pColorBlendState = &cb; ci.pDynamicState = &dn; ci.layout = g.layout;
    VkPipeline r = 0; if (vkCreateGraphicsPipelines(g.dev, compiled, 1, &ci, nullptr, &r) != VK_SUCCESS) r = 0; vkDestroyShaderModule(g.dev, mv, nullptr); if (mf) vkDestroyShaderModule(g.dev, mf, nullptr); return r; };
  return add(p);
}
bool reload() {
  bool any = false;
  for (Pipe* p : pipes) { long long s = stampOf(p); if (!s || s == p->stamp) continue; VkPipeline n = p->make(); p->stamp = s; if (!n) continue;
    if (!any) waitIdle(); vkDestroyPipeline(g.dev, p->p, nullptr); p->p = n; any = true; fprintf(stderr, "reloaded %s\n", p->name.c_str()); }
  return any;
}

// ------------------------------------------------------------------ commands
void bind(VkCommandBuffer c, Pipe* p) { vkCmdBindPipeline(c, p->bp, p->p); vkCmdBindDescriptorSets(c, p->bp, g.layout, 0, 1, &g.set, 0, nullptr); }
void push(VkCommandBuffer c, const void* d, u32 n) { vkCmdPushConstants(c, g.layout, VK_SHADER_STAGE_ALL, 0, (n + 3) & ~3u, d); }
void dispatch(VkCommandBuffer c, Pipe* p, const void* pc, u32 n, u32 x, u32 y, u32 z) { bind(c, p); if (n) push(c, pc, n); vkCmdDispatch(c, x, y, z); }
void barrier(VkCommandBuffer c) {
  VkMemoryBarrier2 b{VK_STRUCTURE_TYPE_MEMORY_BARRIER_2}; b.srcStageMask = b.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT; b.srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT; b.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
  VkDependencyInfo di{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; di.memoryBarrierCount = 1; di.pMemoryBarriers = &b; vkCmdPipelineBarrier2(c, &di);
}
void beginRender(VkCommandBuffer c, const std::vector<Target>& col, const Img* depth, int w, int h, u32 viewMask) {
  std::vector<VkRenderingAttachmentInfo> ca; static std::vector<VkImageView> tmp;
  for (auto& t : col) { VkRenderingAttachmentInfo a{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO}; a.imageView = t.img->uv[t.mip]; a.imageLayout = VK_IMAGE_LAYOUT_GENERAL; a.loadOp = t.clear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD; a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    memcpy(a.clearValue.color.float32, t.c, 16); ca.push_back(a); if (!w) { w = std::max(1, t.img->w >> t.mip); h = std::max(1, t.img->hgt >> t.mip); } }
  VkRenderingAttachmentInfo da{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO}; if (depth) { da.imageView = depth->uv[0]; da.imageLayout = VK_IMAGE_LAYOUT_GENERAL; da.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; da.storeOp = VK_ATTACHMENT_STORE_OP_STORE; if (!w) { w = depth->w; h = depth->hgt; } }
  VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO}; ri.renderArea.extent = {(u32)w, (u32)h}; ri.layerCount = viewMask ? 0 : 1; ri.viewMask = viewMask; ri.colorAttachmentCount = ca.size(); ri.pColorAttachments = ca.data(); ri.pDepthAttachment = depth ? &da : nullptr;
  // a layered target without multiview renders to every layer the vertex shader picks with gl_Layer
  if (!viewMask && !col.empty()) ri.layerCount = std::max(1, col[0].img->layers);
  vkCmdBeginRendering(c, &ri); VkViewport v{0, 0, (float)w, (float)h, 0, 1}; VkRect2D s{{0, 0}, {(u32)w, (u32)h}}; vkCmdSetViewport(c, 0, 1, &v); vkCmdSetScissor(c, 0, 1, &s);
}
void endRender(VkCommandBuffer c) { vkCmdEndRendering(c); }
void now(const std::function<void(VkCommandBuffer)>& f) {
  static thread_local VkCommandPool pool = 0; static thread_local VkCommandBuffer cb = 0; static thread_local VkFence fe = 0;
  if (!cb) { VkCommandPoolCreateInfo pi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, g.qf}; VK(vkCreateCommandPool(g.dev, &pi, nullptr, &pool)); VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, pool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1}; VK(vkAllocateCommandBuffers(g.dev, &ai, &cb)); VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO}; VK(vkCreateFence(g.dev, &fi, nullptr, &fe)); }
  VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}; bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT; VK(vkBeginCommandBuffer(cb, &bi)); barrier(cb); f(cb); barrier(cb); VK(vkEndCommandBuffer(cb));
  VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO}; si.commandBufferCount = 1; si.pCommandBuffers = &cb; VkResult r; { std::lock_guard<std::mutex> l(mQueue); r = vkQueueSubmit(g.q, 1, &si, fe); } check(r, "vkQueueSubmit"); await(fe); vkResetFences(g.dev, 1, &fe);
}
void clear(VkCommandBuffer c, const Img& i, float r, float gg, float b, float a) { VkClearColorValue v{{r, gg, b, a}}; VkImageSubresourceRange sr{VK_IMAGE_ASPECT_COLOR_BIT, 0, (u32)i.mips, 0, (u32)i.layers}; vkCmdClearColorImage(c, i.h, VK_IMAGE_LAYOUT_GENERAL, &v, 1, &sr); }

// ------------------------------------------------------------------ acceleration structures
static VkAccelerationStructureGeometryKHR geoOf(const TriGeo& t) {
  VkAccelerationStructureGeometryKHR ge{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR}; ge.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR; ge.flags = t.opaque ? VK_GEOMETRY_OPAQUE_BIT_KHR : 0;
  auto& r = ge.geometry.triangles; r.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR; r.vertexFormat = VK_FORMAT_R32G32B32_SFLOAT; r.vertexData.deviceAddress = t.vtx; r.vertexStride = t.stride; r.maxVertex = t.nv ? t.nv - 1 : 0; r.indexType = VK_INDEX_TYPE_UINT32; r.indexData.deviceAddress = t.idx;
  return ge;
}
static Accel mkAccel(u64 size, VkAccelerationStructureTypeKHR type) {
  Accel a; a.buf = buffer(size); VkAccelerationStructureCreateInfoKHR ci{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR}; ci.buffer = a.buf.h; ci.size = size; ci.type = type; VK(pvkCreateAccelerationStructureKHR(g.dev, &ci, nullptr, &a.h));
  VkAccelerationStructureDeviceAddressInfoKHR ai{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR}; ai.accelerationStructure = a.h; a.a = pvkGetAccelerationStructureDeviceAddressKHR(g.dev, &ai); return a;
}
void free(Accel& a) { if (!a.h) return; pvkDestroyAccelerationStructureKHR(g.dev, a.h, nullptr); free(a.buf); a = Accel{}; }
static u64 alignUp(u64 v, u64 a) { return (v + a - 1) / a * a; }
static Accel bottom(const std::vector<VkAccelerationStructureGeometryKHR>& ge, const std::vector<u32>& cnt, bool compact) {
  std::vector<VkAccelerationStructureBuildRangeInfoKHR> rg; for (u32 n : cnt) rg.push_back({n, 0, 0, 0});
  VkAccelerationStructureBuildGeometryInfoKHR bi{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR}; bi.type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
  bi.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR | VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_DATA_ACCESS_BIT_KHR | (compact ? VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_COMPACTION_BIT_KHR : 0); bi.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR; bi.geometryCount = ge.size(); bi.pGeometries = ge.data();
  VkAccelerationStructureBuildSizesInfoKHR sz{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR}; pvkGetAccelerationStructureBuildSizesKHR(g.dev, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &bi, cnt.data(), &sz);
  Accel a = mkAccel(sz.accelerationStructureSize, VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR); u64 al = g.asProps.minAccelerationStructureScratchOffsetAlignment; Buf sc = buffer(sz.buildScratchSize + al);
  bi.dstAccelerationStructure = a.h; bi.scratchData.deviceAddress = alignUp(sc.a, al); const VkAccelerationStructureBuildRangeInfoKHR* pr = rg.data();
  VkQueryPool qp = 0; if (compact) { VkQueryPoolCreateInfo qc{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO}; qc.queryType = VK_QUERY_TYPE_ACCELERATION_STRUCTURE_COMPACTED_SIZE_KHR; qc.queryCount = 1; VK(vkCreateQueryPool(g.dev, &qc, nullptr, &qp)); vkResetQueryPool(g.dev, qp, 0, 1); }
  now([&](VkCommandBuffer c) { pvkCmdBuildAccelerationStructuresKHR(c, 1, &bi, &pr); barrier(c); if (compact) pvkCmdWriteAccelerationStructuresPropertiesKHR(c, 1, &a.h, VK_QUERY_TYPE_ACCELERATION_STRUCTURE_COMPACTED_SIZE_KHR, qp, 0); });
  free(sc);
  if (compact) { u64 cs = 0; VK(vkGetQueryPoolResults(g.dev, qp, 0, 1, 8, &cs, 8, VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT)); Accel b = mkAccel(cs, VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR);
    now([&](VkCommandBuffer c) { VkCopyAccelerationStructureInfoKHR ci{VK_STRUCTURE_TYPE_COPY_ACCELERATION_STRUCTURE_INFO_KHR}; ci.src = a.h; ci.dst = b.h; ci.mode = VK_COPY_ACCELERATION_STRUCTURE_MODE_COMPACT_KHR; pvkCmdCopyAccelerationStructureKHR(c, &ci); });
    pvkDestroyAccelerationStructureKHR(g.dev, a.h, nullptr); free(a.buf); vkDestroyQueryPool(g.dev, qp, nullptr); a = b; }
  return a;
}
Accel blas(const std::vector<TriGeo>& gs, bool compact) { std::vector<VkAccelerationStructureGeometryKHR> ge; std::vector<u32> cnt; for (auto& t : gs) { ge.push_back(geoOf(t)); cnt.push_back(t.nt); } return bottom(ge, cnt, compact); }
static VkAccelerationStructureBuildGeometryInfoKHR dynInfo(const VkAccelerationStructureGeometryKHR* ge, VkAccelerationStructureTypeKHR type) {
  VkAccelerationStructureBuildGeometryInfoKHR bi{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR}; bi.type = type; bi.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR; bi.geometryCount = 1; bi.pGeometries = ge;
  bi.flags = type == VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR ? VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR : VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR | VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_DATA_ACCESS_BIT_KHR; return bi;
}
DynBlas dynBlas(u32 nv, u32 nt, bool opaque) {
  DynBlas d; d.maxNv = nv; d.maxNt = nt; TriGeo t{0, 12, nv, 0, nt, opaque}; auto ge = geoOf(t); auto bi = dynInfo(&ge, VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR);
  VkAccelerationStructureBuildSizesInfoKHR sz{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR}; pvkGetAccelerationStructureBuildSizesKHR(g.dev, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &bi, &nt, &sz);
  d.as = mkAccel(sz.accelerationStructureSize, VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR); d.scratch = buffer(sz.buildScratchSize + g.asProps.minAccelerationStructureScratchOffsetAlignment); return d;
}
void build(VkCommandBuffer c, DynBlas& d, const TriGeo& t) {
  auto ge = geoOf(t); auto bi = dynInfo(&ge, VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR); bi.dstAccelerationStructure = d.as.h; bi.scratchData.deviceAddress = alignUp(d.scratch.a, g.asProps.minAccelerationStructureScratchOffsetAlignment);
  VkAccelerationStructureBuildRangeInfoKHR r{std::min(t.nt, d.maxNt), 0, 0, 0}; const auto* pr = &r; pvkCmdBuildAccelerationStructuresKHR(c, 1, &bi, &pr);
}
static VkAccelerationStructureGeometryKHR instGeo(u64 a) { VkAccelerationStructureGeometryKHR ge{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR}; ge.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR; auto& i = ge.geometry.instances; i.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR; i.data.deviceAddress = a; return ge; }
Tlas tlas(u32 maxN) {
  Tlas t; t.maxN = maxN; auto ge = instGeo(0); auto bi = dynInfo(&ge, VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR);
  VkAccelerationStructureBuildSizesInfoKHR sz{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR}; pvkGetAccelerationStructureBuildSizesKHR(g.dev, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &bi, &maxN, &sz);
  t.as = mkAccel(sz.accelerationStructureSize, VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR); t.scratch = buffer(sz.buildScratchSize + g.asProps.minAccelerationStructureScratchOffsetAlignment); t.inst = buffer(64ull * maxN * 2, UPLOAD);
  std::lock_guard<std::mutex> l(mSlots); if (nAs >= N_AS) abort(); t.as.idx = nAs++;
  VkWriteDescriptorSetAccelerationStructureKHR wa{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR}; wa.accelerationStructureCount = 1; wa.pAccelerationStructures = &t.as.h;
  VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, &wa}; w.dstSet = g.set; w.dstBinding = 3; w.dstArrayElement = t.as.idx; w.descriptorCount = 1; w.descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR; vkUpdateDescriptorSets(g.dev, 1, &w, 0, nullptr);
  return t;
}
void build(VkCommandBuffer c, Tlas& t, const std::vector<Inst>& v, int slot) {
  static_assert(sizeof(VkAccelerationStructureInstanceKHR) == 64); u32 n = std::min<u32>(v.size(), t.maxN); auto* o = (VkAccelerationStructureInstanceKHR*)t.inst.p + (u64)t.maxN * slot;
  for (u32 i = 0; i < n; i++) { VkAccelerationStructureInstanceKHR k{}; memcpy(&k.transform, v[i].m, 48); k.instanceCustomIndex = v[i].custom; k.mask = v[i].mask; k.flags = v[i].twoSided ? VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR : 0; k.accelerationStructureReference = v[i].blas; o[i] = k; }
  auto ge = instGeo(t.inst.a + 64ull * t.maxN * slot); auto bi = dynInfo(&ge, VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR); bi.dstAccelerationStructure = t.as.h; bi.scratchData.deviceAddress = alignUp(t.scratch.a, g.asProps.minAccelerationStructureScratchOffsetAlignment);
  VkAccelerationStructureBuildRangeInfoKHR r{n, 0, 0, 0}; const auto* pr = &r; pvkCmdBuildAccelerationStructuresKHR(c, 1, &bi, &pr);
}

// ------------------------------------------------------------------ timing
static int curSlot = 0;
void stampReset(VkCommandBuffer c, int slot) { stampNames[slot].clear(); vkCmdResetQueryPool(c, qpool, slot * N_STAMP, N_STAMP); vkCmdWriteTimestamp2(c, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, qpool, slot * N_STAMP); stampNames[slot].push_back(""); curSlot = slot; }
void stamp(VkCommandBuffer c, const char* name) { auto& s = stampNames[curSlot]; if (s.empty() || s.size() >= N_STAMP) return; vkCmdWriteTimestamp2(c, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, qpool, curSlot * N_STAMP + s.size()); s.push_back(name); }
std::vector<Stamp> stamps(int slot) {
  auto& s = stampNames[slot]; std::vector<Stamp> r; if (s.size() < 2) return r; std::vector<u64> t(s.size());
  if (vkGetQueryPoolResults(g.dev, qpool, slot * N_STAMP, s.size(), t.size() * 8, t.data(), 8, VK_QUERY_RESULT_64_BIT) != VK_SUCCESS) return r;
  for (size_t i = 1; i < s.size(); i++) r.push_back({s[i], double(t[i] - t[i - 1]) * g.tsPeriod * 1e-6}); return r;
}
}  // namespace gpu
