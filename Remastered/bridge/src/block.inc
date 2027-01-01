// Step 3: the fixed parts of the city around one place are drawn natively, with the corners and textures of the game.
// BLOCK = "x z radius" (or "hero radius": around the hero of the first picture), BLOCK_OVER=1: on top of the game's own drawing instead of in place of it,
// BLOCK_EACH=1 (with BLOCK_COMPARE): only one part a compared picture, the next one each time; names the parts that differ
// BLOCK_TINT=1: coloured, BLOCK_COMPARE=N: every N pictures the picture before and after ours is read back and compared (with BLOCK_OVER)
#include <unordered_map>
#include <map>
#include <algorithm>
#include <tuple>
#include <string>
#include <math.h>
struct mesh { IDirect3DVertexBuffer9* vb; uint32_t at, bytes, born; uint32_t vertex, index, count, seen, sum, isum, last; uint32_t stride; float center[3]; bool strip, indexed, ready; };
struct placed_t; struct part { mesh m; const placed_t* own; float push[36]; uint32_t cull; float bias, slope; IDirect3DBaseTexture9* tex[4]; VkSampler sampler[4]; VkImage image[4]; VkFormat format[4]; VkImageLayout layout[4]; uint32_t mips[4]; };
struct mesh_key { const void *vb, *ib; uint32_t start, count; int32_t base; bool operator==(const mesh_key& o) const { return vb == o.vb && ib == o.ib && start == o.start && count == o.count && base == o.base; } };
struct mesh_hash { size_t operator()(const mesh_key& k) const { return (size_t)k.vb * 31 ^ (size_t)k.ib * 17 ^ k.start * 2654435761u ^ (size_t)k.count << 20 ^ (uint32_t)k.base; } };
enum { PLAIN = 1, BUILDING = 2, LAMPS = 3, TWO = 16, KIND = 19, MOVED = 4, COLOURED = 8, TWICE = 4 };  // MOVED: texture place + c5, COLOURED: all three colours of the corner instead of the first one; TWICE (pixel shader): twice as bright
static struct {
    float x, z, r; bool wanted, hero, set, over, tint; int compare;
    VkPipelineLayout layout; VkPipeline pipe; VkDescriptorSetLayout set_layout; VkBuffer buffer; VkDeviceMemory memory; uint8_t *map, *shadow;  // shadow: the same in ordinary memory, reading from the memory of the card is slow
    uint32_t used;
    std::unordered_map<mesh_key, mesh, mesh_hash> meshes; std::unordered_map<uint64_t, VkSampler> samplers; std::unordered_map<const void*, int> vs, ps;
    std::vector<part> now, in_slot[SLOTS], whole; double inverse[4][4]; uint32_t frame; IDirect3DSurface9 *before, *read[2];
    uint32_t taken, changed, refused[8], pictures; double cpu; bool full;
} b;
static uint32_t duel_until, still_n; static int still_plain; static uint32_t swap_n, blink_on, by_id, swap_layers, piece_n, layer_new; static uint32_t bad_until; static bool comparing, each; static uint32_t each_at, each_want; static part each_part;
constexpr uint32_t ARENA = 224u << 20;

static bool block_wanted()
{
    const char* p = getenv("BLOCK"); if (!p || !*p) return false;
    swap_n = (uint32_t)number("BLOCK_SWAP", 0); blink_on = (uint32_t)number("BLOCK_BLINK", 0); by_id = (uint32_t)number("BLOCK_ID", 0); still_n = (uint32_t)number("BLOCK_STILL", 0); swap_layers = (uint32_t)number("BLOCK_SWAP_LAYERS", 0); b.over = number("BLOCK_OVER", 0); b.tint = number("BLOCK_TINT", 0); b.compare = number("BLOCK_COMPARE", 0); each = number("BLOCK_EACH", 0);
    if (sscanf(p, "hero %f", &b.r) == 1) b.hero = true; else if (sscanf(p, "%f %f %f", &b.x, &b.z, &b.r) != 3) return false; else b.set = true;
    return b.wanted = true;
}
// Depth bias (posters, dirt and marks of the road lie on the walls with it): the size of its step differs from card to card, so it is asked for and set exactly as DXVK does
static struct { PFN_vkCmdSetDepthBias2EXT set; VkDepthBiasRepresentationInfoEXT as; bool plain; } bias_way;
static void bias_device()
{
    bias_way = {}; bias_way.as = {VK_STRUCTURE_TYPE_DEPTH_BIAS_REPRESENTATION_INFO_EXT};
    auto ask = (PFN_vkGetPhysicalDeviceFeatures2)vkGetInstanceProcAddr_(g.instance, "vkGetPhysicalDeviceFeatures2");
    VkPhysicalDeviceDepthBiasControlFeaturesEXT c{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_BIAS_CONTROL_FEATURES_EXT}; VkPhysicalDeviceFeatures2 f{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &c}; if (ask) ask(g.physical, &f);
    if (c.depthBiasControl) {
        bias_way.set = (PFN_vkCmdSetDepthBias2EXT)vkGetDeviceProcAddr(g.device, "vkCmdSetDepthBias2EXT"); bias_way.as.depthBiasExact = c.depthBiasExact;
        if (c.floatRepresentation) { bias_way.as.depthBiasRepresentation = VK_DEPTH_BIAS_REPRESENTATION_FLOAT_EXT; bias_way.plain = true; } else if (c.leastRepresentableValueForceUnormRepresentation) bias_way.as.depthBiasRepresentation = VK_DEPTH_BIAS_REPRESENTATION_LEAST_REPRESENTABLE_VALUE_FORCE_UNORM_EXT;
    }
    say("block: depth bias control %d, exact %d, as a number %d, function %s", c.depthBiasControl, c.depthBiasExact, c.floatRepresentation, bias_way.set ? "yes" : "no");
}
static void bias_to(VkCommandBuffer cmd, float bias, float slope)
{
    if (!bias_way.set) bias_way.plain = false;
    if (!bias_way.plain) { static uint32_t vendor; if (!vendor) { VkPhysicalDeviceProperties p; vkGetPhysicalDeviceProperties(g.physical, &p); vendor = p.vendorID; } const bool ex = bias_way.set && bias_way.as.depthBiasExact, un = bias_way.as.depthBiasRepresentation == VK_DEPTH_BIAS_REPRESENTATION_LEAST_REPRESENTABLE_VALUE_FORCE_UNORM_EXT; bias *= g.depth == VK_FORMAT_D24_UNORM_S8_UINT ? (vendor == 0x10de && !ex ? 8388608.0f : 16777216.0f) : un ? 16777216.0f : 8388608.0f; }
    if (!bias_way.set) { vkCmdSetDepthBias(cmd, bias, 0, slope); return; }
    VkDepthBiasInfoEXT i{VK_STRUCTURE_TYPE_DEPTH_BIAS_INFO_EXT, &bias_way.as}; i.depthBiasConstantFactor = bias; i.depthBiasSlopeFactor = slope; bias_way.set(cmd, &i);
}
static void layers_drop(); static bool block_device()
{
    if (!b.wanted) return true;
    bias_device(); layers_drop(); b.meshes.clear(); b.samplers.clear(); b.vs.clear(); b.ps.clear(); b.now.clear(); for (auto& s : b.in_slot) s.clear(); b.used = 0; b.pipe = VK_NULL_HANDLE; b.before = b.read[0] = b.read[1] = nullptr;
    VkDescriptorSetLayoutBinding bi[1] = {{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 4, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}};
    VkDescriptorSetLayoutCreateInfo sl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO}; sl.bindingCount = 1; sl.pBindings = bi;
    if (!good(vkCreateDescriptorSetLayout(g.device, &sl, nullptr, &b.set_layout), "set layout")) return false;
    VkPushConstantRange pc{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 144};
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO}; pl.pushConstantRangeCount = 1; pl.pPushConstantRanges = &pc; pl.setLayoutCount = 1; pl.pSetLayouts = &b.set_layout;
    VkBufferCreateInfo bc{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bc.size = ARENA; bc.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
    if (!good(vkCreatePipelineLayout(g.device, &pl, nullptr, &b.layout), "layout") || !good(vkCreateBuffer(g.device, &bc, nullptr, &b.buffer), "buffer")) return false;
    VkMemoryRequirements rq; vkGetBufferMemoryRequirements(g.device, b.buffer, &rq); VkPhysicalDeviceMemoryProperties mp; vkGetPhysicalDeviceMemoryProperties(g.physical, &mp);
    int best = -1, plain = -1;
    for (uint32_t i = 0; i < mp.memoryTypeCount; ++i) {
        const auto f = mp.memoryTypes[i].propertyFlags; constexpr auto HC = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        if (!(rq.memoryTypeBits >> i & 1) || (f & HC) != HC) continue;
        if (plain < 0) plain = (int)i;
        if (best < 0 && (f & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) && mp.memoryHeaps[mp.memoryTypes[i].heapIndex].size > (1ull << 30)) best = (int)i;
    }
    VkMemoryAllocateInfo ma{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO}; ma.allocationSize = rq.size; ma.memoryTypeIndex = (uint32_t)(best >= 0 ? best : plain);
    if (!good(vkAllocateMemory(g.device, &ma, nullptr, &b.memory), "memory") || !good(vkBindBufferMemory(g.device, b.buffer, b.memory, 0), "bind") || !good(vkMapMemory(g.device, b.memory, 0, VK_WHOLE_SIZE, 0, (void**)&b.map), "map")) return false;
    for (auto& s : g.s) {
        VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 32768}; VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO}; dp.maxSets = 8192; dp.poolSizeCount = 1; dp.pPoolSizes = &ps;
        if (!good(vkCreateDescriptorPool(g.device, &dp, nullptr, &s.sets), "descriptor pool")) return false;
    }
    if (!b.shadow) b.shadow = (uint8_t*)malloc(ARENA);
    say("block: corners in %s memory", best >= 0 ? "graphics" : "main"); return true;
}
static void block_pipeline()
{
    if (!b.wanted) return;
    if (b.pipe) vkDestroyPipeline(g.device, b.pipe, nullptr);
    const VkVertexInputBindingDescription vb{0, 32, VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription at[4] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0}, {1, 0, VK_FORMAT_R32G32_SFLOAT, 12}, {2, 0, VK_FORMAT_B8G8R8A8_UNORM, 20}, {3, 0, VK_FORMAT_R32G32_SFLOAT, 24}};
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO}; vi.vertexBindingDescriptionCount = 1; vi.pVertexBindingDescriptions = &vb; vi.vertexAttributeDescriptionCount = 4; vi.pVertexAttributeDescriptions = at;
    b.pipe = pipeline(b.layout, block_vert, sizeof block_vert, block_frag, sizeof block_frag, &vi, VK_CULL_MODE_NONE);
}
static void layers_drop(); static void blink_reset(); static void watch_reset();
static void let_go(std::vector<part>& v) { for (auto& p : v) for (auto t : p.tex) if (t) t->Release(); v.clear(); }
static void block_reset() { let_go(b.now); for (auto& s : b.in_slot) let_go(s); for (auto p : {&b.before, &b.read[0], &b.read[1]}) if (*p) { (*p)->Release(); *p = nullptr; } b.meshes.clear(); b.used = 0; blink_reset(); watch_reset(); layers_drop(); }

// ---- what the shaders of the game do: only the two ways of the houses and streets are taken
static std::vector<DWORD> code_of(IDirect3DVertexShader9* v, IDirect3DPixelShader9* p) { UINT n = 0; if (v) v->GetFunction(nullptr, &n); else p->GetFunction(nullptr, &n); std::vector<DWORD> c(n / 4 + 1); if (v) v->GetFunction(c.data(), &n); else p->GetFunction(c.data(), &n); return c; }
struct op_t { uint32_t op; std::vector<DWORD> p; };
static std::vector<op_t> ops_of(const std::vector<DWORD>& c)
{
    std::vector<op_t> r;
    for (size_t i = 1; i < c.size() && c[i] != 0xFFFF;) {
        const uint32_t o = c[i] & 0xFFFF; if (o == 0xFFFE) { i += 1 + (c[i] >> 16 & 0x7FFF); continue; }
        op_t q{o, {}}; ++i; if (o == 81) { for (int k = 0; k < 5 && i < c.size(); ++k) q.p.push_back(c[i++]); } else while (i < c.size() && (c[i] & 0x80000000u)) q.p.push_back(c[i++]);
        if (o && o != 31) r.push_back(q);
    }
    return r;
}
static int kind_of_vs(IDirect3DVertexShader9* v)
{
    if (auto i = b.vs.find(v); i != b.vs.end()) return i->second;
    int k = 0; const auto c = code_of(v, nullptr);
    if (c[0] == 0xFFFE0101) {
        const auto o = ops_of(c); int first = -1;
        for (auto& q : o) if (q.op == 9 && q.p.size() == 3 && (q.p[0] >> 28 & 7) == 4 && (q.p[0] & 0x7FF) == 0 && (q.p[0] >> 16 & 15) == 1) first = q.p[2] & 0x7FF;
        if (first == 11 && o.size() == 10) k = BUILDING; else if (first == 11 && o.size() == 13 && o[4].op == 1 && o[5].op == 5 && (o[5].p[1] & 0x7FF) == 15) k = LAMPS; else if (first == 0 && o.size() == 7 && o[5].op == 1 && (o[5].p[1] & 0x7FF) == 2 && o[6].op == 5 && (o[6].p[2] & 0x7FF) == 4) k = TWO; else if (first == 0 && o.size() >= 6 && o.size() <= 9) {
            k = PLAIN; bool colour = false;
            for (auto& q : o) if (q.op == 2 && q.p.size() == 3 && (q.p[0] >> 28 & 7) == 6 && (q.p[2] & 0x7FF) == 5) k |= MOVED; else if (q.op == 5 && q.p.size() == 3 && (q.p[0] >> 28 & 7) == 5 && (q.p[2] & 0x7FF) == 4) { colour = true; if ((q.p[1] >> 16 & 0xFF) == 0xE4) k |= COLOURED; }
            if (!colour) k = 0;
        }
        static int n; if (n++ < 40) { char t[1200] = ""; for (auto& q : o) { sprintf(t + strlen(t), " | %u", q.op); for (auto r : q.p) sprintf(t + strlen(t), " %s%lu.%lx", std::type_identity_t<const char* const[8]>{"r", "v", "c", "t", "o", "D", "T", "?"}[r >> 28 & 7], (unsigned long)(r & 0x7FF), (unsigned long)(r >> 16 & 0xFF)); } say("block: vertex shader %p matrix c%d, instructions%s -> %d", (void*)v, first, t, k); }
    }
    return b.vs[v] = k;
}
static int kind_of_ps(IDirect3DPixelShader9* p)
{
    if (auto i = b.ps.find(p); i != b.ps.end()) return i->second;
    int k = 0; const auto c = code_of(nullptr, p); const auto o = ops_of(c); int tex = 0, mul = 0, other = 0, twice = 0, strange = 0; uint32_t stages = 0;
    for (auto& q : o) if (q.op == 66) { ++tex; stages |= 1u << (q.p[0] & 7); } else if (q.op == 5) { ++mul; const uint32_t sh = q.p[0] >> 24 & 15; if (sh == 1) ++twice; else if (sh) ++strange; for (size_t i = 1; i < q.p.size(); ++i) if ((q.p[i] >> 28 & 7) == 2 || (q.p[i] >> 24 & 15)) ++strange; if (tex == 1 && q.p.size() == 3 && (q.p[1] >> 28 & 7) == (q.p[2] >> 28 & 7)) ++strange; } else ++other;
    std::string w; for (auto& q : o) w += std::to_string(q.op) + ' ';
    if (w == "66 66 66 66 5 5 5 18 ") k = LAMPS; else if (w == "66 66 18 5 ") k = TWO; else if (strange) k = 0; else if (!other && tex == 1 && stages == 1 && mul >= 1 && mul <= 2 && (!twice || mul == 1)) k = PLAIN | (twice ? TWICE : 0); else if (!other && !twice && tex == 2 && stages == 5 && mul == 2) k = BUILDING;
    static int n; if (n++ < 40) say("block: pixel shader %p version %x, %d texture, %d mul, %d other, stages %x -> %d", (void*)p, (unsigned)c[0], tex, mul, other, stages, k);
    return b.ps[p] = k;
}
static uint32_t sum_of(const uint8_t* p, uint32_t n) { uint64_t h = 1469598103934665603ull; for (uint32_t i = 0; i + 4 <= n; i += 4) { uint32_t v; memcpy(&v, p + i, 4); h = (h ^ v) * 1099511628211ull; } return (uint32_t)(h ^ h >> 32); }

#include "layers.inc"

static bool fill(mesh& m, const usm_draw* q)
{
    m.strip = q->primitive == 5; m.indexed = q->indexed; m.ready = false; m.count = m.strip ? q->count + 2 : q->count * 3;
    const uint32_t from = q->indexed ? (uint32_t)(q->base + (int32_t)q->min) : q->start, n = q->indexed ? q->vertices : m.count, need = n * 32 + m.count * 2 + 64; const uint32_t S = m.stride = q->stride;
    if (b.used + need > ARENA) { b.full = true; return false; }
    void* s = nullptr; if (FAILED(q->vb->Lock(q->offset + from * q->stride, n * q->stride, &s, D3DLOCK_READONLY))) { ++b.refused[6]; return false; }
    b.used = (b.used + 31) & ~31u; m.vertex = b.used / 32; for (uint32_t i = 0; i < n; ++i) { uint8_t w[32] = {}; const uint8_t* e = (const uint8_t*)s + i * S; if (S == 24) memcpy(w, e, 24); else { memcpy(w, e, 20); memcpy(w + 20, e + 28, 4); memcpy(w + 24, e + 20, 8); } memcpy(b.map + b.used + i * 32, w, 32); memcpy(b.shadow + b.used + i * 32, w, 32); } b.used += n * 32;
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    for (uint32_t i = 0; i < n; ++i) for (int a = 0; a < 3; ++a) { const float v = ((const float*)((const uint8_t*)s + i * S))[a]; lo[a] = fminf(lo[a], v); hi[a] = fmaxf(hi[a], v); }
    m.sum = sum_of((const uint8_t*)s, n * S); q->vb->Unlock(); for (int a = 0; a < 3; ++a) m.center[a] = (lo[a] + hi[a]) / 2;
    if (q->indexed) {
        D3DINDEXBUFFER_DESC id; q->ib->GetDesc(&id); if (id.Format != D3DFMT_INDEX16 || FAILED(q->ib->Lock(q->start * 2, m.count * 2, &s, D3DLOCK_READONLY))) return false;
        b.used = (b.used + 1) & ~1u; m.index = b.used / 2; uint16_t *d = (uint16_t*)(b.map + b.used), *d2 = (uint16_t*)(b.shadow + b.used); uint32_t h = 2166136261u; for (uint32_t i = 0; i < m.count; ++i) { const uint16_t w = (uint16_t)(((const uint16_t*)s)[i] - q->min); d[i] = d2[i] = w; h = (h ^ w) * 16777619u; } m.isum = h; q->ib->Unlock(); b.used += m.count * 2;
    }
    m.vb = q->vb; m.at = q->offset + from * S; m.bytes = n * S; m.born = b.frame; m.last = b.frame; return m.ready = true;
}
static bool same(const mesh& m, const usm_draw* q)  // the game may have put other corners into the same buffer
{
    const uint32_t from = q->indexed ? (uint32_t)(q->base + (int32_t)q->min) : q->start, n = q->indexed ? q->vertices : m.count;
    void* s = nullptr; if (FAILED(q->vb->Lock(q->offset + from * q->stride, n * q->stride, &s, D3DLOCK_READONLY))) return false;
    const uint32_t h = sum_of((const uint8_t*)s, n * q->stride); q->vb->Unlock(); return h == m.sum;
}
static VkSampler sampler_of(IDirect3DDevice9* d, DWORD stage, bool mips)
{
    DWORD v[8]; static const D3DSAMPLERSTATETYPE T[8] = {D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_MAGFILTER, D3DSAMP_MINFILTER, D3DSAMP_MIPFILTER, D3DSAMP_MIPMAPLODBIAS, D3DSAMP_MAXMIPLEVEL, D3DSAMP_MAXANISOTROPY};
    for (int i = 0; i < 8; ++i) d->GetSamplerState(stage, T[i], &v[i]);
    const uint64_t key = v[0] | v[1] << 3 | v[2] << 6 | v[3] << 9 | v[4] << 12 | v[6] << 15 | v[7] << 20 | (mips ? 1u << 30 : 0) | (uint64_t)v[5] << 32;
    if (auto i = b.samplers.find(key); i != b.samplers.end()) return i->second;
    VkSamplerCreateInfo s{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO}; const auto ad = [](DWORD a) { return a == 2 ? VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT : a == 3 ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : VK_SAMPLER_ADDRESS_MODE_REPEAT; };
    s.magFilter = v[2] > 1 ? VK_FILTER_LINEAR : VK_FILTER_NEAREST; s.minFilter = v[3] > 1 ? VK_FILTER_LINEAR : VK_FILTER_NEAREST; s.mipmapMode = v[4] > 1 ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
    s.addressModeU = ad(v[0]); s.addressModeV = ad(v[1]); s.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    if (!mips) s.maxLod = 1.0f; else if (v[4]) { float bias; memcpy(&bias, &v[5], 4); s.mipLodBias = bias; s.minLod = (float)v[6]; s.maxLod = 16; if (v[3] == 3 && v[7] > 1) { s.anisotropyEnable = VK_TRUE; s.maxAnisotropy = (float)v[7]; } }
    VkSampler r{}; good(vkCreateSampler(g.device, &s, nullptr, &r), "sampler"); say("block: sampler stage %lu: address %lu %lu filter %lu %lu %lu bias %g mips %d aniso %lu", stage, v[0], v[1], v[2], v[3], v[4], s.mipLodBias, mips, v[7]);
    return b.samplers[key] = r;
}

static bool invert(const float (*m)[4], double (*o)[4])
{
    double a[4][8]; for (int i = 0; i < 4; ++i) for (int j = 0; j < 8; ++j) a[i][j] = j < 4 ? m[i][j] : j - 4 == i;
    for (int c = 0; c < 4; ++c) {
        int p = c; for (int i = c; i < 4; ++i) if (fabs(a[i][c]) > fabs(a[p][c])) p = i;
        if (fabs(a[p][c]) < 1e-20) return false;
        for (int j = 0; j < 8; ++j) { const double t = a[c][j]; a[c][j] = a[p][j]; a[p][j] = t; }
        const double d = a[c][c]; for (int j = 0; j < 8; ++j) a[c][j] /= d;
        for (int i = 0; i < 4; ++i) if (i != c) { const double f = a[i][c]; for (int j = 0; j < 8; ++j) a[i][j] -= f * a[c][j]; }
    }
    for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) o[i][j] = a[i][j + 4];
    return true;
}
static bool block_fail(int why) { ++b.refused[why]; return false; }
static std::map<std::tuple<uint32_t, uint32_t, const void*, const void*>, uint32_t> left_out;  // what is left to the game, by form and shader
static void not_taken(const usm_draw* q) { static const int on = number("BLOCK_LEFT", 0); if (on) ++left_out[{q->stride, q->primitive, q->vs, q->ps}]; }
static std::string text_of(const std::vector<op_t>& o) { std::string t; char w[64]; for (auto& q : o) { snprintf(w, sizeof w, " | %u", q.op); t += w; for (auto r : q.p) { snprintf(w, sizeof w, " %s%lu.%lx", std::type_identity_t<const char* const[8]>{"r", "v", "c", "t", "o", "D", "T", "?"}[r >> 28 & 7], (unsigned long)(r & 0x7FF), (unsigned long)(r >> 16 & 0xFFF)); t += w; } } return t; }
static void left_report()
{
    for (auto& [k, n] : left_out) {
        const auto [stride, prim, vs, ps] = k; say("LEFT %.1f a picture: stride %u form %u shaders %p %p", (double)n / b.pictures, stride, prim, vs, ps);
        static std::unordered_map<const void*, bool> told; if (vs && !told[vs]) { told[vs] = true; const auto c = code_of((IDirect3DVertexShader9*)vs, nullptr); say("LEFT vs %p %x%s", vs, (unsigned)c[0], text_of(ops_of(c)).c_str()); } if (ps && !told[ps]) { told[ps] = true; const auto c = code_of(nullptr, (IDirect3DPixelShader9*)ps); say("LEFT ps %p %x%s", ps, (unsigned)c[0], text_of(ops_of(c)).c_str()); }
    }
    left_out.clear();
}
static bool take(const usm_draw* q)
{
    static const int only_old = number("BLOCK_OLD", 0);
    if (b.frame < duel_until && b.frame & 1) return false;  // a dark picture was seen: every second picture by the game, to know who is dark
    if (swap_n && !swap_layers && b.frame / swap_n & 1) return false;  // BLOCK_SWAP=N: N pictures the game, N pictures we
    if (!g.ok || mode != 2 || !b.set || !q->vb || !q->vs || !q->ps || !q->texture) return false;
    if ((q->stride != 24 && q->stride != 32) || (q->primitive != 4 && q->primitive != 5)) { not_taken(q); return block_fail(0); }
    const int k = kind_of_vs(q->vs); const int kp = kind_of_ps(q->ps); if (!k || (kp & KIND) != (k & KIND) || (q->stride == 32) != (k == TWO) || (only_old && (k & KIND) > 2)) { not_taken(q); return block_fail(1); }
    DWORD at = 0, cull = 1; q->device->GetRenderState(D3DRS_ALPHATESTENABLE, &at); q->device->GetRenderState(D3DRS_CULLMODE, &cull);
    float ref = -1; if (at) { DWORD fn = 0, rf = 0; q->device->GetRenderState(D3DRS_ALPHAFUNC, &fn); q->device->GetRenderState(D3DRS_ALPHAREF, &rf); if (fn == D3DCMP_GREATEREQUAL) ref = (float)(rf & 255); else if (fn == D3DCMP_GREATER) ref = (float)(rf & 255) + 1; else return block_fail(2); }
    DWORD st[4]; static const D3DRENDERSTATETYPE ST[4] = {D3DRS_DEPTHBIAS, D3DRS_SLOPESCALEDEPTHBIAS, D3DRS_ZFUNC, D3DRS_FILLMODE}; for (int i = 0; i < 4; ++i) { st[i] = 0; q->device->GetRenderState(ST[i], &st[i]); }
    static std::unordered_map<uint64_t, int> states; if (++states[(uint64_t)st[0] << 32 ^ (uint64_t)st[1] << 8 ^ st[2] ^ st[3] << 4] == 1) { D3DVIEWPORT9 vp; q->device->GetViewport(&vp); say("block: state depth bias %g slope %g function %lu fill %lu, viewport %lu %lu %lux%lu z %g to %g", *(float*)&st[0], *(float*)&st[1], st[2], st[3], vp.X, vp.Y, vp.Width, vp.Height, vp.MinZ, vp.MaxZ); }
    static uint32_t inv_frame = ~0u; if (inv_frame != b.frame) { inv_frame = b.frame; if (!invert(q->clip, b.inverse)) return false; }
    mesh& m = b.meshes[{q->vb, q->indexed ? q->ib : nullptr, q->start, q->count, q->base}];
    if (!m.ready) { if (b.full || (m.seen++ < 4)) return block_fail(3); if (!fill(m, q)) return block_fail(4); }
    const float (*c)[4] = q->constants; const int at_row = (k & KIND) == BUILDING || k == LAMPS ? 11 : 0;
    double h[4], w[4]; for (int r = 0; r < 4; ++r) h[r] = (double)m.center[0] * c[at_row + r][0] + (double)m.center[1] * c[at_row + r][1] + (double)m.center[2] * c[at_row + r][2] + c[at_row + r][3];
    for (int j = 0; j < 4; ++j) w[j] = h[0] * b.inverse[0][j] + h[1] * b.inverse[1][j] + h[2] * b.inverse[2][j] + h[3] * b.inverse[3][j];
    const double x = w[0] / w[3] - b.x, z = w[2] / w[3] - b.z; if (x * x + z * z > (double)b.r * b.r) return block_fail(5);
    if (b.frame - m.last >= 60 + (m.vertex & 15)) { m.last = b.frame; if (!same(m, q)) { ++b.changed; m.ready = false; m.seen = 0; return false; } }
    part p{}; p.m = m; p.cull = cull; memcpy(&p.bias, &st[0], 4); memcpy(&p.slope, &st[1], 4); memcpy(p.push, c[at_row], 64);
    if (at_row) { memcpy(p.push + 16, c[1], 16); memcpy(p.push + 20, c[9], 16); memcpy(p.push + 24, c[8], 16); p.push[22] = k == LAMPS ? 3 : 0; if (k == LAMPS) { memcpy(p.push + 32, c[15], 8); memcpy(p.push + 34, c[10], 8); } } else if (k == TWO) { p.push[22] = 4; memcpy(p.push + 24, c[4], 16); } else { p.push[16] = k & MOVED ? c[5][0] : 0; p.push[17] = k & MOVED ? c[5][1] : 0; p.push[22] = k & COLOURED ? 2 : 1; memcpy(p.push + 24, c[4], 16); }
    const float two = kp & TWICE ? 2 : 1, tint[4] = {two, b.tint ? 0.35f * two : two, b.tint ? 0.9f * two : two, ref}; memcpy(p.push + 28, tint, 16);
    p.tex[0] = q->texture; p.tex[0]->AddRef(); for (DWORD i = 1; i < 4; ++i) if (k == LAMPS || (i == 2 && k == BUILDING) || (i == 1 && k == TWO)) q->device->GetTexture(i, &p.tex[i]);
    for (int i = 0; i < 4; ++i) if (p.tex[i]) {
        picture t; if (!picture_of(p.tex[i], t) || t.info.arrayLayers != 1) { for (auto u : p.tex) if (u) u->Release(); return block_fail(7); }
        p.image[i] = t.image; p.format[i] = t.info.format; p.layout[i] = t.layout; p.mips[i] = t.info.mipLevels; p.sampler[i] = sampler_of(q->device, (DWORD)i, t.info.mipLevels > 1);
    }
    for (int i = 1; i < 4; ++i) if (!p.tex[i]) { p.image[i] = p.image[0]; p.format[i] = p.format[0]; p.layout[i] = p.layout[0]; p.mips[i] = p.mips[0]; p.sampler[i] = p.sampler[0]; }
    p.push[23] = by_id ? 0.05f + 0.9f * (float)((m.sum * 2654435761u ^ (uint32_t)(int)(p.push[3] * 0)) >> 8 & 0xFFFF) / 65536.0f : 0;
    if (ly.on) p.own = layer_place(m, q, c + at_row, cull, p.bias);
    b.now.push_back(p); if (b.compare || still_n) b.whole.push_back(p); ++b.taken; return true;
}
static int block_take(const usm_draw* q) { const double t = ms(); const bool r = take(q); b.cpu += ms() - t; return r ? b.over ? 2 : 1 : 0; }
static void block_frame(slot& s) { if (!b.wanted) return; auto& v = b.in_slot[&s - g.s]; let_go(v); v.swap(b.now); }

static void block_draw(slot& s, VkCommandBuffer cmd, const usm_frame*)
{
    if (!b.wanted) return;
    auto& v = b.in_slot[&s - g.s]; vkResetDescriptorPool(g.device, s.sets, 0); if (v.empty() || !b.pipe) return;
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, b.pipe); const VkDeviceSize zero = 0; vkCmdBindVertexBuffers(cmd, 0, 1, &b.buffer, &zero); vkCmdBindIndexBuffer(cmd, b.buffer, 0, VK_INDEX_TYPE_UINT16);
    std::unordered_map<VkImage, VkImageView> views;
    for (auto& p : v) {
        if (each && comparing) { if (each_at++ != each_want) continue; each_part = p; }
        VkDescriptorSetAllocateInfo da{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO}; da.descriptorPool = s.sets; da.descriptorSetCount = 1; da.pSetLayouts = &b.set_layout; VkDescriptorSet set{};
        if (!good(vkAllocateDescriptorSets(g.device, &da, &set), "descriptor set")) break;
        VkDescriptorImageInfo ii[4]; for (int i = 0; i < 4; ++i) { auto& w = views[p.image[i]]; if (!w) w = view_of(s, p.image[i], p.format[i], p.mips[i], VK_IMAGE_ASPECT_COLOR_BIT); ii[i] = {p.sampler[i], w, p.layout[i]}; }
        VkWriteDescriptorSet ws{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}; ws.dstSet = set; ws.descriptorCount = 4; ws.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; ws.pImageInfo = ii; vkUpdateDescriptorSets(g.device, 1, &ws, 0, nullptr);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, b.layout, 0, 1, &set, 0, nullptr);
        vkCmdPushConstants(cmd, b.layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 144, p.push);
        vkCmdSetPrimitiveTopology(cmd, p.m.strip ? VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST);
        vkCmdSetCullMode(cmd, p.cull == 2 ? VK_CULL_MODE_FRONT_BIT : p.cull == 3 ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE);
        bias_to(cmd, p.bias, p.slope);
        if (p.own && !still_plain && !(swap_layers && b.frame / swap_n & 1)) { for (int k = 0; k < 8; ++k) if (p.own->count[k]) { if (k) bias_to(cmd, p.bias + k * (p.bias < 0 ? 1 : 4) / 16777216.0f, p.slope); vkCmdSetPrimitiveTopology(cmd, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST); vkCmdDraw(cmd, p.own->count[k], 1, p.own->first[k], 0); } continue; }
        if (p.m.indexed) vkCmdDrawIndexed(cmd, p.m.count, 1, p.m.index, (int32_t)p.m.vertex, 0); else vkCmdDraw(cmd, p.m.count, 1, p.m.vertex, 0);
    }
}

// ---- comparison within one picture: the game's drawing before ours against the picture after it
static uint32_t hist[5], most, compared, pieces;
static void block_before(const usm_frame* f, const usm_targets* t)
{
    if (b.wanted && b.hero && !b.set && (f->hero[0] || f->hero[2])) { b.x = f->hero[0]; b.z = f->hero[2]; b.set = true; say("block: around %.1f %.1f, radius %.0f", b.x, b.z, b.r); }
    static const int follow = number("BLOCK_FOLLOW", 0); if (b.wanted && b.hero && follow && (f->hero[0] || f->hero[2])) { b.x = f->hero[0]; b.z = f->hero[2]; }  // the block goes with the hero
    comparing = b.wanted && b.compare && !b.now.empty() && (b.frame % (uint32_t)b.compare == 0 || b.frame < bad_until); if (!comparing) return;
    D3DSURFACE_DESC d; t->color->GetDesc(&d);
    if (!b.before) { t->device->CreateRenderTarget(d.Width, d.Height, d.Format, D3DMULTISAMPLE_NONE, 0, FALSE, &b.before, nullptr); for (auto& r : b.read) t->device->CreateOffscreenPlainSurface(d.Width, d.Height, d.Format, D3DPOOL_SYSTEMMEM, &r, nullptr); }
    if (!b.before || !b.read[1]) { comparing = false; return; }
    t->device->StretchRect(t->color, nullptr, b.before, nullptr, D3DTEXF_NONE);
}
static void seq_read(IDirect3DDevice9* d);
static void compare(const usm_targets* t)
{
    seq_read(t->device);
    D3DSURFACE_DESC d; t->color->GetDesc(&d); D3DLOCKED_RECT r[2]; t->device->GetRenderTargetData(b.before, b.read[0]); const HRESULT h = t->device->GetRenderTargetData(t->color, b.read[1]);
    if (FAILED(h) || FAILED(b.read[0]->LockRect(&r[0], nullptr, D3DLOCK_READONLY)) || FAILED(b.read[1]->LockRect(&r[1], nullptr, D3DLOCK_READONLY))) { say("block: cannot read the picture back"); return; }
    for (UINT y = 0; y < d.Height; ++y) for (UINT x = 0; x < d.Width; ++x) {
        const uint8_t *p = (const uint8_t*)r[0].pBits + y * r[0].Pitch + x * 4, *q = (const uint8_t*)r[1].pBits + y * r[1].Pitch + x * 4; uint32_t m = 0;
        for (int i = 0; i < 3; ++i) { const uint32_t e = (uint32_t)abs(p[i] - q[i]); if (e > m) m = e; }
        ++hist[m == 0 ? 0 : m == 1 ? 1 : m <= 4 ? 2 : m <= 16 ? 3 : 4]; if (m > most) most = m;
    }
    static int files; if (const char* name = getenv("BLOCK_DIFF"); name && (++files == 3)) for (int k = 0; k < 2; ++k) {  // before and after ours as pictures
        char f[500]; snprintf(f, sizeof f, "%s-%s.bmp", name, k ? "after" : "before"); FILE* h = fopen(f, "wb"); if (!h) continue;
        uint32_t n = d.Width * d.Height * 4, dummy = 0; uint8_t q[54] = {'B', 'M'}; (void)dummy; const uint32_t v[4] = {54 + n, 54, 40, d.Width}; const int32_t hh = -(int32_t)d.Height;
        memcpy(q + 2, &v[0], 4); memcpy(q + 10, &v[1], 4); memcpy(q + 14, &v[2], 4); memcpy(q + 18, &v[3], 4); memcpy(q + 22, &hh, 4); q[26] = 1; q[28] = 32; fwrite(q, 1, 54, h);
        for (UINT y = 0; y < d.Height; ++y) { std::vector<uint8_t> l((uint8_t*)r[k].pBits + y * r[k].Pitch, (uint8_t*)r[k].pBits + y * r[k].Pitch + d.Width * 4); for (UINT x = 3; x < l.size(); x += 4) l[x] = 255; fwrite(l.data(), 1, l.size(), h); }
        fclose(h);
    }
    // far off: are the corners we keep still those of the game? Then both pictures on the disk, and the next pictures are compared as well
    static int bads, dumps; if (hist[3] + hist[4] > 300 && bads < 400) {
        const auto& v = b.in_slot[(g.turn - 1) % SLOTS]; uint32_t stale = 0, young = 0; for (auto& p : v) { void* s = nullptr; if (p.m.born + 3 > b.frame) ++young; if (FAILED(p.m.vb->Lock(p.m.at, p.m.bytes, &s, D3DLOCK_READONLY))) continue; if (sum_of((const uint8_t*)s, p.m.bytes) != p.m.sum) ++stale; p.m.vb->Unlock(); }
        say("BAD picture %u: %u pixels, %zu parts in this piece, %u with other corners in the game now, %u taken over in the last 3 pictures", b.frame, hist[3] + hist[4], v.size(), stale, young);
        if (bad_until < b.frame) bad_until = b.frame + 6;
        if (const char* name = getenv("BLOCK_DIFF"); name && (bads < 2 || (hist[3] + hist[4] > 3000 && dumps++ < 12))) for (int k = 0; k < 2; ++k) { char f[500]; snprintf(f, sizeof f, "%s-bad%u-%s.raw", name, b.frame, k ? "after" : "before"); if (FILE* h = fopen(f, "wb")) { for (UINT y = 0; y < d.Height; ++y) fwrite((uint8_t*)r[k].pBits + y * r[k].Pitch, 1, d.Width * 4, h); fclose(h); } }
        if (const char* name = getenv("BLOCK_DIFF"); name && getenv("BLOCK_GEO") && bads < 120) {  // all corners of this picture and which pixels differ, for out/plane.js
            char f[500]; snprintf(f, sizeof f, "%s-geo%u-%u.bin", name, b.frame, pieces); if (FILE* h = fopen(f, "wb")) {
                std::vector<uint8_t> bits(d.Width * d.Height / 8); for (UINT y = 0; y < d.Height; ++y) for (UINT x = 0; x < d.Width; ++x) { const uint8_t *p = (const uint8_t*)r[0].pBits + y * r[0].Pitch + x * 4, *q = (const uint8_t*)r[1].pBits + y * r[1].Pitch + x * 4; if (abs(p[0] - q[0]) > 4 || abs(p[1] - q[1]) > 4 || abs(p[2] - q[2]) > 4) bits[(y * d.Width + x) >> 3] |= 1 << (x & 7); }
                const uint32_t hd[4] = {d.Width, d.Height, (uint32_t)b.whole.size(), (uint32_t)v.size()}; fwrite(hd, 4, 4, h); fwrite(bits.data(), 1, bits.size(), h);
                for (auto& p : b.whole) { const uint32_t o[4] = {p.cull, p.m.strip, p.m.count, p.m.sum}; const float e[4] = {p.push[31], p.bias, p.slope, 0}; fwrite(o, 4, 4, h); fwrite(e, 4, 4, h); fwrite(p.push, 4, 16, h); for (uint32_t i = 0; i < p.m.count; ++i) fwrite(b.shadow + (p.m.vertex + (p.m.indexed ? ((const uint16_t*)b.shadow)[p.m.index + i] : i)) * 32, 4, 3, h); }
                fclose(h);
            }
        }
        ++bads;
    }
    b.read[0]->UnlockRect(); b.read[1]->UnlockRect();
}
static void block_after(const usm_frame* f, const usm_targets* t)
{
    if (comparing) { compared += (uint32_t)b.in_slot[(g.turn - 1) % SLOTS].size(); ++pieces; compare(t); }
    if (f->more || !pieces) return;
    if (each) {
        const auto& q = each_part; const float* c = q.push; static uint32_t clean; const bool bad = hist[3] + hist[4] > 20; if (!bad) ++clean;
        if (bad) say("EACH part %u of %u: %u differ by 5-16, %u by more, most %u; kind %g, %u corners, cull %u, up %.3g %.3g, fade %.3g %.3g, colour %.3g %.3g %.3g %.3g, factor %.3g, alpha from %.3g, centre %.1f %.1f %.1f", each_want, each_at, hist[3], hist[4], most, c[22], q.m.count, q.cull, c[16], c[17], c[20], c[21], c[24], c[25], c[26], c[27], c[28], c[31], q.m.center[0], q.m.center[1], q.m.center[2]);
        if (++each_want >= each_at) { say("EACH round done: %u parts, %u without difference", each_at, clean); each_want = clean = 0; } each_at = 0; memset(hist, 0, sizeof hist); most = compared = pieces = 0; return;
    }
    say("COMPARE picture %u, %u parts in %u pieces: %u pixels differ by 1, %u by 2-4, %u by 5-16, %u by more, most %u", b.frame, compared, pieces, hist[1], hist[2], hist[3], hist[4], most);
    memset(hist, 0, sizeof hist); most = compared = pieces = 0;
}
static void block_present() { let_go(b.now); b.whole.clear(); ++b.frame; if (placed) ++b.pictures; if (b.full && b.wanted) { idle_all(); b.meshes.clear(); b.used = 0; layers_drop(); b.full = false; say("block: corner memory full, begun anew"); } }
// ---- BLOCK_BLINK=1: does the picture flicker? A pixel blinks when it is as it was two pictures ago (within 6 levels) but was far off (over 24) in between
static struct { IDirect3DSurface9 *copy, *mem[3]; uint32_t n, last; double blink[2], change[2]; uint32_t most[2], pictures[2]; std::vector<uint32_t> all[2]; } bl;
static void blink_reset() { if (bl.copy) bl.copy->Release(); for (auto& m : bl.mem) if (m) { m->Release(); m = nullptr; } bl.copy = nullptr; bl.n = 0; }
static void layers_drop() { layers_clear(); ly.on = number("BLOCK_LAYERS", 0); }
// BLOCK_WATCH=1: every picture, made small (64 x 36 points), looked at three pictures later: black ones and flashes of one picture. Cheap enough for the long runs
static struct { IDirect3DSurface9 *small[4], *mem; uint32_t n, pic[4], seen, half, black, flash, flat, resets; std::vector<uint32_t> old[2]; } wa;
static void watch_reset() { for (auto& s : wa.small) if (s) { s->Release(); s = nullptr; } if (wa.mem) wa.mem->Release(); wa.mem = nullptr; wa.n = 0; for (auto& o : wa.old) o.clear(); ++wa.resets; }
static struct { uint32_t pic, dark; float eye[3], dir[3], hero[3]; bool game; } way[64];
static void where_now(const usm_frame* f) { auto& w = way[b.frame & 63]; double q[4][4]; w = {}; w.pic = b.frame; if (invert(f->clip, q) && q[2][3]) for (int j = 0; j < 3; ++j) w.eye[j] = (float)(q[2][j] / q[2][3]); for (int j = 0; j < 3; ++j) { w.dir[j] = f->clip[j][3]; w.hero[j] = f->hero[j]; } w.game = (b.frame < duel_until && b.frame & 1) || (swap_n && b.frame / swap_n % 2); }
static void tell_way(uint32_t from, uint32_t to) { for (uint32_t k = from; k <= to; ++k) { auto& w = way[k & 63]; if (w.pic == k) say("WAY %u by %s: %u of 2304 dark, eye %.2f %.2f %.2f looks %.2f %.2f %.2f, hero %.2f %.2f %.2f", k, w.game ? "the game" : "us", w.dark, w.eye[0], w.eye[1], w.eye[2], w.dir[0], w.dir[1], w.dir[2], w.hero[0], w.hero[1], w.hero[2]); } }
static const bool ci_on = number("CITY", 0) != 0;
static const char* (*flat_tell)();
static void save_picture(const usm_targets* t, const char* what, uint32_t number_, const D3DSURFACE_DESC& d)
{
    IDirect3DSurface9* big; char n[300]; snprintf(n, sizeof n, "%s-%u-%ux%u.raw", what, number_, d.Width, d.Height); if (FAILED(t->device->CreateOffscreenPlainSurface(d.Width, d.Height, d.Format, D3DPOOL_SYSTEMMEM, &big, nullptr))) return;
    D3DLOCKED_RECT q; if (SUCCEEDED(t->device->GetRenderTargetData(t->color, big)) && SUCCEEDED(big->LockRect(&q, nullptr, D3DLOCK_READONLY))) { if (FILE* o = shot_open(n)) { for (UINT y = 0; y < d.Height; ++y) fwrite((const uint8_t*)q.pBits + y * q.Pitch, 4, d.Width, o); fclose(o); } big->UnlockRect(); } big->Release();
}
static void watch(const usm_targets* t)
{
    static const int on = number("BLOCK_WATCH", 0); if (!on || (!b.set && !ci_on && on < 2)) return; D3DSURFACE_DESC d; t->color->GetDesc(&d);
    if (!wa.mem) { t->device->CreateOffscreenPlainSurface(64, 36, d.Format, D3DPOOL_SYSTEMMEM, &wa.mem, nullptr); for (auto& s : wa.small) t->device->CreateRenderTarget(64, 36, d.Format, D3DMULTISAMPLE_NONE, 0, FALSE, &s, nullptr); if (!wa.mem || !wa.small[3]) return; }
    const uint32_t i = (wa.n++ + 1) & 1; if (wa.n > 1) {
        D3DLOCKED_RECT r; if (SUCCEEDED(t->device->GetRenderTargetData(wa.small[i], wa.mem)) && SUCCEEDED(wa.mem->LockRect(&r, nullptr, D3DLOCK_READONLY))) {
            std::vector<uint32_t> v(64 * 36); uint32_t dark = 0; for (int y = 0; y < 36; ++y) memcpy(&v[y * 64], (const uint8_t*)r.pBits + y * r.Pitch, 256); wa.mem->UnlockRect(); for (auto& p : v) dark += !(p &= 0xFFFFFF); ++wa.seen;
            {   // one colour over more than half of the picture: nothing of the world was drawn
                std::vector<uint32_t> c(v); for (auto& p : c) p &= 0xFCFCFC; std::sort(c.begin(), c.end()); uint32_t most = 0, run = 0, what = 0; for (size_t j = 0; j < c.size(); ++j) { run = j && c[j] == c[j - 1] ? run + 1 : 1; if (run > most) most = run, what = c[j]; }
                { const int r_ = what >> 16 & 255, g_ = what >> 8 & 255, b_ = what & 255, hi = std::max({r_, g_, b_}), lo = std::min({r_, g_, b_}); static uint32_t was, runs, files2, len;  /* plain grey, the colour the game clears with: the world is missing. Counted apart from black and white */
                  if (hi - lo <= 12 && hi >= 0x20 && hi <= 0xd0 && most > (hi <= 0x3c ? v.size() / 3 : v.size() / 2)) { if (wa.pic[i] != was + 1) { ++runs; len = 0; if (runs < 600) say("WATCH GREY picture %u: %u of %zu points %06x | %s", wa.pic[i], most, v.size(), what, flat_tell ? flat_tell() : ""); if (files2++ < 80) { char n[60]; snprintf(n, sizeof n, "grey-%u.raw", wa.pic[i]); if (FILE* o = shot_open(n)) { fwrite(v.data(), 4, v.size(), o); fclose(o); } } } if (++len == 20 || len == 200) { say("WATCH GREY for %u pictures now, picture %u", len, wa.pic[i]); save_picture(t, "greyl", wa.pic[i], d); } was = wa.pic[i]; } }
                if (most > v.size() / 2) { ++wa.flat; static uint32_t before, files; if (wa.flat < 400 && (wa.pic[i] != before + 1 || wa.flat % 50 == 0)) say("WATCH flat picture %u: %u of %zu points %06x | %s", wa.pic[i], most, v.size(), what, flat_tell ? flat_tell() : ""); if (wa.pic[i] != before + 1 && files++ < 12) save_picture(t, "flat", wa.pic[i], d); before = wa.pic[i]; }
            }
            auto away = [](const std::vector<uint32_t>& a, const std::vector<uint32_t>& c) { uint32_t k = 0; for (size_t j = 0; j < a.size(); ++j) for (int s = 0; s < 24; s += 8) if (abs((int)(a[j] >> s & 255) - (int)(c[j] >> s & 255)) > 24) { ++k; break; } return k; };
            way[wa.pic[i] & 63].dark = dark; static uint32_t told; if (dark > v.size() * 35 / 100 && b.frame > duel_until + 120) { duel_until = b.frame + 60; if (duel_until & 1) ++duel_until; say("WATCH dark: ours and the game's in turn from picture %u on", b.frame + 1); }
            if (dark > v.size() / 2) { tell_way(told + 60 > wa.pic[i] ? told + 1 : wa.pic[i] - 56, wa.pic[i]); told = wa.pic[i]; }
            if (dark > v.size() / 2 && ++wa.half < 80) { IDirect3DSurface9* big; char n[300]; snprintf(n, sizeof n, "black-%u-%ux%u.raw", b.frame, d.Width, d.Height);
                if (SUCCEEDED(t->device->CreateOffscreenPlainSurface(d.Width, d.Height, d.Format, D3DPOOL_SYSTEMMEM, &big, nullptr))) { D3DLOCKED_RECT q; if (SUCCEEDED(t->device->GetRenderTargetData(t->color, big)) && SUCCEEDED(big->LockRect(&q, nullptr, D3DLOCK_READONLY))) { if (FILE* o = shot_open(n)) { for (UINT y = 0; y < d.Height; ++y) fwrite((const uint8_t*)q.pBits + y * q.Pitch, 4, d.Width, o); fclose(o); } big->UnlockRect(); } big->Release(); }
                say("WATCH saved %s, eye %.2f %.2f %.2f, drawn by %s", n + 47, b.x, 0.0f, b.z, way[b.frame & 63].game ? "the game" : "us"); }
            {   // third of the picture black (WATCH_THIRD=1): the first picture of every such stretch is kept
                static const bool third = number("WATCH_THIRD", 0) != 0; static uint32_t before, files; if (third && dark > v.size() / 3) { if (wa.pic[i] > before + 30) { say("WATCH third black, picture %u: %u of %zu points | %s", wa.pic[i], dark, v.size(), flat_tell ? flat_tell() : ""); if (files++ < 60) save_picture(t, "third", wa.pic[i], d); } before = wa.pic[i]; }
            }
            if (dark > v.size() * 8 / 10) { ++wa.black; if (wa.black < 200) say("WATCH black picture %u: %u of %zu points", wa.pic[i], dark, v.size()); }
            if (wa.old[1].size()) { const uint32_t a = away(wa.old[0], v), c = away(wa.old[0], wa.old[1]), e = away(v, wa.old[1]); if (a > 1150 && c > 1150 && e < 400) { ++wa.flash; if (wa.flash < 60) { char n[200]; snprintf(n, sizeof n, "flash-%u.raw", wa.pic[i]); if (FILE* o = shot_open(n)) { for (auto* q : {&wa.old[1], &wa.old[0], &v}) fwrite(q->data(), 4, q->size(), o); fclose(o); } } if (wa.flash < 200) say("WATCH flash in the picture before %u: %u and %u of 2304 points off, the ones around it %u", wa.pic[i], c, a, e); } }
            wa.old[1].swap(wa.old[0]); wa.old[0].swap(v);
        }
    }
    wa.pic[i ^ 1] = b.frame; t->device->StretchRect(t->color, nullptr, wa.small[i ^ 1], nullptr, D3DTEXF_NONE);
}
static void blink(const usm_targets* t)
{
    if (!blink_on || !b.set) return; const int who = swap_n && b.frame / swap_n & 1 ? 1 : 0;  // 0: we, 1: the game
    if (swap_n > 2 && b.frame % swap_n == 0) bl.n = 0; if (b.frame != bl.last + 1) bl.n = 0; bl.last = b.frame;
    D3DSURFACE_DESC d; t->color->GetDesc(&d); if (!bl.copy) { t->device->CreateRenderTarget(d.Width, d.Height, d.Format, D3DMULTISAMPLE_NONE, 0, FALSE, &bl.copy, nullptr); for (auto& m : bl.mem) t->device->CreateOffscreenPlainSurface(d.Width, d.Height, d.Format, D3DPOOL_SYSTEMMEM, &m, nullptr); }
    if (!bl.copy || !bl.mem[2]) return;
    struct told { ~told() { D3DLOCKED_RECT r; auto m = bl.mem[b.frame % 3]; if (!m || FAILED(m->LockRect(&r, nullptr, D3DLOCK_READONLY))) return; uint32_t n = 0; for (int y = 8; y < 720; y += 16) for (int x = 8; x < 1280; x += 16) n += (*(const uint32_t*)((const uint8_t*)r.pBits + y * r.Pitch + x * 4) & 0xFFFFFF) == 0; m->UnlockRect(); if (n > 3000) say("BLACK picture %u by %s: %u of 3600 places, pieces %u, turn %d, new layers %u", b.frame, swap_n && b.frame / swap_n & 1 ? "game" : "us", n, piece_n, g.turn, layer_new); piece_n = layer_new = 0; } } tell;
    t->device->StretchRect(t->color, nullptr, bl.copy, nullptr, D3DTEXF_NONE); if (FAILED(t->device->GetRenderTargetData(bl.copy, bl.mem[b.frame % 3]))) return;
    if (++bl.n < 3) return;
    D3DLOCKED_RECT r[3]; for (uint32_t i = 0; i < 3; ++i) if (FAILED(bl.mem[(b.frame - i + 3) % 3]->LockRect(&r[i], nullptr, D3DLOCK_READONLY))) return;  // 0: now, 1: before, 2: two ago
    uint32_t k = 0, ch = 0; auto gap = [](const uint8_t* p, const uint8_t* q) { int m = 0; for (int i = 0; i < 3; ++i) { const int e = abs(p[i] - q[i]); if (e > m) m = e; } return m; };
    for (UINT y = 0; y < d.Height; ++y) { const uint8_t* p[3]; for (int i = 0; i < 3; ++i) p[i] = (const uint8_t*)r[i].pBits + y * r[i].Pitch; for (UINT x = 0; x < d.Width * 4; x += 4) if (gap(p[0] + x, p[1] + x) > 24) { ++ch; if (gap(p[0] + x, p[2] + x) <= 6) ++k; } }
    static int dumps[2]; static uint32_t last_flash; if (const char* name = getenv("BLOCK_FLASH"); name && k > (uint32_t)atoi(name) && (swap_n > 1 || (ch < k * 2 && b.frame > last_flash + 150)) && dumps[who] < 10) {
        last_flash = b.frame; ++dumps[who]; say("FLASH picture %u by %s: %u pixels, %zu parts, picture %u since the change", b.frame, who ? "game" : "us", k, b.in_slot[(g.turn - 1) % SLOTS].size(), swap_n ? b.frame % swap_n : 0);
        for (int i = 0; i < 3; ++i) { char f[500]; snprintf(f, sizeof f, "flash-%s-%u-%d.raw", who ? "game" : "ours", b.frame, 2 - i); if (FILE* h = shot_open(f)) { for (UINT y = 0; y < d.Height; ++y) fwrite((const uint8_t*)r[i].pBits + y * r[i].Pitch, 1, d.Width * 4, h); fclose(h); } }
    }
    for (uint32_t i = 0; i < 3; ++i) bl.mem[i]->UnlockRect();
    bl.blink[who] += k; bl.change[who] += ch; if (k > bl.most[who]) bl.most[who] = k; ++bl.pictures[who]; bl.all[who].push_back(k);
}
static void blink_report()
{
    if (wa.seen) say("WATCH %u pictures looked at, %u over half dark, %u black, %u flashes, %u times begun anew", wa.seen, wa.half, wa.black, wa.flash, wa.resets);
    if (!blink_on) return;
    for (int w = 0; w < 2; ++w) if (bl.pictures[w]) { auto v = bl.all[w]; std::sort(v.begin(), v.end()); uint32_t big = 0; for (auto k : v) big += k > 2000; say("BLINK %s: %u pictures, pixels that blink: %.1f on average, middle %u, 95%% %u, most %u, pictures over 2000: %u; pixels that change %.0f", w ? swap_layers ? "ours without layers = game" : "game" : "ours", bl.pictures[w], bl.blink[w] / bl.pictures[w], v[v.size() / 2], v[v.size() * 95 / 100], bl.most[w], big, bl.change[w] / bl.pictures[w]); }
}
static void block_report()
{
    if (!b.wanted || !b.pictures) return;
    say("BLOCK %.1f parts a picture, %.3f ms CPU, %zu meshes, %u MB, %u changed; refused a picture: form %.0f shader %.0f holes %.0f new %.0f copy %.0f far %.0f lock %.0f texture %.0f", (double)b.taken / b.pictures, b.cpu / b.pictures, b.meshes.size(), b.used >> 20, b.changed,
        (double)b.refused[0] / b.pictures, (double)b.refused[1] / b.pictures, (double)b.refused[2] / b.pictures, (double)b.refused[3] / b.pictures, (double)b.refused[4] / b.pictures, (double)b.refused[5] / b.pictures, (double)b.refused[6] / b.pictures, (double)b.refused[7] / b.pictures);
    if (ly.on) say("LAYERS %u parts looked at, %zu triangles, %u of them behind another one, highest number %u, %.0f ms so far", ly.parts, ly.tris.size(), ly.behind, ly.most, ly.cpu);
    blink_report(); left_report(); b.taken = b.pictures = 0; b.cpu = 0; memset(b.refused, 0, sizeof b.refused);
}
