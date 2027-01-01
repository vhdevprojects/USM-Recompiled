// BRIDGE_MERGE=1: way for DXVK as released, without waiting for its command thread. We draw into a picture and a depth of our own, handed to the
// card BEFORE the game's commands that follow; then the game's Direct3D lays both over its picture with one full screen triangle strip (colour, oDepth).
// the number of our picture stands in one corner of the depth we hand over; right after laying over, Direct3D copies this corner: did it read the right picture?
static IDirect3DSurface9 *seq_rt[8], *seq_mem; static uint32_t seq, seq_of[8], seq_n, seq_wrong, seq_seen;
static void seq_reset() { for (auto& s : seq_rt) if (s) { s->Release(); s = nullptr; } if (seq_mem) seq_mem->Release(); seq_mem = nullptr; seq_n = 0; }
static void seq_read(IDirect3DDevice9* d)
{
    for (uint32_t i = 0; i < seq_n; ++i) { D3DLOCKED_RECT r; if (FAILED(d->GetRenderTargetData(seq_rt[i], seq_mem)) || FAILED(seq_mem->LockRect(&r, nullptr, D3DLOCK_READONLY))) continue; const float v = *(float*)r.pBits; seq_mem->UnlockRect(); ++seq_seen; if (v != -(float)(1 + seq_of[i])) { ++seq_wrong; say("WRONG NUMBER: Direct3D read %.0f, ours was %.0f", -v - 1, (double)seq_of[i]); } }
    seq_n = 0;
}
struct layer { IDirect3DTexture9 *color, *depth; IDirect3DQuery9 *done, *time[3]; bool used; };
static uint32_t waited; static double lay_ms; static int lay_n;  // time of the picture card for laying over
constexpr int LAYERS = 160;
static struct { bool on; layer l[LAYERS]; int count, turn; uint32_t w, h; VkImage image; VkFormat format; VkDeviceMemory memory; IDirect3DPixelShader9* ps; IDirect3DStateBlock9* all; } mg;
static void merge_reset()
{
    for (auto& l : mg.l) { if (l.color) l.color->Release(); if (l.depth) l.depth->Release(); if (l.done) l.done->Release(); for (auto t : l.time) if (t) t->Release(); l = {}; }
    if (mg.ps) mg.ps->Release(); if (mg.all) mg.all->Release();
    if (mg.image) { vkDestroyImage(g.device, mg.image, nullptr); vkFreeMemory(g.device, mg.memory, nullptr); }
    seq_reset(); mg.ps = nullptr; mg.all = nullptr; mg.image = VK_NULL_HANDLE; mg.memory = VK_NULL_HANDLE; mg.count = mg.turn = 0; mg.w = mg.h = 0;
}
// The same format as the depth of the game: where two surfaces lie on each other, the coarser steps make them equal and the later one wins. With finer steps
// of our own the rounding of each picture would decide (seen as flicker of whole walls)
static bool merge_depth(uint32_t w, uint32_t h)
{
    VkImageCreateInfo i{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO}; i.imageType = VK_IMAGE_TYPE_2D; i.format = mg.format; i.extent = {w, h, 1}; i.mipLevels = i.arrayLayers = 1; i.samples = VK_SAMPLE_COUNT_1_BIT; i.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    if (!good(vkCreateImage(g.device, &i, nullptr, &mg.image), "own depth")) return false;
    VkMemoryRequirements rq; vkGetImageMemoryRequirements(g.device, mg.image, &rq); VkPhysicalDeviceMemoryProperties mp; vkGetPhysicalDeviceMemoryProperties(g.physical, &mp);
    uint32_t k = 0; while (k < mp.memoryTypeCount && !((rq.memoryTypeBits >> k & 1) && (mp.memoryTypes[k].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))) ++k;
    VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO}; a.allocationSize = rq.size; a.memoryTypeIndex = k;
    return good(vkAllocateMemory(g.device, &a, nullptr, &mg.memory), "own depth memory") && good(vkBindImageMemory(g.device, mg.image, mg.memory, 0), "own depth bind");
}
static void merge_draw(IDirect3DDevice9* d, layer& l, bool dry = false, const RECT* part = nullptr);
static bool merge_light;  // HDR: alpha of the layer is the light above white, the game's picture must get 1 as always
static layer* merge_layer(IDirect3DDevice9* d, uint32_t w, uint32_t h, VkFormat depth)
{
    static const DWORD CODE[] = {0xFFFF0200, 0x0200001F, 0x80000000, 0xB0030000, 0x0200001F, 0x90000000, 0xA00F0800, 0x0200001F, 0x90000000, 0xA00F0801,  // dcl t0.xy, 2d s0, 2d s1
        0x03000042, 0x800F0000, 0xB0E40000, 0xA0E40801, 0x03000042, 0x800F0001, 0xB0E40000, 0xA0E40800, 0x01000041, 0x800F0000,                               // depth, colour, nothing drawn here (-1): away
        0x02000001, 0x800F0800, 0x80E40001, 0x02000001, 0x900F0800, 0x80000000, 0x0000FFFF};
    static const DWORD LIGHT[] = {0xFFFF0200, 0x05000051, 0xA00F0000, 0x3F800000, 0x3F800000, 0x3F800000, 0x3F800000, 0x0200001F, 0x80000000, 0xB0030000, 0x0200001F, 0x90000000, 0xA00F0800, 0x0200001F, 0x90000000, 0xA00F0801,
        0x03000042, 0x800F0000, 0xB0E40000, 0xA0E40801, 0x03000042, 0x800F0001, 0xB0E40000, 0xA0E40800, 0x01000041, 0x800F0000, 0x02000001, 0x80080001, 0xA0E40000,  // the same, alpha 1
        0x02000001, 0x800F0800, 0x80E40001, 0x02000001, 0x900F0800, 0x80000000, 0x0000FFFF};
    if (mg.w != w || mg.h != h || mg.format != depth) { idle_all(); merge_reset(); mg.w = w; mg.h = h; mg.format = depth; say("merge: depth format %d", depth); if (!merge_depth(w, h)) { mg.w = 0; return nullptr; } }  // width 0: the next question tries again
    if (!mg.ps && FAILED(d->CreatePixelShader(merge_light ? LIGHT : CODE, &mg.ps))) { say("merge: no pixel shader"); return nullptr; }
    if (!mg.all && FAILED(d->CreateStateBlock(D3DSBT_ALL, &mg.all))) { say("merge: no state block"); return nullptr; }
    for (int i = 0; i < mg.count; ++i) { layer& l = mg.l[(mg.turn + i) % mg.count]; if (!l.used || l.done->GetData(nullptr, 0, 0) == S_OK) { mg.turn = (mg.turn + i + 1) % mg.count; if (l.used && l.time[2]) { UINT64 v[3]; bool ok = true; for (int k = 0; k < 3; ++k) ok = ok && l.time[k]->GetData(&v[k], 8, 0) == S_OK; if (ok && v[2] && v[1] >= v[0]) { lay_ms += (double)(v[1] - v[0]) * 1e3 / (double)v[2]; ++lay_n; } } l.used = false; return &l; } }
    if (mg.count == LAYERS) { layer& l = mg.l[mg.turn]; ++waited; for (const double t0 = ms(); l.done->GetData(nullptr, 0, D3DGETDATA_FLUSH) == S_FALSE && ms() - t0 < 1000;) Sleep(0); mg.turn = (mg.turn + 1) % LAYERS; l.used = false; return &l; }  // the oldest one is the next to be free
    layer& l = mg.l[mg.count];
    if (FAILED(d->CreateTexture(w, h, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &l.color, nullptr)) || FAILED(d->CreateTexture(w, h, 1, D3DUSAGE_RENDERTARGET, D3DFMT_R32F, D3DPOOL_DEFAULT, &l.depth, nullptr)) || FAILED(d->CreateQuery(D3DQUERYTYPE_EVENT, &l.done))) { say("merge: no layer"); if (l.color) l.color->Release(); if (l.depth) l.depth->Release(); if (l.done) l.done->Release(); l = {}; return nullptr; }
    for (int k = 0; k < 3; ++k) d->CreateQuery(k < 2 ? D3DQUERYTYPE_TIMESTAMP : D3DQUERYTYPE_TIMESTAMPFREQ, &l.time[k]);
    // once: DXVK has to be through with both before we use them. It keeps a ColorFill back until the picture is needed for the first time, and that was AFTER our
    // drawing: a whole black picture (depth 0 is in front of everything). So each is copied from once, which makes it carry the fill out, and the card is waited for
    for (auto t : {l.color, l.depth}) {
        IDirect3DSurface9 *s, *one = nullptr; t->GetSurfaceLevel(0, &s); d->ColorFill(s, nullptr, 0); const RECT r{0, 0, 1, 1};
        if (SUCCEEDED(d->CreateRenderTarget(1, 1, t == l.color ? D3DFMT_A8R8G8B8 : D3DFMT_R32F, D3DMULTISAMPLE_NONE, 0, FALSE, &one, nullptr))) { d->StretchRect(s, &r, one, nullptr, D3DTEXF_NONE); one->Release(); } s->Release();
    }
    merge_draw(d, l, true);  // the first use as a texture must be over too: the picture laid over for the first time was black in every single case (DXVK 3.2.1)
    for (const double t0 = ms(); l.done->GetData(nullptr, 0, D3DGETDATA_FLUSH) == S_FALSE && ms() - t0 < 1000;) Sleep(0);
    l.used = false; g.interop->FlushRenderingCommands();
    ++mg.count; ++layer_new; mg.turn = 0; say("merge: layer %d, %ux%u", mg.count, w, h); return &l;
}
static void merge_draw(IDirect3DDevice9* d, layer& l, bool dry, const RECT* part)  // dry: nothing is written, only the pictures are used once
{
    mg.all->Capture();
    d->SetVertexShader(nullptr); d->SetPixelShader(mg.ps); d->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1); d->SetTexture(0, l.color); d->SetTexture(1, l.depth);
    for (DWORD s = 0; s < 2; ++s) for (auto v : std::type_identity_t<const DWORD[8][2]>{{D3DSAMP_MINFILTER, 1}, {D3DSAMP_MAGFILTER, 1}, {D3DSAMP_MIPFILTER, 0}, {D3DSAMP_ADDRESSU, 3}, {D3DSAMP_ADDRESSV, 3}, {D3DSAMP_SRGBTEXTURE, 0}, {D3DSAMP_MAXMIPLEVEL, 0}, {D3DSAMP_MIPMAPLODBIAS, 0}}) d->SetSamplerState(s, (D3DSAMPLERSTATETYPE)v[0], v[1]);
    for (auto v : std::type_identity_t<const DWORD[12][2]>{{D3DRS_ZENABLE, 1}, {D3DRS_ZWRITEENABLE, 1}, {D3DRS_ZFUNC, D3DCMP_LESSEQUAL}, {D3DRS_ALPHABLENDENABLE, 0}, {D3DRS_ALPHATESTENABLE, 0}, {D3DRS_CULLMODE, 1}, {D3DRS_COLORWRITEENABLE, 15}, {D3DRS_STENCILENABLE, 0}, {D3DRS_FOGENABLE, 0}, {D3DRS_SCISSORTESTENABLE, 0}, {D3DRS_SRGBWRITEENABLE, 0}, {D3DRS_CLIPPLANEENABLE, 0}}) d->SetRenderState((D3DRENDERSTATETYPE)v[0], v[1]);
    if (part) { d->SetScissorRect(part); d->SetRenderState(D3DRS_SCISSORTESTENABLE, 1); }
    if (dry) { d->SetRenderState(D3DRS_COLORWRITEENABLE, 0); d->SetRenderState(D3DRS_ZWRITEENABLE, 0); }
    const float w = (float)mg.w, h = (float)mg.h, q[4][6] = {{-0.5f, -0.5f, 0, 1, 0, 0}, {w - 0.5f, -0.5f, 0, 1, 1, 0}, {-0.5f, h - 0.5f, 0, 1, 0, 1}, {w - 0.5f, h - 0.5f, 0, 1, 1, 1}};
    if (l.time[2]) { l.time[2]->Issue(D3DISSUE_END); l.time[0]->Issue(D3DISSUE_END); }
    d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, q, 24);
    if (l.time[2]) l.time[1]->Issue(D3DISSUE_END);
    if (comparing && !dry && seq_n < 8) {
        if (!seq_mem) d->CreateOffscreenPlainSurface(1, 1, D3DFMT_R32F, D3DPOOL_SYSTEMMEM, &seq_mem, nullptr);
        if (!seq_rt[seq_n]) d->CreateRenderTarget(1, 1, D3DFMT_R32F, D3DMULTISAMPLE_NONE, 0, FALSE, &seq_rt[seq_n], nullptr);
        IDirect3DSurface9* z; l.depth->GetSurfaceLevel(0, &z); const RECT one{0, 0, 1, 1}; if (seq_mem && SUCCEEDED(d->StretchRect(z, &one, seq_rt[seq_n], nullptr, D3DTEXF_NONE))) seq_of[seq_n++] = seq; else say("no copy of the number"); z->Release();
    }
    l.done->Issue(D3DISSUE_END); l.used = true;
    mg.all->Apply();
}
static bool merge_record(slot& s, int index, const picture& c, const picture& z)
{
    vkResetFences(g.device, 1, &s.fence); vkResetCommandBuffer(s.cmd, 0);
    VkCommandBufferBeginInfo b{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}; b.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (!good(vkBeginCommandBuffer(s.cmd, &b), "begin")) return false;
    vkCmdResetQueryPool(s.cmd, g.times, index * 2, 2); vkCmdWriteTimestamp2(s.cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, g.times, index * 2);
    VkImageMemoryBarrier2 m[3]{}; const VkImage im[3] = {c.image, z.image, mg.image};
    for (int i = 0; i < 3; ++i) {
        m[i].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2; m[i].srcStageMask = m[i].dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT; m[i].srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT; m[i].dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
        m[i].srcQueueFamilyIndex = m[i].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; m[i].image = im[i]; m[i].oldLayout = VK_IMAGE_LAYOUT_UNDEFINED; m[i].newLayout = i == 2 ? DA : CA; m[i].subresourceRange = {(VkImageAspectFlags)(i == 2 ? VK_IMAGE_ASPECT_DEPTH_BIT | (has_stencil(mg.format) ? VK_IMAGE_ASPECT_STENCIL_BIT : 0) : VK_IMAGE_ASPECT_COLOR_BIT), 0, 1, 0, 1};
    }
    VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; d.imageMemoryBarrierCount = 3; d.pImageMemoryBarriers = m; vkCmdPipelineBarrier2(s.cmd, &d);
    VkRenderingAttachmentInfo a[3]{};
    for (int i = 0; i < 3; ++i) {
        a[i].sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO; a[i].imageView = view_of(s, im[i], i == 2 ? mg.format : i ? VK_FORMAT_R32_SFLOAT : c.info.format, 1, i == 2 ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT);
        a[i].imageLayout = m[i].newLayout; a[i].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; a[i].storeOp = i == 2 ? VK_ATTACHMENT_STORE_OP_DONT_CARE : VK_ATTACHMENT_STORE_OP_STORE;
    }
    a[1].clearValue.color.float32[0] = -1; a[2].clearValue.depthStencil.depth = 1;
    VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO}; ri.renderArea = {{0, 0}, {mg.w, mg.h}}; ri.layerCount = 1; ri.colorAttachmentCount = 2; ri.pColorAttachments = a; ri.pDepthAttachment = a + 2;
    vkCmdBeginRendering(s.cmd, &ri); draw_inside(s, s.cmd);
    { VkClearAttachment k{VK_IMAGE_ASPECT_COLOR_BIT, 1, {}}; k.clearValue.color.float32[0] = -(float)(1 + ++seq); const VkClearRect kr{{{0, 0}, {1, 1}}, 0, 1}; vkCmdClearAttachments(s.cmd, 1, &k, 1, &kr); }
    vkCmdEndRendering(s.cmd);
    for (int i = 0; i < 2; ++i) { m[i].oldLayout = CA; m[i].newLayout = i ? z.layout : c.layout; }
    d.imageMemoryBarrierCount = 2; vkCmdPipelineBarrier2(s.cmd, &d);
    vkCmdWriteTimestamp2(s.cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, g.times, index * 2 + 1);
    return good(vkEndCommandBuffer(s.cmd), "end");
}
static void formats(VkFormat color, VkFormat depth);
static bool merge_world(slot& s, int index, const usm_frame* f, const usm_targets* t)
{
    const double t0 = ms(); picture game; if (!picture_of(t->depth, game)) return false; layer* l = merge_layer(t->device, f->width, f->height, number("BRIDGE_DEPTH32", 0) ? VK_FORMAT_D32_SFLOAT : game.info.format); if (!l) return false;
    picture c, z; if (!picture_of(l->color, c) || !picture_of(l->depth, z)) return false;
    formats(c.info.format, mg.format);
    ++piece_n; s.frame = *f; s.color = c.info.format; s.depth = mg.format; s.by_event = false; block_frame(s);
    if (!merge_record(s, index, c, z)) return false;
    static const int wait = number("BRIDGE_SYNC", 0); if (wait) g.interop->FlushRenderingCommands();  // try-out: everything the game has said so far (uploads) goes first
    const double t1 = ms(); g.interop->LockSubmissionQueue(); s.waiting = submit(s); g.interop->ReleaseSubmissionQueue();
    const double t2 = ms(); merge_draw(t->device, *l); cost[0] += ms() - t2; cost[1] += t1 - t0; cost[2] += t2 - t1; return true;  // "flush" in the figures: the laying over
}
