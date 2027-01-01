#include "vk.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#define X(n) PFN_##n n;
VK_FUNCS(X)
#undef X
void (*fatal)(const char*) = [](const char* t) { printf("%s\n", t); fflush(stdout); exit(3); };
void vkcheck(VkResult r, const char* w) { if (r != VK_SUCCESS && r != VK_SUBOPTIMAL_KHR) { char b_[200]; snprintf(b_, 200, "Vulkan: %s failed (%d)", w, r); fatal(b_); } }
#define CK(x) vkcheck(x, #x)
enum { MAXTEX = 12000, MAXUAV = 256 };

void Gpu::init(bool window) {
    HMODULE l = LoadLibraryA("vulkan-1.dll"); auto gi = (PFN_vkGetInstanceProcAddr)GetProcAddress(l, "vkGetInstanceProcAddr"); vkCreateInstance = (PFN_vkCreateInstance)gi(0, "vkCreateInstance");
    VkApplicationInfo ai{VK_STRUCTURE_TYPE_APPLICATION_INFO, 0, "usm ultra viewer", 1, 0, 0, VK_API_VERSION_1_3}; std::vector<const char*> ie; if (window) ie = {"VK_KHR_surface", "VK_KHR_win32_surface"};
    VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, 0, 0, &ai, 0, 0, (uint32_t)ie.size(), ie.data()}; CK(vkCreateInstance(&ci, 0, &inst));
#define X(n) if (std::string(#n) != "vkCreateInstance") n = (PFN_##n)gi(inst, #n);
    VK_FUNCS(X)
#undef X
    uint32_t n = 8; VkPhysicalDevice p[8]; vkEnumeratePhysicalDevices(inst, &n, p); pd = p[0];
    for (uint32_t i = 0; i < n; i++) { VkPhysicalDeviceProperties2 pr{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2}; vkGetPhysicalDeviceProperties2(p[i], &pr); if (pr.properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) { pd = p[i]; break; } }
    VkPhysicalDeviceProperties2 pr{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2}; vkGetPhysicalDeviceProperties2(pd, &pr); name = pr.properties.deviceName; ts_period = pr.properties.limits.timestampPeriod;
    vkGetPhysicalDeviceMemoryProperties(pd, &mp); n = 16; VkQueueFamilyProperties qp_[16]; vkGetPhysicalDeviceQueueFamilyProperties(pd, &n, qp_); qf = 0; for (uint32_t i = 0; i < n; i++) if (qp_[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) { qf = i; break; }
    float pri = 0.5f; VkDeviceQueueCreateInfo qc{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, 0, 0, qf, 1, &pri};
    VkPhysicalDeviceVulkan13Features f3{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES}; f3.dynamicRendering = f3.synchronization2 = f3.shaderDemoteToHelperInvocation = 1;
    VkPhysicalDeviceVulkan12Features f2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, &f3}; f2.descriptorIndexing = f2.runtimeDescriptorArray = f2.descriptorBindingPartiallyBound = f2.descriptorBindingSampledImageUpdateAfterBind = f2.shaderSampledImageArrayNonUniformIndexing = f2.scalarBlockLayout = f2.bufferDeviceAddress = f2.drawIndirectCount = 1;
    VkPhysicalDeviceFeatures2 f{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &f2}; f.features.shaderClipDistance = f.features.samplerAnisotropy = f.features.multiDrawIndirect = f.features.drawIndirectFirstInstance = f.features.textureCompressionBC = f.features.independentBlend = f.features.depthClamp = f.features.shaderInt64 = f.features.fragmentStoresAndAtomics = f.features.shaderSampledImageArrayDynamicIndexing = 1;
    std::vector<const char*> de; if (window) de.push_back("VK_KHR_swapchain");
    VkDeviceCreateInfo dc{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &f, 0, 1, &qc, 0, 0, (uint32_t)de.size(), de.data()}; CK(vkCreateDevice(pd, &dc, 0, &dev)); vkGetDeviceQueue(dev, qf, 0, &q); common();
}
void Gpu::init(VkInstance i, VkPhysicalDevice p, VkDevice d, VkQueue q_, uint32_t family, std::function<void(bool)> l) {
    auto gi = (PFN_vkGetInstanceProcAddr)GetProcAddress(LoadLibraryA("vulkan-1.dll"), "vkGetInstanceProcAddr");
    inst = i; pd = p; dev = d; q = q_; qf = family; lock = l; foreign = true;
#define X(n) if (std::string(#n) != "vkCreateInstance") n = (PFN_##n)gi(inst, #n);
    VK_FUNCS(X)
#undef X
    VkPhysicalDeviceProperties2 pr{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2}; vkGetPhysicalDeviceProperties2(pd, &pr); name = pr.properties.deviceName; ts_period = pr.properties.limits.timestampPeriod; vkGetPhysicalDeviceMemoryProperties(pd, &mp); common();
}
void Gpu::submit(uint32_t n, const VkCommandBuffer* c, VkFence f) { VkSubmitInfo s{VK_STRUCTURE_TYPE_SUBMIT_INFO, 0, 0, 0, 0, n, c}; if (lock) lock(true); VkResult r = vkQueueSubmit(q, 1, &s, f); if (lock) lock(false); CK(r); }
void Gpu::ring(Buf& b, uint64_t size) { uint64_t st = (size + 255) & ~255ull; b = buffer(st * 2, true); b.p0 = (char*)b.p; b.a0 = b.a; b.step = st; b.p = b.p0 + slot * st; b.a = b.a0 + slot * st; if (std::find(rings.begin(), rings.end(), &b) == rings.end()) rings.push_back(&b); }
void Gpu::turn() { slot ^= 1; for (auto* b : rings) b->p = b->p0 + slot * b->step, b->a = b->a0 + slot * b->step; }
void Gpu::common() {
    VkCommandPoolCreateInfo pc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, 0, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, qf}; CK(vkCreateCommandPool(dev, &pc, 0, &pool));
    // 0 textures, 1 images to write, 2 volumes, 3 cubes, 4..7 samplers (repeat, clamp, nearest, shadow), 8 volumes to write
    VkSampler s[4]; for (int i = 0; i < 4; i++) { VkSamplerCreateInfo sc{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO}; bool lin = i != 2; sc.magFilter = sc.minFilter = lin ? VK_FILTER_LINEAR : VK_FILTER_NEAREST; sc.mipmapMode = lin ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST; sc.addressModeU = sc.addressModeV = sc.addressModeW = i == 0 ? VK_SAMPLER_ADDRESS_MODE_REPEAT : VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE; sc.maxLod = 16; if (i == 0) { sc.anisotropyEnable = 1; sc.maxAnisotropy = 8; } if (i == 3) { sc.compareEnable = 1; sc.compareOp = VK_COMPARE_OP_GREATER_OR_EQUAL; sc.addressModeU = sc.addressModeV = sc.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER; sc.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK; } CK(vkCreateSampler(dev, &sc, 0, &s[i])); samplers[i] = s[i]; }
    VkShaderStageFlags all = VK_SHADER_STAGE_ALL;
    VkDescriptorSetLayoutBinding b[] = {{0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, MAXTEX, all}, {1, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, MAXUAV, all}, {2, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 32, all}, {3, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 16, all}, {4, VK_DESCRIPTOR_TYPE_SAMPLER, 1, all, &s[0]}, {5, VK_DESCRIPTOR_TYPE_SAMPLER, 1, all, &s[1]}, {6, VK_DESCRIPTOR_TYPE_SAMPLER, 1, all, &s[2]}, {7, VK_DESCRIPTOR_TYPE_SAMPLER, 1, all, &s[3]}, {8, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 32, all}};
    VkDescriptorBindingFlags bf[9]; for (auto& x : bf) x = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT; for (int i = 4; i < 8; i++) bf[i] = 0; bf[1] = bf[8] = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT; /* images to write are all made before the first picture */
    VkDescriptorSetLayoutBindingFlagsCreateInfo bi{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO, 0, 9, bf}; VkDescriptorSetLayoutCreateInfo lc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, &bi, VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT, 9, b}; CK(vkCreateDescriptorSetLayout(dev, &lc, 0, &dsl));
    VkDescriptorPoolSize ps[] = {{VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, MAXTEX + 48}, {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, MAXUAV + 32}, {VK_DESCRIPTOR_TYPE_SAMPLER, 4}}; VkDescriptorPoolCreateInfo dpc{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, 0, VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT, 1, 3, ps}; CK(vkCreateDescriptorPool(dev, &dpc, 0, &dp));
    VkDescriptorSetAllocateInfo da{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, 0, dp, 1, &dsl}; CK(vkAllocateDescriptorSets(dev, &da, &ds));
    VkPushConstantRange r{all, 0, 128}; VkPipelineLayoutCreateInfo pi{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, 0, 0, 1, &dsl, 1, &r}; CK(vkCreatePipelineLayout(dev, &pi, 0, &pl));
    VkQueryPoolCreateInfo qi{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, 0, 0, VK_QUERY_TYPE_TIMESTAMP, 512}; CK(vkCreateQueryPool(dev, &qi, 0, &qp));
}
static uint32_t memtype(Gpu& g, uint32_t bits, VkMemoryPropertyFlags want) { for (uint32_t i = 0; i < g.mp.memoryTypeCount; i++) if ((bits >> i & 1) && (g.mp.memoryTypes[i].propertyFlags & want) == want) return i; fatal("no memory type"); return 0; }
Buf Gpu::buffer(uint64_t size, bool host, const void* data) {
    Buf r; r.size = size; VkBufferCreateInfo c{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, 0, 0, size, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT}; CK(vkCreateBuffer(dev, &c, 0, &r.b)); madeB.push_back(r.b);
    VkMemoryRequirements q_; vkGetBufferMemoryRequirements(dev, r.b, &q_); VkMemoryAllocateFlagsInfo fl{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO, 0, VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT};
    VkMemoryPropertyFlags want = host ? VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT : VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    uint32_t mt = memtype(*this, q_.memoryTypeBits, want); if (host) for (uint32_t i = 0; i < mp.memoryTypeCount; i++) if ((q_.memoryTypeBits >> i & 1) && (mp.memoryTypes[i].propertyFlags & (want | VK_MEMORY_PROPERTY_HOST_CACHED_BIT)) == (want | VK_MEMORY_PROPERTY_HOST_CACHED_BIT)) { mt = i; break; }
    VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, &fl, q_.size, mt}; CK(vkAllocateMemory(dev, &a, 0, &r.m)); madeM.push_back(r.m); CK(vkBindBufferMemory(dev, r.b, r.m, 0));
    VkBufferDeviceAddressInfo bi{VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, 0, r.b}; r.a = vkGetBufferDeviceAddress(dev, &bi); if (host) CK(vkMapMemory(dev, r.m, 0, size, 0, &r.p)); else bytes += q_.size;
    if (data) { if (host) memcpy(r.p, data, size); else { Buf s = buffer(size, true, data); once([&](VkCommandBuffer cb) { VkBufferCopy bc{0, 0, size}; vkCmdCopyBuffer(cb, s.b, r.b, 1, &bc); }); free(s); } }
    return r;
}
template <class T> static void gone(std::vector<T>& v, T x) { for (size_t i = v.size(); i-- > 0;) if (v[i] == x) { v[i] = v.back(); v.pop_back(); return; } }
void Gpu::free(Buf& b) { gone(madeB, b.b); gone(madeM, b.m); vkDestroyBuffer(dev, b.b, 0); vkFreeMemory(dev, b.m, 0); b = {}; }
Img Gpu::image(VkFormat f, uint32_t w, uint32_t h, uint32_t mips, uint32_t layers, uint32_t d, bool cube) {
    Img r; r.f = f; r.w = w; r.h = h; r.d = d; r.mips = mips; r.layers = layers; bool depth = f == VK_FORMAT_D32_SFLOAT, bc = f >= VK_FORMAT_BC1_RGB_UNORM_BLOCK && f <= VK_FORMAT_BC7_SRGB_BLOCK, plain = bc || f == VK_FORMAT_B8G8R8A8_UNORM;
    VkImageUsageFlags u = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT; bool st = !plain && !depth && !loaded; if (depth) u |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT; else if (st) u |= VK_IMAGE_USAGE_STORAGE_BIT | (d == 1 ? VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT : 0);
    if ((d > 1 ? n3d >= 32 : cube ? ncube >= 16 : false) || (d == 1 && nuav + (cube ? mips * 6 : st ? mips : 0) > MAXUAV)) fatal("no place left for an image to write"); /* never beyond the end of the table */
    VkImageCreateInfo c{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, 0, cube ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0u, d > 1 ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D, f, {w, h, d}, mips, layers, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_TILING_OPTIMAL, u}; CK(vkCreateImage(dev, &c, 0, &r.i)); madeI.push_back(r.i);
    VkMemoryRequirements q_; vkGetImageMemoryRequirements(dev, r.i, &q_); VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, 0, q_.size, memtype(*this, q_.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)};
    // textures share blocks of 64 MB (thousands of allocations are not allowed)
    bytes += q_.size;
    if (plain && !alone && q_.size < 16 << 20) { uint32_t t = a.memoryTypeIndex; off[t] = (off[t] + q_.alignment - 1) / q_.alignment * q_.alignment; if (!blk[t] || off[t] + q_.size > 64 << 20) { a.allocationSize = 64 << 20; CK(vkAllocateMemory(dev, &a, 0, &blk[t])); madeM.push_back(blk[t]); off[t] = 0; } CK(vkBindImageMemory(dev, r.i, blk[t], off[t])); off[t] += q_.size; }
    else { CK(vkAllocateMemory(dev, &a, 0, &r.m)); madeM.push_back(r.m); CK(vkBindImageMemory(dev, r.i, r.m, 0)); }
    VkImageAspectFlags as = depth ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT; auto view = [&](VkImageViewType t, uint32_t m0, uint32_t mn, uint32_t l0, uint32_t ln) { VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, 0, 0, r.i, t, f, {}, {as, m0, mn, l0, ln}}; VkImageView x; CK(vkCreateImageView(dev, &v, 0, &x)); madeV.push_back(x); r.v.push_back(x); return x; };
    auto put = [&](int bind_, int idx, VkDescriptorType t, VkImageView v) { VkDescriptorImageInfo ii{0, v, VK_IMAGE_LAYOUT_GENERAL}; VkWriteDescriptorSet ws{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, ds, (uint32_t)bind_, (uint32_t)idx, 1, t, &ii}; vkUpdateDescriptorSets(dev, 1, &ws, 0, 0); };
    VkImageView v = view(d > 1 ? VK_IMAGE_VIEW_TYPE_3D : cube ? VK_IMAGE_VIEW_TYPE_CUBE : VK_IMAGE_VIEW_TYPE_2D, 0, mips, 0, layers);
    if (d > 1) { r.tex = n3d++; put(2, r.tex, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, v); r.uav.push_back(r.tex); put(8, r.tex, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, v); }
    else if (cube) { r.tex = ncube++; put(3, r.tex, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, v); for (uint32_t m = 0; m < mips; m++) for (uint32_t l2 = 0; l2 < 6; l2++) { VkImageView x = view(VK_IMAGE_VIEW_TYPE_2D, m, 1, l2, 1); r.uav.push_back(nuav); put(1, nuav++, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, x); } }
    else if (!(alone && !spare.empty()) && ntex >= MAXTEX) { static int told = 0; if (!told++) printf("no place left for more pictures\n"); r.tex = -1; } /* what wears it is drawn without */
    else { if (alone && !spare.empty()) r.tex = spare.back(), spare.pop_back(); else r.tex = ntex++; put(0, r.tex, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, v); if (st) for (uint32_t m = 0; m < mips; m++) { VkImageView x = mips == 1 ? v : view(VK_IMAGE_VIEW_TYPE_2D, m, 1, 0, 1); int n_ = nuav; if (alone && !spareUav.empty()) n_ = spareUav.back(), spareUav.pop_back(); else nuav++; r.uav.push_back(n_); put(1, n_, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, x); } }
    if (!plain && !(loaded && noWait)) /* else upload() follows and does it */ once([&](VkCommandBuffer cb) { VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2, 0, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, 0, 0, r.i, {as, 0, mips, 0, layers}}; VkDependencyInfo di{VK_STRUCTURE_TYPE_DEPENDENCY_INFO, 0, 0, 0, 0, 0, 0, 1, &b}; vkCmdPipelineBarrier2(cb, &di); });
    return r;
}
void Gpu::free(Img& i) { gone(madeI, i.i); if (i.m) gone(madeM, i.m); for (auto x : i.v) gone(madeV, x); for (auto v : i.v) vkDestroyImageView(dev, v, 0); vkDestroyImage(dev, i.i, 0); if (i.m) vkFreeMemory(dev, i.m, 0); i = {}; }
void Gpu::upload(Img& i, const void* data, uint64_t size, const std::vector<uint64_t>& off, uint32_t layer) { opening.sent += size;
    Buf s = buffer(size, true, data); copy(s, [from = s.b, i = i.i, w = i.w, h = i.h, mips = i.mips, off, layer](VkCommandBuffer c) {
        VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2, 0, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, 0, 0, i, {VK_IMAGE_ASPECT_COLOR_BIT, 0, mips, layer, 1}}; VkDependencyInfo di{VK_STRUCTURE_TYPE_DEPENDENCY_INFO, 0, 0, 0, 0, 0, 0, 1, &b}; vkCmdPipelineBarrier2(c, &di);
        std::vector<VkBufferImageCopy> r; for (uint32_t m = 0; m < mips; m++) r.push_back({off[m], 0, 0, {VK_IMAGE_ASPECT_COLOR_BIT, m, layer, 1}, {}, {std::max(1u, w >> m), std::max(1u, h >> m), 1}}); vkCmdCopyBufferToImage(c, from, i, VK_IMAGE_LAYOUT_GENERAL, (uint32_t)r.size(), r.data()); });
}
void Gpu::flush(VkCommandBuffer c) { noWait = false; if (copies.empty()) return; for (auto& x : copies) x.f(c), spent[slot].push_back(x.from); copies.clear(); barrier(c); }
void Gpu::once(std::function<void(VkCommandBuffer)> f) {
    LARGE_INTEGER t0_, t1_, hz_; QueryPerformanceFrequency(&hz_); QueryPerformanceCounter(&t0_);
    VkCommandBuffer& c = oc; VkFence& fe = of_; if (!c) { VkCommandBufferAllocateInfo a{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, 0, pool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1}; CK(vkAllocateCommandBuffers(dev, &a, &c)); VkFenceCreateInfo fc{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO}; CK(vkCreateFence(dev, &fc, 0, &fe)); madeF.push_back(fe); }
    VkCommandBufferBeginInfo b{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, 0, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT}; CK(vkBeginCommandBuffer(c, &b)); f(c); CK(vkEndCommandBuffer(c)); submit(1, &c, fe); CK(vkWaitForFences(dev, 1, &fe, 1, ~0ull)); vkResetFences(dev, 1, &fe); vkResetCommandBuffer(c, 0); QueryPerformanceCounter(&t1_); opening.sending += (t1_.QuadPart - t0_.QuadPart) * 1000000 / hz_.QuadPart;
}
static VkShaderModule mod(Gpu& g, const std::string& n) { FILE* h = fopen(usm_over(g.root + "spv/" + n + ".spv").c_str(), "rb"); if (!h) { fatal(("no shader " + n).c_str()); } fseek(h, 0, SEEK_END); std::vector<uint32_t> v(ftell(h) / 4); fseek(h, 0, SEEK_SET); fread(v.data(), 4, v.size(), h); fclose(h); VkShaderModuleCreateInfo c{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, 0, 0, v.size() * 4, v.data()}; VkShaderModule m; CK(vkCreateShaderModule(g.dev, &c, 0, &m)); return m; }
VkPipeline Gpu::compute_(const std::string& n, VkPipelineCache k, bool& hit) { VkPipelineCreationFeedback fb{}; VkPipelineCreationFeedbackCreateInfo fi{VK_STRUCTURE_TYPE_PIPELINE_CREATION_FEEDBACK_CREATE_INFO, 0, &fb, 0, 0}; VkComputePipelineCreateInfo c{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, &fi}; c.stage = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, 0, 0, VK_SHADER_STAGE_COMPUTE_BIT, mod(*this, n), "main"}; c.layout = pl; c.flags = VK_PIPELINE_CREATE_DISPATCH_BASE_BIT; VkPipeline p; CK(vkCreateComputePipelines(dev, k, 1, &c, 0, &p)); hit = (fb.flags & VK_PIPELINE_CREATION_FEEDBACK_VALID_BIT) && (fb.flags & VK_PIPELINE_CREATION_FEEDBACK_APPLICATION_PIPELINE_CACHE_HIT_BIT); vkDestroyShaderModule(dev, c.stage.module, 0); return p; }
VkPipeline Gpu::graphics_(const GP& g, VkPipelineCache k, bool& hit) { VkPipelineCreationFeedback fb{}; VkPipelineCreationFeedbackCreateInfo fi{VK_STRUCTURE_TYPE_PIPELINE_CREATION_FEEDBACK_CREATE_INFO, 0, &fb, 0, 0}; 
    VkPipelineShaderStageCreateInfo st[2]; int ns = 0; st[ns++] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, 0, 0, VK_SHADER_STAGE_VERTEX_BIT, mod(*this, g.vs), "main"}; if (!g.fs.empty()) st[ns++] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, 0, 0, VK_SHADER_STAGE_FRAGMENT_BIT, mod(*this, g.fs), "main"};
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO}; VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, 0, 0, g.topo}; VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, 0, 0, 1, 0, 1, 0};
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO}; rs.polygonMode = VK_POLYGON_MODE_FILL; rs.lineWidth = 1; rs.depthClampEnable = g.clampz; rs.depthBiasEnable = 1; VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, 0, 0, VK_SAMPLE_COUNT_1_BIT};
    VkPipelineDepthStencilStateCreateInfo dss{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO}; dss.depthTestEnable = g.depth != VK_FORMAT_UNDEFINED; dss.depthWriteEnable = g.write; dss.depthCompareOp = g.op;
    std::vector<VkPipelineColorBlendAttachmentState> cb(g.color.size()); for (auto& x : cb) { x = {}; x.colorWriteMask = g.wmask >> (&x - cb.data()) & 1 ? 15 : 0; if (g.blend) { x.blendEnable = 1; x.srcColorBlendFactor = g.mul ? VK_BLEND_FACTOR_DST_COLOR : VK_BLEND_FACTOR_ONE; x.dstColorBlendFactor = g.mul ? VK_BLEND_FACTOR_ZERO : g.add ? VK_BLEND_FACTOR_ONE : VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; x.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO; x.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE; } }
    VkPipelineColorBlendStateCreateInfo bs{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, 0, 0, 0, VK_LOGIC_OP_COPY, (uint32_t)cb.size(), cb.data()}; VkDynamicState dy[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_DEPTH_BIAS, VK_DYNAMIC_STATE_CULL_MODE, VK_DYNAMIC_STATE_FRONT_FACE}; VkPipelineDynamicStateCreateInfo di{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, 0, 0, 5, dy};
    VkPipelineRenderingCreateInfo rc{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, &fi, 0, (uint32_t)g.color.size(), g.color.data(), g.depth}; VkGraphicsPipelineCreateInfo c{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &rc, 0, (uint32_t)ns, st, &vi, &ia, 0, &vp, &rs, &ms, &dss, &bs, &di, pl}; VkPipeline p; CK(vkCreateGraphicsPipelines(dev, k, 1, &c, 0, &p)); hit = (fb.flags & VK_PIPELINE_CREATION_FEEDBACK_VALID_BIT) && (fb.flags & VK_PIPELINE_CREATION_FEEDBACK_APPLICATION_PIPELINE_CACHE_HIT_BIT); for (int i = 0; i < ns; i++) vkDestroyShaderModule(dev, st[i].module, 0); return p;
}
void Gpu::bind(VkCommandBuffer c) { vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pl, 0, 1, &ds, 0, 0); vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &ds, 0, 0); }
void Gpu::barrier(VkCommandBuffer c) { VkMemoryBarrier2 m{VK_STRUCTURE_TYPE_MEMORY_BARRIER_2, 0, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT}; VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO, 0, 0, 1, &m}; vkCmdPipelineBarrier2(c, &d); }

void Gpu::close() {
    if (!dev) return; unpipe(); for (auto x : madeP) vkDestroyPipeline(dev, x, 0); for (auto x : madeV) vkDestroyImageView(dev, x, 0); for (auto x : madeI) vkDestroyImage(dev, x, 0); for (auto x : madeB) vkDestroyBuffer(dev, x, 0); for (auto x : madeM) vkFreeMemory(dev, x, 0); for (auto x : madeF) vkDestroyFence(dev, x, 0);
    vkDestroyCommandPool(dev, pool, 0); vkDestroyDescriptorPool(dev, dp, 0); vkDestroyPipelineLayout(dev, pl, 0); vkDestroyDescriptorSetLayout(dev, dsl, 0); vkDestroyQueryPool(dev, qp, 0); for (auto x : samplers) vkDestroySampler(dev, x, 0); dev = 0;
}
