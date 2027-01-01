// Small Vulkan 1.3 layer: one device, bindless images, buffer addresses, everything in GENERAL layout.
#pragma once
#define VK_NO_PROTOTYPES
#ifdef _WIN32
#define VK_USE_PLATFORM_WIN32_KHR
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#define WINDOW_FUNCS(X) X(vkCreateWin32SurfaceKHR)
#else
#define WINDOW_FUNCS(X)
#endif
#include <windows.h>
#include "usm_replace.h"
#include <vulkan/vulkan.h>
#include <algorithm>
#include <atomic>
#include <memory>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#define VK_FUNCS(X) X(vkCreateInstance) X(vkEnumeratePhysicalDevices) X(vkGetPhysicalDeviceProperties2) X(vkGetPhysicalDeviceMemoryProperties) X(vkGetPhysicalDeviceQueueFamilyProperties) \
 X(vkCreateDevice) X(vkGetDeviceQueue) X(vkCreateBuffer) X(vkCreateImage) X(vkCreateImageView) X(vkCreateSampler) X(vkAllocateMemory) X(vkFreeMemory) X(vkMapMemory) X(vkBindBufferMemory) X(vkBindImageMemory) \
 X(vkGetBufferMemoryRequirements) X(vkGetImageMemoryRequirements) X(vkGetBufferDeviceAddress) X(vkDestroyBuffer) X(vkDestroyImage) X(vkDestroyImageView) X(vkCreateDescriptorSetLayout) X(vkCreateDescriptorPool) \
 X(vkAllocateDescriptorSets) X(vkUpdateDescriptorSets) X(vkCreatePipelineLayout) X(vkCreateShaderModule) X(vkDestroyShaderModule) X(vkCreateGraphicsPipelines) X(vkCreateComputePipelines) X(vkDestroyPipeline) X(vkCreatePipelineCache) X(vkGetPipelineCacheData) X(vkDestroyPipelineCache) X(vkDestroyCommandPool) X(vkDestroyFence) X(vkDestroyDescriptorPool) X(vkDestroyDescriptorSetLayout) X(vkDestroyPipelineLayout) X(vkDestroyQueryPool) X(vkDestroySampler) \
 X(vkCreateCommandPool) X(vkAllocateCommandBuffers) X(vkBeginCommandBuffer) X(vkEndCommandBuffer) X(vkResetCommandBuffer) X(vkQueueSubmit) X(vkCreateFence) X(vkWaitForFences) X(vkResetFences) X(vkDeviceWaitIdle) \
 X(vkCmdPipelineBarrier2) X(vkCmdBeginRendering) X(vkCmdEndRendering) X(vkCmdBindPipeline) X(vkCmdBindDescriptorSets) X(vkCmdPushConstants) X(vkCmdBindIndexBuffer) X(vkCmdDrawIndexedIndirect) X(vkCmdDrawIndexedIndirectCount) X(vkCmdDraw) \
 X(vkCmdDrawIndexed) X(vkCmdDispatch) X(vkCmdDispatchBase) X(vkCmdSetViewport) X(vkCmdSetScissor) X(vkCmdSetDepthBias) X(vkCmdSetCullMode) X(vkCmdSetFrontFace) X(vkCmdCopyBuffer) X(vkCmdCopyBufferToImage) X(vkCmdCopyImageToBuffer) X(vkCmdBlitImage) \
 X(vkCmdClearColorImage) X(vkCmdFillBuffer) X(vkCreateQueryPool) X(vkCmdResetQueryPool) X(vkCmdWriteTimestamp2) X(vkGetQueryPoolResults) WINDOW_FUNCS(X) X(vkCreateSwapchainKHR) X(vkGetSwapchainImagesKHR) \
 X(vkAcquireNextImageKHR) X(vkQueuePresentKHR) X(vkCreateSemaphore) X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR) X(vkGetPhysicalDeviceSurfaceSupportKHR)
#define X(n) extern PFN_##n n;
VK_FUNCS(X)
#undef X

struct Buf { char* p0 = nullptr; VkDeviceAddress a0 = 0; uint64_t step = 0; /* with a place for each picture under way */ VkBuffer b = 0; VkDeviceMemory m = 0; VkDeviceAddress a = 0; void* p = nullptr; uint64_t size = 0; };
struct Img { VkImage i = 0; VkDeviceMemory m = 0; std::vector<VkImageView> v; VkFormat f; uint32_t w = 0, h = 0, d = 1, mips = 1, layers = 1; int tex = -1; std::vector<int> uav; };

struct Opening { std::atomic<uint32_t> done{0}, all{0}; std::atomic<const char*> what{""}; std::atomic<uint64_t> read{0}, sent{0}, sending{0}; /* bytes, bytes, microseconds */ }; extern Opening opening; // how far the opening is; another thread may look
struct Gpu {
    VkInstance inst; VkPhysicalDevice pd; VkDevice dev; VkQueue q; uint32_t qf; VkCommandPool pool; VkDescriptorSetLayout dsl; VkDescriptorPool dp; VkDescriptorSet ds; VkPipelineLayout pl; VkQueryPool qp;
    VkPhysicalDeviceMemoryProperties mp; float ts_period; std::string name; uint64_t bytes = 0; std::string root;
    int ntex = 0, nuav = 0, n3d = 0, ncube = 0;
    void init(bool window);
    // Somebody else's device (DXVK's in the game). What it must have switched on: see init(). lock: called around every use of the queue
    void init(VkInstance i, VkPhysicalDevice p, VkDevice d, VkQueue q, uint32_t family, std::function<void(bool)> lock); void common(); void submit(uint32_t n, const VkCommandBuffer* c, VkFence f); std::function<void(bool)> lock; bool foreign = false;
    // host memory written anew for every picture: one place for each of the two pictures that can be under way
    void ring(Buf& b, uint64_t size); void turn(); int slot = 0; std::vector<Buf*> rings;
    Buf buffer(uint64_t size, bool host, const void* data = nullptr);
    Img image(VkFormat f, uint32_t w, uint32_t h, uint32_t mips = 1, uint32_t layers = 1, uint32_t d = 1, bool cube = false);
    void free(Img& i); void free(Buf& b); void close(); /* gives everything back that was made here */ bool noWait = false; /* upload() and Renderer::append() do not wait for the card: the copies go into the next picture, before anything is drawn (flush) */ struct Copy { std::function<void(VkCommandBuffer)> f; Buf from; }; std::vector<Copy> copies; std::vector<Buf> spent[2]; /* their memory, given back when the picture of this slot is done */ void flush(VkCommandBuffer c); void swept() { for (auto& b : spent[slot]) free(b); spent[slot].clear(); } void copy(Buf from, std::function<void(VkCommandBuffer)> f) { if (noWait) copies.push_back({f, from}); else { once(f); free(from); } } bool loaded = false; /* image(): read from a file, nobody writes into it: no places for writing */ bool alone = false; /* image(): memory of its own, so that free() gives it back at once; its number comes from spare */ std::vector<int> spare, spareUav; std::vector<VkBuffer> madeB; std::vector<VkImage> madeI; std::vector<VkImageView> madeV; std::vector<VkDeviceMemory> madeM; std::vector<VkPipeline> madeP; std::vector<VkFence> madeF; VkSampler samplers[4] = {}; VkDeviceMemory blk[32] = {}; uint64_t off[32] = {}; VkCommandBuffer oc = 0; VkFence of_ = 0;
    void upload(Img& i, const void* data, uint64_t size, const std::vector<uint64_t>& mip_off, uint32_t layer = 0);
    void once(std::function<void(VkCommandBuffer)> f);
    struct GP { uint32_t wmask = 0xffffffffu; std::string vs, fs; std::vector<VkFormat> color; VkFormat depth = VK_FORMAT_UNDEFINED; bool write = true, blend = false, add = false, mul = false; VkCompareOp op = VK_COMPARE_OP_GREATER_OR_EQUAL; VkPrimitiveTopology topo = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST; bool clampz = false; };
    void compute(VkPipeline& to, const std::string& spv) { later(to, true, spv, {}); } void graphics(VkPipeline& to, const GP& g) { later(to, false, g.vs + (g.fs.empty() ? "" : "+" + g.fs), g); } // filled by other threads: to must stay where it is; ready() waits for all
    void pipes(const char* folder /* for the file, 0: none */); void ready(); void keep(); std::string told(double seconds); bool waiting = false;
private: struct Pipes; std::shared_ptr<Pipes> work; void later(VkPipeline& to, bool comp, const std::string& name, const GP& g); void unpipe(); VkPipeline compute_(const std::string& spv, VkPipelineCache k, bool& hit), graphics_(const GP& g, VkPipelineCache k, bool& hit); public:
    void bind(VkCommandBuffer c); void barrier(VkCommandBuffer c);
};
extern void (*fatal)(const char*); // what cannot go on: the viewer ends, the library in the game says so and switches itself off
void vkcheck(VkResult r, const char* what);
