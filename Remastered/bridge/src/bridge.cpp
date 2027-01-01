// Try-out T1: a small Vulkan renderer that draws into the picture and the depth of the running game (Direct3D 9 through DXVK).
#include <windows.h>
#define VK_NO_PROTOTYPES
#include "dxvk_interop.h"
#include "usm_native.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <array>
#include <algorithm>
#include <type_traits>
#undef small  // rpcndr.h: char
#include "spv.h"  // made by build.js

#ifdef _WIN32
#define EXPORT extern "C" __declspec(dllexport)
static void pause_thread() { Sleep(0); }
static void* vk_library() { return (void*)GetProcAddress(LoadLibraryA("vulkan-1.dll"), "vkGetInstanceProcAddr"); }
static double file_ms(FILETIME k, FILETIME u) { return ((((uint64_t)k.dwHighDateTime << 32) | k.dwLowDateTime) + (((uint64_t)u.dwHighDateTime << 32) | u.dwLowDateTime)) * 1e-4; }
static double thread_ms() { FILETIME a, b, k, u; GetThreadTimes(GetCurrentThread(), &a, &b, &k, &u); return file_ms(k, u); }
static double process_ms() { FILETIME a, b, k, u; GetProcessTimes(GetCurrentProcess(), &a, &b, &k, &u); return file_ms(k, u); }
#else
#include <dlfcn.h>
#include <sched.h>
#include <time.h>
#define EXPORT extern "C" __attribute__((visibility("default")))
static void pause_thread() { sched_yield(); }
static void* vk_library() { return dlsym(dlopen("libvulkan.so.1", RTLD_NOW), "vkGetInstanceProcAddr"); }
static double clock_ms(clockid_t c) { timespec t; clock_gettime(c, &t); return t.tv_sec * 1e3 + t.tv_nsec * 1e-6; }
static double thread_ms() { return clock_ms(CLOCK_THREAD_CPUTIME_ID); }
static double process_ms() { return clock_ms(CLOCK_PROCESS_CPUTIME_ID); }
#endif

#include <thread>
#include <filesystem>
static const usm_host* host; static void watch_card();
static void say(const char* f, ...) { char b[900]; va_list v; va_start(v, f); vsnprintf(b, sizeof b, f, v); va_end(v); host->log(b); }
// Pictures for tests go into the folder of CITY_SHOTS. Without it none is written
static FILE* shot_open(const char* name) { const char* p = getenv("CITY_SHOTS"); return p && *p ? fopen((std::string(p) + "/" + name).c_str(), "wb") : nullptr; }
static double ms() { return host->now() * 1e3; }
// The final file (ONE_DLL, build_one.js) runs without any variable: these are its defaults. Variables still work, for tests
static int number(const char* name, int fallback)
{
    const char* p = getenv(name); if (p && *p) return atoi(p);
#ifdef ONE_DLL
    static const struct { const char* name; int v; } own[] = {{"BRIDGE_CUBE", 0}, {"BRIDGE_MERGE", 1}, {"CITY", 1}, {"CITY_CAST", 1}}; for (const auto& o : own) if (!strcmp(name, o.name)) return o.v;
#endif
    return fallback;
}

#define VKI(X) X(GetDeviceProcAddr) X(GetPhysicalDeviceProperties) X(GetPhysicalDeviceMemoryProperties)
#define VKD(X) X(CreateCommandPool) X(AllocateCommandBuffers) X(BeginCommandBuffer) X(EndCommandBuffer) X(ResetCommandBuffer) X(CreateFence) X(WaitForFences) X(ResetFences) \
    X(CreateImageView) X(DestroyImageView) X(CreateShaderModule) X(DestroyShaderModule) X(CreatePipelineLayout) X(CreateGraphicsPipelines) X(DestroyPipeline) X(CmdBindPipeline) \
    X(CmdSetViewport) X(CmdSetScissor) X(CmdPushConstants) X(CmdDraw) X(CmdDrawIndexed) X(CmdBindVertexBuffers) X(CmdBindIndexBuffer) X(CmdBindDescriptorSets) \
    X(CmdPipelineBarrier2) X(CmdBeginRendering) X(CmdClearAttachments) X(CmdEndRendering) X(QueueSubmit2) X(CreateQueryPool) X(CmdResetQueryPool) X(CmdWriteTimestamp2) X(GetQueryPoolResults) \
    X(CreateBuffer) X(DestroyBuffer) X(GetBufferMemoryRequirements) X(AllocateMemory) X(FreeMemory) X(BindBufferMemory) X(MapMemory) X(CreateDescriptorSetLayout) \
    X(CreateDescriptorPool) X(AllocateDescriptorSets) X(ResetDescriptorPool) X(UpdateDescriptorSets) X(CreateSampler) X(CreateImage) X(DestroyImage) X(GetImageMemoryRequirements) X(BindImageMemory) \
    X(CreateEvent) X(GetEventStatus) X(ResetEvent) X(CmdSetEvent2) X(CmdSetPrimitiveTopology) X(CmdSetCullMode) X(CmdSetDepthBias)
#define DECLARE(n) static PFN_vk##n vk##n;
VKI(DECLARE) VKD(DECLARE)
static PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr_;

constexpr int SLOTS = 192;  // about 30 a picture while the houses are drawn between the masks of the game
struct slot {
    VkCommandBuffer cmd = nullptr;
    VkFence fence = VK_NULL_HANDLE;
    VkEvent done = VK_NULL_HANDLE;  // own DXVK build: set by the picture card at the end of our part
    bool waiting = false, by_event = false;
    usm_frame frame = {};
    VkFormat color = VK_FORMAT_UNDEFINED, depth = VK_FORMAT_UNDEFINED;
    std::vector<VkImageView> views;
    VkDescriptorPool sets = VK_NULL_HANDLE;
};
struct state {
    ID3D9VkInteropDevice* interop = nullptr;
    ID3D9VkInteropQueue* external = nullptr;  // own DXVK build only
    VkInstance instance = nullptr; VkPhysicalDevice physical = nullptr; VkDevice device = nullptr; VkQueue queue = nullptr; uint32_t family = 0;
    VkCommandPool pool = VK_NULL_HANDLE; VkQueryPool times = VK_NULL_HANDLE; double tick = 1;
    VkPipelineLayout cube_layout = VK_NULL_HANDLE; VkPipeline cube = VK_NULL_HANDLE; VkFormat color = VK_FORMAT_UNDEFINED, depth = VK_FORMAT_UNDEFINED;
    slot s[SLOTS]; uint32_t turn = 0;
    bool ok = false;
};
static state g;
static float place[4];
static bool placed;
static bool merging;
static int want_cube, want_external, ab, mode = 2;
static void gpu_time(double);

static bool good(VkResult r, const char* what) { if (r == VK_SUCCESS) return true; static int n; if (n++ < 20) say("%s -> %d", what, r); return false; }

static void collect(slot& s, int index)
{
    if (!s.waiting) return;
    if (s.by_event) {
        const double until = ms() + 2000;
        while (vkGetEventStatus(g.device, s.done) != VK_EVENT_SET) {
            if (ms() > until) { say("picture %d: our part was not finished within 2 s", index); break; }
            pause_thread();
        }
        vkResetEvent(g.device, s.done);
    } else good(vkWaitForFences(g.device, 1, &s.fence, VK_TRUE, 2000000000ull), "wait for a fence");
    s.waiting = false;
    for (auto v : s.views) vkDestroyImageView(g.device, v, nullptr);
    s.views.clear();
    uint64_t t[2];
    if (vkGetQueryPoolResults(g.device, g.times, index * 2, 2, sizeof t, t, 8, VK_QUERY_RESULT_64_BIT) == VK_SUCCESS) gpu_time((double)(t[1] - t[0]) * g.tick * 1e-6);
}

static VkShaderModule shader(const uint32_t* code, size_t size)
{
    VkShaderModuleCreateInfo i{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO}; i.codeSize = size; i.pCode = code;
    VkShaderModule m{}; good(vkCreateShaderModule(g.device, &i, nullptr, &m), "shader"); return m;
}

static VkPipeline pipeline(VkPipelineLayout layout, const uint32_t* vs, size_t vn, const uint32_t* fs, size_t fn, const VkPipelineVertexInputStateCreateInfo* input, VkCullModeFlags cull)
{  // with corners (input): topology and culling are set while recording
    VkPipelineShaderStageCreateInfo st[2]{{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}, {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}};
    st[0].stage = VK_SHADER_STAGE_VERTEX_BIT; st[0].module = shader(vs, vn); st[0].pName = "main";
    st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; st[1].module = shader(fs, fn); st[1].pName = "main";
    VkPipelineVertexInputStateCreateInfo none{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO}; ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO}; vp.viewportCount = vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO}; rs.lineWidth = 1; rs.cullMode = cull; rs.frontFace = VK_FRONT_FACE_CLOCKWISE;
    VkPipelineMultisampleStateCreateInfo sm{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO}; sm.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO}; ds.depthTestEnable = ds.depthWriteEnable = VK_TRUE; ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    VkPipelineColorBlendAttachmentState at[2]{}; at[0].colorWriteMask = at[1].colorWriteMask = 15; const VkFormat cf[2] = {g.color, VK_FORMAT_R32_SFLOAT};
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO}; cb.attachmentCount = merging ? 2 : 1; cb.pAttachments = at;
    VkDynamicState dy[5] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_PRIMITIVE_TOPOLOGY, VK_DYNAMIC_STATE_CULL_MODE, VK_DYNAMIC_STATE_DEPTH_BIAS}; rs.depthBiasEnable = input ? VK_TRUE : VK_FALSE;
    VkPipelineDynamicStateCreateInfo dn{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO}; dn.dynamicStateCount = input ? 5 : 2; dn.pDynamicStates = dy;
    VkPipelineRenderingCreateInfo rd{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO}; rd.colorAttachmentCount = merging ? 2 : 1; rd.pColorAttachmentFormats = cf; rd.depthAttachmentFormat = g.depth;
    VkGraphicsPipelineCreateInfo p{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &rd};
    p.stageCount = 2; p.pStages = st; p.pVertexInputState = input ? input : &none; p.pInputAssemblyState = &ia; p.pViewportState = &vp; p.pRasterizationState = &rs;
    p.pMultisampleState = &sm; p.pDepthStencilState = &ds; p.pColorBlendState = &cb; p.pDynamicState = &dn; p.layout = layout;
    VkPipeline r{}; good(vkCreateGraphicsPipelines(g.device, VK_NULL_HANDLE, 1, &p, nullptr, &r), "pipeline");
    vkDestroyShaderModule(g.device, st[0].module, nullptr); vkDestroyShaderModule(g.device, st[1].module, nullptr);
    return r;
}

struct picture { VkImage image; VkImageLayout layout; VkImageCreateInfo info; };
static bool picture_of(IUnknown* s, picture& p)
{
    ID3D9VkInteropTexture* t = nullptr;
    if (FAILED(s->QueryInterface(IID_InteropTexture, (void**)&t)) || !t) return false;
    p.info = VkImageCreateInfo{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    const HRESULT r = t->GetVulkanImageInfo(&p.image, &p.layout, &p.info);
    t->Release();
    return SUCCEEDED(r) && p.image;
}
static bool has_stencil(VkFormat f) { return f == VK_FORMAT_D24_UNORM_S8_UINT || f == VK_FORMAT_D32_SFLOAT_S8_UINT || f == VK_FORMAT_D16_UNORM_S8_UINT; }
static VkImageView view_of(slot& s, VkImage image, VkFormat format, uint32_t mips, VkImageAspectFlags aspect)
{
    VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    v.image = image; v.viewType = VK_IMAGE_VIEW_TYPE_2D; v.format = format; v.subresourceRange = {aspect, 0, mips, 0, 1};
    VkImageView r{}; if (good(vkCreateImageView(g.device, &v, nullptr, &r), "view")) s.views.push_back(r);
    return r;
}

static void idle_all(); static void merge_reset();
#include "block.inc"

static IDirect3DDevice9* device_made;
static void device(IDirect3DDevice9* d)
{
    device_made = d;
    merge_reset(); g = state{};
    if (!d) return;
    if (FAILED(d->QueryInterface(IID_InteropDevice, (void**)&g.interop)) || !g.interop) { say("this Direct3D is not DXVK: nothing is drawn natively"); return; }
    if (FAILED(d->QueryInterface(IID_InteropQueue, (void**)&g.external))) g.external = nullptr;
    g.interop->Release();  // the device keeps it, a reference of ours would keep the device alive
    if (g.external) g.external->Release();
    uint32_t index = 0;
    g.interop->GetVulkanHandles(&g.instance, &g.physical, &g.device);
    g.interop->GetSubmissionQueue(&g.queue, &index, &g.family);
    vkGetInstanceProcAddr_ = (PFN_vkGetInstanceProcAddr)vk_library();
    bool all = true;
#define LOADI(n) if (!(vk##n = (PFN_vk##n)vkGetInstanceProcAddr_(g.instance, "vk" #n))) all = false;
#define LOADD(n) if (!(vk##n = (PFN_vk##n)vkGetDeviceProcAddr(g.device, "vk" #n))) { all = false; say("no vk" #n); }
    VKI(LOADI) VKD(LOADD)
    VkPhysicalDeviceProperties pr; vkGetPhysicalDeviceProperties(g.physical, &pr); g.tick = pr.limits.timestampPeriod;
    say("Vulkan of DXVK: %s, api %u.%u.%u, family %u, queue %u, functions %s, own command thread entry %s", pr.deviceName, VK_API_VERSION_MAJOR(pr.apiVersion),
        VK_API_VERSION_MINOR(pr.apiVersion), VK_API_VERSION_PATCH(pr.apiVersion), g.family, index, all ? "complete" : "MISSING", g.external ? "yes" : "no");
    if (!all) return;
    VkCommandPoolCreateInfo cp{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO}; cp.queueFamilyIndex = g.family; cp.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    bool ok = good(vkCreateCommandPool(g.device, &cp, nullptr, &g.pool), "command pool");
    VkQueryPoolCreateInfo qp{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO}; qp.queryType = VK_QUERY_TYPE_TIMESTAMP; qp.queryCount = SLOTS * 2;
    ok = ok && good(vkCreateQueryPool(g.device, &qp, nullptr, &g.times), "query pool");
    for (auto& s : g.s) {
        VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO}; ca.commandPool = g.pool; ca.commandBufferCount = 1;
        VkFenceCreateInfo fc{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO}; VkEventCreateInfo ev{VK_STRUCTURE_TYPE_EVENT_CREATE_INFO};
        ok = ok && good(vkAllocateCommandBuffers(g.device, &ca, &s.cmd), "command buffer") && good(vkCreateFence(g.device, &fc, nullptr, &s.fence), "fence") && good(vkCreateEvent(g.device, &ev, nullptr, &s.done), "event");
    }
    VkPushConstantRange pc{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 112};
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO}; pl.pushConstantRangeCount = 1; pl.pPushConstantRanges = &pc;
    g.ok = ok && good(vkCreatePipelineLayout(g.device, &pl, nullptr, &g.cube_layout), "layout") && block_device(); if (g.ok) watch_card();
}

// The card can be taken away by the system (a part of a picture ran for 2 s, a fault in a driver or in another program). DXVK then waits for ever, the game stands. So one looks from outside
static void watch_card()
{
    static VkDevice on; if (on == g.device || host->size < sizeof(usm_host) || !host->lost) return; const VkFenceCreateInfo i{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO}; VkFence fence = VK_NULL_HANDLE; if (!good(vkCreateFence(g.device, &i, nullptr, &fence), "fence")) return; const VkDevice mine = on = g.device;
    std::thread([mine, fence] { const double from = ms(); static const int test = number("BRIDGE_LOST", 0); for (;;) { Sleep(1000); if (g.device != mine) return; const VkResult r = test && ms() - from > test * 1000.0 ? VK_ERROR_DEVICE_LOST : vkWaitForFences(mine, 1, &fence, VK_TRUE, 0); if (r == VK_ERROR_DEVICE_LOST) { Sleep(300); host->lost("VK_ERROR_DEVICE_LOST"); return; } } }).detach();
}

static void idle_all() { for (int i = 0; i < SLOTS; ++i) collect(g.s[i], i); }
static void city_before_reset();
static void reset(int after)
{
    if (!g.ok) return;
    if (!after) { if (g.external) g.interop->FlushRenderingCommands(); idle_all(); city_before_reset(); block_reset(); merge_reset(); }
    say(after ? "device is back" : "let go before the reset");
}

// Everything before is finished and visible, and the layouts change. Full barriers: DXVK knows nothing of our commands and we nothing of its
static void barrier(VkCommandBuffer c, const picture& a, VkImageLayout a0, VkImageLayout a1, const picture& b, VkImageLayout b0, VkImageLayout b1)
{
    VkImageMemoryBarrier2 m[2]{};
    for (int i = 0; i < 2; ++i) {
        m[i].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        m[i].srcStageMask = m[i].dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        m[i].srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT; m[i].dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
        m[i].srcQueueFamilyIndex = m[i].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        m[i].image = i ? b.image : a.image; m[i].oldLayout = i ? b0 : a0; m[i].newLayout = i ? b1 : a1;
        m[i].subresourceRange = {i ? VK_IMAGE_ASPECT_DEPTH_BIT | (has_stencil(b.info.format) ? VK_IMAGE_ASPECT_STENCIL_BIT : 0u) : (VkImageAspectFlags)VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    }
    VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; d.imageMemoryBarrierCount = 2; d.pImageMemoryBarriers = m;
    vkCmdPipelineBarrier2(c, &d);
}

// ---- cost
struct sum { double frame, thread, process, flush, record, submit, gpu; int n, ngpu; };
static sum sums[3];
static double last_present, last_thread, last_process, cost[3];
static int in_mode;
static void gpu_time(double t) { if (t >= 0 && t < 50) { sums[2].gpu += t; ++sums[2].ngpu; } }

constexpr auto CA = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, DA = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

// Our picture part, between two barriers of whoever calls it: on the game's thread with DXVK as released, on DXVK's command thread with our build
static void draw_inside(slot& s, VkCommandBuffer cmd);
static void draw_all(slot& s, VkCommandBuffer cmd, VkImage color, VkImageLayout cl, VkImage depth, VkImageLayout dl)
{
    const usm_frame* f = &s.frame;
    VkRenderingAttachmentInfo ca{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO}, da{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    ca.imageView = view_of(s, color, s.color, 1, VK_IMAGE_ASPECT_COLOR_BIT); ca.imageLayout = cl; ca.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD; ca.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    da.imageView = view_of(s, depth, s.depth, 1, VK_IMAGE_ASPECT_DEPTH_BIT); da.imageLayout = dl; da.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD; da.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO}; ri.renderArea = {{0, 0}, {f->width, f->height}}; ri.layerCount = 1; ri.colorAttachmentCount = 1; ri.pColorAttachments = &ca; ri.pDepthAttachment = &da;
    vkCmdBeginRendering(cmd, &ri); draw_inside(s, cmd); vkCmdEndRendering(cmd);
}
static void draw_inside(slot& s, VkCommandBuffer cmd)
{
    const usm_frame* f = &s.frame;
    // Direct3D 9 has its pixel centres at whole numbers: DXVK moves its viewport by half a pixel, so do we. Height below 0: y points up
    const VkViewport vp{0.5f, (float)f->height + 0.5f, (float)f->width, -(float)f->height, 0, 1};
    const VkRect2D sc{{0, 0}, {f->width, f->height}};
    vkCmdSetViewport(cmd, 0, 1, &vp); vkCmdSetScissor(cmd, 0, 1, &sc);
    if (want_cube && placed && !f->more) {
        struct { float clip[4][4], place[4], sun[4], color[4]; } p;
        memcpy(p.clip, f->clip, 64);
        for (int i = 0; i < 4; ++i) { p.clip[i][0] += f->offset[0] * p.clip[i][3]; p.clip[i][1] += f->offset[1] * p.clip[i][3]; }
        memcpy(p.place, place, 16);
        const float sun[4] = {0.48f, 0.77f, 0.42f, f->daytime == 1 ? 0.45f : f->daytime == 2 ? 0.7f : 1.0f}, col[4] = {1.0f, 0.42f, 0.06f, 1};
        memcpy(p.sun, sun, 16); memcpy(p.color, col, 16);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, g.cube);
        vkCmdPushConstants(cmd, g.cube_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof p, &p);
        vkCmdDraw(cmd, 36, 1, 0, 0);
    }
    block_draw(s, cmd, f);
}

static bool record(slot& s, int index, const picture& c, const picture& d)
{
    vkResetFences(g.device, 1, &s.fence);
    vkResetCommandBuffer(s.cmd, 0);
    VkCommandBufferBeginInfo b{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}; b.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (!good(vkBeginCommandBuffer(s.cmd, &b), "begin")) return false;
    vkCmdResetQueryPool(s.cmd, g.times, index * 2, 2);
    vkCmdWriteTimestamp2(s.cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, g.times, index * 2);
    barrier(s.cmd, c, c.layout, CA, d, d.layout, DA);
    draw_all(s, s.cmd, c.image, CA, d.image, DA);
    barrier(s.cmd, c, CA, c.layout, d, DA, d.layout);
    vkCmdWriteTimestamp2(s.cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, g.times, index * 2 + 1);
    return good(vkEndCommandBuffer(s.cmd), "end");
}

static bool submit(slot& s)
{
    VkCommandBufferSubmitInfo cb{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO}; cb.commandBuffer = s.cmd;
    VkSubmitInfo2 si{VK_STRUCTURE_TYPE_SUBMIT_INFO_2}; si.commandBufferInfoCount = 1; si.pCommandBufferInfos = &cb;
    return good(vkQueueSubmit2(g.queue, 1, &si, s.fence), "submit");
}
static void on_command_thread(void* p, VkCommandBuffer cmd, const VkImage* image, const VkImageLayout* layout)
{
    slot& s = *(slot*)p;
    const int index = (int)(&s - g.s);
    vkCmdResetQueryPool(cmd, g.times, index * 2, 2);
    vkCmdWriteTimestamp2(cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, g.times, index * 2);
    draw_all(s, cmd, image[0], layout[0], image[1], layout[1]);
    vkCmdWriteTimestamp2(cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, g.times, index * 2 + 1);
    VkMemoryBarrier2 m{VK_STRUCTURE_TYPE_MEMORY_BARRIER_2}; m.srcStageMask = m.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; d.memoryBarrierCount = 1; d.pMemoryBarriers = &m;
    vkCmdSetEvent2(cmd, s.done, &d);
}

#include "merge.inc"

#include "city.inc"

static void formats(VkFormat color, VkFormat depth)
{
    if (g.color == color && g.depth == depth) return;
    idle_all(); g.color = color; g.depth = depth;
    if (g.cube) vkDestroyPipeline(g.device, g.cube, nullptr);
    g.cube = pipeline(g.cube_layout, cube_vert, sizeof cube_vert, cube_frag, sizeof cube_frag, nullptr, VK_CULL_MODE_NONE);
    block_pipeline();
}

static void world_(const usm_frame* f, const usm_targets* t)
{
    if (!g.ok) return;
    if (ci.on) placed = true;  // the cube is only for tests; the city also comes in scenes without a hero
    if (!placed) {  // first picture of the city: CUBE = "x y z half" in the world, or some metres in front of the hero
        const char* p = getenv("CUBE");
        if (!p || sscanf(p, "%f %f %f %f", place, place + 1, place + 2, place + 3) != 4) {
            if (f->hero[0] == 0 && f->hero[2] == 0) return;
            for (int i = 0; i < 3; ++i) place[i] = f->hero[i] + f->view[i][2] * (float)number("CUBE_AHEAD", 9);
            place[1] = f->hero[1] + 0.5f; place[3] = 1.0f;
        }
        placed = true;
        say("cube at %.2f %.2f %.2f, half %.2f; hero %.2f %.2f %.2f, eye %.2f %.2f %.2f, near %.3f far %.0f", place[0], place[1], place[2], place[3], f->hero[0], f->hero[1], f->hero[2], f->eye[0], f->eye[1], f->eye[2], f->near_z, f->far_z);
    }
    in_mode = mode;
    if (mode == 0 || (f->more && b.now.empty())) return;
    if (ci.on) { if (!f->more && mode == 2) city_world(f, t); return; }
    block_before(f, t);
    const double t0 = ms();
    const int index = g.turn++ % SLOTS;
    slot& s = g.s[index];
    collect(s, index);
    const bool own = want_external && g.external;
    if (merging && mode == 2) { if (merge_world(s, index, f, t)) block_after(f, t); return; }
    if (!own) g.interop->FlushRenderingCommands();
    const double t1 = ms();
    cost[0] += t1 - t0;
    if (mode == 1) return;
    picture c, d;
    if (!picture_of(t->color, c) || !picture_of(t->depth, d)) { static int n; if (n++ < 3) say("no Vulkan image for the target"); return; }
    if (g.color != c.info.format || g.depth != d.info.format) {
        say("picture: format %d layout %d usage %x samples %d; depth: format %d layout %d usage %x; %ux%u; offset %f %f, style %u", c.info.format, c.layout, c.info.usage, c.info.samples, d.info.format, d.layout,
            d.info.usage, f->width, f->height, f->offset[0], f->offset[1], f->style);
        formats(c.info.format, d.info.format);
    }
    s.frame = *f; s.color = c.info.format; s.depth = d.info.format; s.by_event = own;
    block_frame(s);
    if (own) {
        ID3D9VkInteropTexture* t2[2] = {};
        const VkImageLayout want[2] = {CA, DA};
        t->color->QueryInterface(IID_InteropTexture, (void**)&t2[0]); t->depth->QueryInterface(IID_InteropTexture, (void**)&t2[1]);
        s.waiting = true;
        g.external->EmitExternal(on_command_thread, &s, 2, t2, want);
        t2[0]->Release(); t2[1]->Release();
        cost[1] += ms() - t1;
        block_after(f, t);
        return;
    }
    if (!record(s, index, c, d)) return;
    const double t2 = ms();
    { g.interop->LockSubmissionQueue(); s.waiting = submit(s); g.interop->ReleaseSubmissionQueue(); }
    cost[1] += t2 - t1; cost[2] += ms() - t2;
    block_after(f, t);
}

// BLOCK_STILL=N (with BLOCK_ID=1): every N pictures the same moment is drawn 6 times into a picture of our own, the eye 0 to 3 mm away, without and with fixed winners.
// A pixel that shows another part then is an edge (the same in both) or a wall torn between two surfaces in one plane
static void still(const usm_frame* f, const usm_targets* t)
{
    if (!still_n || !merging || b.frame % still_n || b.whole.size() < 50) return;
    static const float D[6][3] = {{0, 0, 0}, {0.001f, 0, 0}, {0, 0.001f, 0}, {0, 0, 0.001f}, {-0.002f, 0.001f, 0}, {0.001f, -0.002f, 0.002f}}; static IDirect3DSurface9 *mem, *memz; static std::vector<float> deep; static std::vector<uint32_t> first, sheet[2]; static double sum[2]; static uint32_t rounds, better, worse, most[2];
    const uint32_t w = f->width, h = f->height; uint32_t torn[2] = {}; std::vector<uint8_t> moved[2]; if (!mem) t->device->CreateOffscreenPlainSurface(w, h, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &mem, nullptr); if (!memz) t->device->CreateOffscreenPlainSurface(w, h, D3DFMT_R32F, D3DPOOL_SYSTEMMEM, &memz, nullptr); if (!mem || !memz) return;
    let_go(b.now); picture game; if (!picture_of(t->depth, game)) return;
    for (int way = 0; way < 2; ++way) {
        moved[way].assign(w * h, 0);
        for (int k = 0; k < 6; ++k) {
            for (auto p : b.whole) { for (auto x : p.tex) if (x) x->AddRef(); for (int i = 0; i < 4; ++i) for (int j = 0; j < 3; ++j) p.push[i * 4 + 3] += D[k][j] * f->clip[j][i]; b.now.push_back(p); }
            layer* l = merge_layer(t->device, w, h, game.info.format); picture c, z; const int index = g.turn++ % SLOTS; slot& s = g.s[index]; collect(s, index); if (!l || !picture_of(l->color, c) || !picture_of(l->depth, z)) return;
            formats(c.info.format, mg.format); s.frame = *f; s.color = c.info.format; s.depth = mg.format; s.by_event = false; block_frame(s); still_plain = !way; const bool r = merge_record(s, index, c, z); still_plain = 0; if (!r) return;
            g.interop->LockSubmissionQueue(); s.waiting = submit(s); g.interop->ReleaseSubmissionQueue();
            IDirect3DSurface9* o; l->color->GetSurfaceLevel(0, &o); const HRESULT hr = t->device->GetRenderTargetData(o, mem); o->Release(); D3DLOCKED_RECT zq; l->depth->GetSurfaceLevel(0, &o); const HRESULT hz = t->device->GetRenderTargetData(o, memz); o->Release(); if (FAILED(hz) || FAILED(memz->LockRect(&zq, nullptr, D3DLOCK_READONLY))) return; l->done->Issue(D3DISSUE_END); l->used = true; D3DLOCKED_RECT q; if (FAILED(hr) || FAILED(mem->LockRect(&q, nullptr, D3DLOCK_READONLY))) return;
            if (!k) { first.resize(w * h); deep.resize(w * h); }
            for (uint32_t y = 0; y < h; ++y) { const uint32_t* a = (const uint32_t*)((const uint8_t*)q.pBits + y * q.Pitch); const float* e = (const float*)((const uint8_t*)zq.pBits + y * zq.Pitch); if (!k) { memcpy(&first[y * w], a, w * 4); memcpy(&deep[y * w], e, w * 4); } else for (uint32_t x = 0; x < w; ++x) if ((a[x] ^ first[y * w + x]) & 0xFFFFFF) { const double d0 = deep[y * w + x], away = f->near_z / (1.0000001 - d0), gap = fabs(e[x] - d0) * away * away / f->near_z; static int shown; static uint32_t hop; if (++hop % 5003 == 0 && shown++ < 160) say("SHOW picture %u way %d eye %d at %u %u: %06x at %.4f m, then %06x at %.4f m", b.frame, way, k, x, y, first[y * w + x] & 0xFFFFFF, away, a[x] & 0xFFFFFF, f->near_z / (1.0000001 - e[x])); uint8_t& m = moved[way][y * w + x]; m |= gap < 0.03 + 4 * away * away / f->near_z / 16777216 ? 2 : 1; } }
            mem->UnlockRect(); memz->UnlockRect();
        }
        sheet[way] = first; for (auto v : moved[way]) torn[way] += v != 0; sum[way] += torn[way]; if (torn[way] > most[way]) most[way] = torn[way];
    }
    // away from edges: at least 6 of the 8 around change too, or 20 in the 5 x 5
    uint32_t area[2] = {}; for (int way = 0; way < 2; ++way) for (uint32_t y = 2; y + 2 < h; ++y) for (uint32_t x = 2; x + 2 < w; ++x) if (moved[way][y * w + x] & 2) { int n = 0; for (int a = -1; a < 2; ++a) for (int e = -1; e < 2; ++e) n += moved[way][(y + a) * w + x + e] >> 1; area[way] += n >= 5; }  // torn: another part at the same depth (3 cm), and most of the 8 around as well
    { uint32_t own = 0, biased = 0; for (auto& p : b.whole) { own += p.own != nullptr; biased += p.bias != 0; } say("STILL parts with layers %u, with bias %u", own, biased); }
    ++rounds; better += area[1] < area[0]; worse += area[1] > area[0]; static uint64_t areas[2]; for (int i = 0; i < 2; ++i) areas[i] += area[i];
    say("STILL picture %u, %zu parts: without layers %u pixels change (%u in patches), with %u (%u in patches) | %u rounds, patches %.0f to %.0f on average, better %u worse %u", b.frame, b.whole.size(), torn[0], area[0], torn[1], area[1], rounds, (double)areas[0] / rounds, (double)areas[1] / rounds, better, worse);
    static int geos; if (geos < 40 && area[1] > 300) {
        char n[300]; snprintf(n, sizeof n, "still-geo%u.bin", b.frame); ++geos;
        if (FILE* e = shot_open(n)) {
            std::vector<uint8_t> bits(w * h / 8); for (uint32_t i = 0; i < w * h; ++i) if (moved[1][i] & 2) bits[i >> 3] |= 1 << (i & 7); const uint32_t hd[4] = {w, h, (uint32_t)b.whole.size(), 0}; fwrite(hd, 4, 4, e); fwrite(bits.data(), 1, bits.size(), e);
            for (auto& p : b.whole) { const uint32_t o[4] = {p.cull, p.m.strip, p.m.count, p.m.sum}; const float v[4] = {p.push[31], p.bias, p.slope, p.own ? 1.0f : 0.0f}; fwrite(o, 4, 4, e); fwrite(v, 4, 4, e); fwrite(p.push, 4, 16, e); for (uint32_t i = 0; i < p.m.count; ++i) fwrite(b.shadow + (p.m.vertex + (p.m.indexed ? ((const uint16_t*)b.shadow)[p.m.index + i] : i)) * 32, 4, 3, e); }
            fwrite(f->clip, 4, 16, e); fclose(e);
        }
    }
    static int files; if (files < 12 && (area[1] > 1000 || (area[0] > 3000 && files < 4))) { ++files; for (int i = 0; i < 2; ++i) { char n[300]; snprintf(n, sizeof n, "still-%u-%d.raw", b.frame, i); for (uint32_t k = 0; k < w * h; ++k) if (moved[i][k]) sheet[i][k] = moved[i][k] & 2 ? 0xFFFFFFFF : 0xFF000000; if (FILE* e = shot_open(n)) { fwrite(sheet[i].data(), 4, w * h, e); fclose(e); } } }
}
static const bool watching = number("BLOCK_WATCH", 0) > 1; // 2 = also without block and city
static IDirect3DDevice9* device_seen;
static void hole_picture(const char* name) { static uint32_t n, last; if (!device_seen || n >= 12 || b.frame < last + 30) return; last = b.frame; ++n; IDirect3DSurface9* s = nullptr; if (FAILED(device_seen->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &s)) || !s) return; D3DSURFACE_DESC d; s->GetDesc(&d); const usm_targets t{sizeof t, device_seen, s, nullptr}; save_picture(&t, name, b.frame, d); s->Release(); }
static void world(const usm_frame* f, const usm_targets* t) { world_(f, t); if (g.ok && b.wanted && !f->more) still(f, t); if (g.ok && (b.wanted || ci.on || watching) && !f->more) { where_now(f); if (b.wanted) blink(t); device_seen = t->device; } }

static void present(uint32_t)
{
    if (g.ok && device_seen && (b.wanted || ci.on || watching)) { IDirect3DSurface9* s = nullptr; if (SUCCEEDED(device_seen->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &s)) && s) { const usm_targets t{sizeof t, device_seen, s, nullptr}; watch(&t); s->Release(); } }  // the finished picture, also when no moment came
    city_present(g.ok && ci.on ? device_made : nullptr); if (g.ok && ci.on) city_early(device_made);
    block_present();
    const double now = ms(), th = thread_ms(), pr = process_ms();
    static int skip = 30, count; static double begin;
    if (!g.ok || !placed) { last_present = now; last_thread = th; last_process = pr; skip = 30; begin = now; return; }
    if (skip > 0) --skip;
    else { auto& q = sums[in_mode]; q.frame += now - last_present; q.thread += th - last_thread; q.process += pr - last_process; q.flush += cost[0]; q.record += cost[1]; q.submit += cost[2]; ++q.n; }
    last_present = now; last_thread = th; last_process = pr; cost[0] = cost[1] = cost[2] = 0;
    if (ab && ++count % ab == 0) { mode = mode == 0 ? 2 : mode - 1; skip = 20; }
    if (now - begin > 20000) {
        begin = now;
        static const char* const NAMES[3] = {"nothing", "flush only", "bridge"};
        for (int i = 0; i < 3; ++i) if (auto& q = sums[i]; q.n) {
            say("COST %-10s %6d pictures: %.3f ms a picture, game thread %.3f, process %.3f CPU | flush %.3f record %.3f submit %.3f | GPU %.4f", NAMES[i], q.n, q.frame / q.n, q.thread / q.n,
                q.process / q.n, q.flush / q.n, q.record / q.n, q.submit / q.n, q.gpu / q.n);
            if (!ab) q = {};
        }
        if (lay_n) { say("LAY %.4f ms of the picture card for laying over once, %d times", lay_ms / lay_n, lay_n); lay_ms = lay_n = 0; }
        if (seq_seen) say("NUMBERS: %u read back, %u wrong", seq_seen, seq_wrong);
        if (waited) say("LAYERS waited for %u times", waited);
        block_report(); city_report();
    }
}

EXPORT const usm_native* usm_native_start(const usm_host* h)
{
    if (h->api != USM_NATIVE_API) return nullptr;
    host = h; want_cube = number("BRIDGE_CUBE", 1); want_external = number("BRIDGE_THREAD", 1); ab = number("BRIDGE_AB", 0); merging = number("BRIDGE_MERGE", 0); mode = number("BRIDGE_MODE", 2);
    static usm_native n{sizeof(usm_native), USM_NATIVE_API, device, reset, world, present, block_wanted() ? block_take : nullptr, nullptr, city_wanted() ? city_mesh : nullptr, ci.on ? city_passes : nullptr, ci.on ? city_far : nullptr};
    return &n;
}
