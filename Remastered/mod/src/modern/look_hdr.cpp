// HDR output, see look_hdr.h.

#include "look_hdr.h"
#include "ini_store.h"
#include "render_choice_api.h"

#include <d3d11.h>
#include <d3dcommon.h>
#include <dxgi1_6.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

namespace look_hdr {

namespace {

constexpr char HDR_HLSL[] = R"hlsl(
sampler2D s0 : register(s0);  // back buffer
sampler2D s1 : register(s1);  // picture of the world before the HUD, alpha: light amount
float4 g_size : register(c0);
float4 g_out : register(c1);  // paper white (1 = 80 nits), brightest light in paper whites, exponent, 1 = there is a light amount

void vs_main(float4 p : POSITION, float2 t : TEXCOORD0, out float4 op : POSITION, out float2 ot : TEXCOORD0)
{
    op = p;
    ot = t;
}

float4 ps_main(float2 uv : TEXCOORD0) : COLOR
{
    float3 c = tex2Dlod(s0, float4(uv, 0, 0)).rgb;
    float light = 0;
    [branch] if (g_out.w > 0.5) {
        float4 world = tex2Dlod(s1, float4(uv, 0, 0));
        float3 gap = abs(c - world.rgb);
        // whatever lies in front of the world (HUD, menus, fades) keeps its brightness
        light = world.a * saturate(1.3 - 14 * max(gap.r, max(gap.g, gap.b)));
        // finer than the steps of the picture, otherwise bright gradients would show them
        c += light * (frac(52.9829189 * frac(dot(uv * g_size.zw, float2(0.06711056, 0.00583715)))) - 0.5) / 255;
    }
    return float4(pow(saturate(c), g_out.z) * g_out.x * (1 + (g_out.y - 1) * light * light), 1);
}
)hlsl";

constexpr GUID ID_FACTORY2{0x50c83a1c, 0xe072, 0x4c48, {0x87, 0xb0, 0x36, 0x30, 0xfa, 0x36, 0xa6, 0xd0}};
constexpr GUID ID_FACTORY5{0x7632e1f5, 0xee65, 0x4dca, {0x87, 0xfd, 0x84, 0xcd, 0x75, 0xf8, 0x83, 0x8d}};
constexpr GUID ID_OUTPUT6{0x068346e8, 0xaaec, 0x4b84, {0xad, 0xd7, 0x13, 0x7f, 0x51, 0x3f, 0x77, 0xa1}};
constexpr GUID ID_SWAP3{0x94d99bdb, 0xf1f8, 0x4ab0, {0xb2, 0x36, 0x7d, 0xa0, 0x17, 0x0e, 0xda, 0xb1}};
constexpr GUID ID_DXGI_DEVICE1{0x77db970f, 0x6276, 0x48ba, {0xba, 0x28, 0x07, 0x01, 0x43, 0xb4, 0x39, 0x2c}};
constexpr GUID ID_TEXTURE{0x6f15aaf2, 0xd208, 0x4e89, {0x9a, 0xb4, 0x48, 0x95, 0x35, 0xd3, 0x4f, 0x9c}};

constexpr auto POOL_MANAGED_EX = static_cast<D3DPOOL>(6);

struct settings_t {
    bool enabled = false;
    bool flip = false;       // [Render] FlipOutput: this way out for the ordinary picture as well
    int paper_white = 0;     // nits, 0 = as set in Windows
    int peak = 0;            // nits, 0 = what the display can do
    float strength = 1;
    float gamma = 2.2f;
};

settings_t g_settings;

struct display_t {
    bool found = false;
    bool hdr = false;
    float max = 0;       // nits
    float paper = 0;     // nits, white of ordinary programs in Windows
};

IDirect3DDevice9Vtbl g_original{};   // Direct3D itself
IDirect3DDevice9Vtbl g_below{};      // entries that were in the table before the pools were translated
IDirect3DDevice9 *g_device = nullptr;
HWND g_window = nullptr;
bool g_vsync = false;
bool g_failed = false;
bool g_wide = false;  // the output is HDR, otherwise the ordinary picture as it is

ID3D11Device *g_d11 = nullptr;
ID3D11DeviceContext *g_context = nullptr;
IDXGIFactory2 *g_factory = nullptr;
IDXGISwapChain3 *g_chain = nullptr;
bool g_tearing = false;
display_t g_display;
DWORD g_checked = 0;

IDirect3DVertexShader9 *g_vertex = nullptr;
IDirect3DPixelShader9 *g_pixel = nullptr;
IDirect3DStateBlock9 *g_states = nullptr;
IDirect3DQuery9 *g_done = nullptr;
UINT g_width = 0;
UINT g_height = 0;

struct target {
    IDirect3DTexture9 *texture = nullptr;
    IDirect3DSurface9 *surface = nullptr;
};

target g_copy;     // back buffer as a texture
target g_light;
target g_shared;
ID3D11Texture2D *g_opened = nullptr;
bool g_lit = false;  // ps_light has run for this picture

std::string game_file(const char *name)
{
    char path[MAX_PATH]{};
    GetModuleFileNameA(nullptr, path, MAX_PATH - 1);
    std::string result{path};
    const auto pos = result.find_last_of("\\/");
    return result.substr(0, pos == std::string::npos ? 0 : pos + 1) + name;
}

void log_line(const char *format, ...)
{
    if (FILE *file = std::fopen(game_file("usm_modern.log").c_str(), "a")) {
        std::fprintf(file, "%10lu [Hdr] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

template <typename T>
void release(T *&object)
{
    if (object != nullptr) {
        object->lpVtbl->Release(object);
        object = nullptr;
    }
}

template <typename T>
T symbol(const char *library, const char *name)
{
    const auto module = LoadLibraryA(library);
    return module != nullptr ? reinterpret_cast<T>(reinterpret_cast<void *>(GetProcAddress(module, name))) : nullptr;
}

// White of ordinary programs on this display, 0 if unknown
float windows_white(const WCHAR *gdi_name)
{
    UINT32 paths = 0, modes = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &paths, &modes) != ERROR_SUCCESS) {
        return 0;
    }
    std::vector<DISPLAYCONFIG_PATH_INFO> path(paths);
    std::vector<DISPLAYCONFIG_MODE_INFO> mode(modes);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &paths, path.data(), &modes, mode.data(), nullptr) != ERROR_SUCCESS) {
        return 0;
    }
    for (UINT32 i = 0; i < paths; ++i) {
        DISPLAYCONFIG_SOURCE_DEVICE_NAME name{};
        name.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
        name.header.size = sizeof(name);
        name.header.adapterId = path[i].sourceInfo.adapterId;
        name.header.id = path[i].sourceInfo.id;
        if (DisplayConfigGetDeviceInfo(&name.header) != ERROR_SUCCESS || lstrcmpW(name.viewGdiDeviceName, gdi_name) != 0) {
            continue;
        }
        struct {
            DISPLAYCONFIG_DEVICE_INFO_HEADER header;
            ULONG level;  // 1000 = 80 nits
        } white{};
        white.header.type = static_cast<DISPLAYCONFIG_DEVICE_INFO_TYPE>(11);  // DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL
        white.header.size = sizeof(white);
        white.header.adapterId = path[i].targetInfo.adapterId;
        white.header.id = path[i].targetInfo.id;
        if (DisplayConfigGetDeviceInfo(&white.header) == ERROR_SUCCESS) {
            return static_cast<float>(white.level) * 0.08f;
        }
    }
    return 0;
}

// The display that shows the window. Only reads, no setting is changed
display_t read_display(HWND window)
{
    display_t result;
    using create_t = HRESULT(WINAPI *)(REFIID, void **);
    const auto create = symbol<create_t>("dxgi.dll", "CreateDXGIFactory1");
    IDXGIFactory2 *factory = nullptr;
    if (create == nullptr || FAILED(create(ID_FACTORY2, reinterpret_cast<void **>(&factory)))) {
        return result;
    }
    const auto monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    IDXGIAdapter1 *adapter = nullptr;
    for (UINT a = 0; !result.found && factory->lpVtbl->EnumAdapters1(factory, a, &adapter) == S_OK; ++a) {
        IDXGIOutput *output = nullptr;
        for (UINT o = 0; !result.found && adapter->lpVtbl->EnumOutputs(adapter, o, &output) == S_OK; ++o) {
            IDXGIOutput6 *six = nullptr;
            DXGI_OUTPUT_DESC1 desc{};
            if (SUCCEEDED(output->lpVtbl->QueryInterface(output, ID_OUTPUT6, reinterpret_cast<void **>(&six))) &&
                SUCCEEDED(six->lpVtbl->GetDesc1(six, &desc)) && desc.Monitor == monitor) {
                result.found = true;
                result.hdr = desc.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;
                result.max = desc.MaxLuminance;
                result.paper = windows_white(desc.DeviceName);
            }
            release(six);
            release(output);
        }
        release(adapter);
    }
    release(factory);
    return result;
}

void read_settings()
{
    const auto ini = game_file("usm_modern.ini");
    const auto number = [&ini](const char *name, int fallback) {
        return static_cast<int>(GetPrivateProfileIntA("Hdr", name, fallback, ini.c_str()));
    };
    g_settings.enabled = number("Enabled", 0) != 0;
    // 64 bit version (host64.ini): an "on" from the 32 bit version does not count for its new picture. Once, then the player decides
    if (number("Chosen", 0) == 0 && GetFileAttributesA(game_file("host64.ini").c_str()) != INVALID_FILE_ATTRIBUTES) {
        if (g_settings.enabled) {
            ini_store::set("Hdr", "Enabled", "0");
            log_line("off once, the old setting comes from before this version. Switch it on in Options > Screen");
        }
        ini_store::set("Hdr", "Chosen", "1");
        g_settings.enabled = false;
    }
    g_settings.flip = GetPrivateProfileIntA("Render", "FlipOutput", 0, ini.c_str()) != 0;
    g_settings.paper_white = std::clamp(number("PaperWhite", 0), 0, 500);
    g_settings.peak = std::clamp(number("Peak", 0), 0, 4000);
    g_settings.strength = static_cast<float>(std::clamp(number("Strength", 100), 0, 100)) * 0.01f;
    g_settings.gamma = static_cast<float>(std::clamp(number("Gamma", 220), 180, 260)) * 0.01f;
}

// ---------------------------------------------------------------------------------------------
// A Direct3D 9Ex device refuses D3DPOOL_MANAGED. The game and all modules use it, so it is translated here.

D3DPOOL pool_of(D3DPOOL pool)
{
    return pool == D3DPOOL_MANAGED ? POOL_MANAGED_EX : pool;
}

HRESULT WINAPI create_texture(IDirect3DDevice9 *dev, UINT w, UINT h, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool,
                              IDirect3DTexture9 **out, HANDLE *shared)
{
    return g_below.CreateTexture(dev, w, h, levels, usage, format, pool_of(pool), out, shared);
}

HRESULT WINAPI create_volume(IDirect3DDevice9 *dev, UINT w, UINT h, UINT d, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool,
                             IDirect3DVolumeTexture9 **out, HANDLE *shared)
{
    return g_below.CreateVolumeTexture(dev, w, h, d, levels, usage, format, pool_of(pool), out, shared);
}

HRESULT WINAPI create_cube(IDirect3DDevice9 *dev, UINT size, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool,
                           IDirect3DCubeTexture9 **out, HANDLE *shared)
{
    return g_below.CreateCubeTexture(dev, size, levels, usage, format, pool_of(pool), out, shared);
}

HRESULT WINAPI create_vertices(IDirect3DDevice9 *dev, UINT length, DWORD usage, DWORD fvf, D3DPOOL pool,
                               IDirect3DVertexBuffer9 **out, HANDLE *shared)
{
    return g_below.CreateVertexBuffer(dev, length, usage, fvf, pool_of(pool), out, shared);
}

HRESULT WINAPI create_indices(IDirect3DDevice9 *dev, UINT length, DWORD usage, D3DFORMAT format, D3DPOOL pool,
                              IDirect3DIndexBuffer9 **out, HANDLE *shared)
{
    return g_below.CreateIndexBuffer(dev, length, usage, format, pool_of(pool), out, shared);
}

// ---------------------------------------------------------------------------------------------
// Direct3D 11 side

bool open_output(UINT width, UINT height)
{
    using create_t = HRESULT(WINAPI *)(IDXGIAdapter *, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL *, UINT, UINT,
                                       ID3D11Device **, D3D_FEATURE_LEVEL *, ID3D11DeviceContext **);
    const auto create = symbol<create_t>("d3d11.dll", "D3D11CreateDevice");
    // The shared texture has to live on the same card
    LUID luid{};
    IDXGIAdapter1 *adapter = nullptr;
    IDXGIFactory2 *factory = nullptr;
    using factory_t = HRESULT(WINAPI *)(REFIID, void **);
    const auto create_factory = symbol<factory_t>("dxgi.dll", "CreateDXGIFactory1");
    IDirect3D9 *d3d = nullptr;
    if (create == nullptr || create_factory == nullptr || FAILED(create_factory(ID_FACTORY2, reinterpret_cast<void **>(&factory)))) {
        return false;
    }
    if (SUCCEEDED(IDirect3DDevice9_GetDirect3D(g_device, &d3d))) {
        reinterpret_cast<IDirect3D9Ex *>(d3d)->lpVtbl->GetAdapterLUID(reinterpret_cast<IDirect3D9Ex *>(d3d), D3DADAPTER_DEFAULT, &luid);
        release(d3d);
    }
    for (UINT i = 0; factory->lpVtbl->EnumAdapters1(factory, i, &adapter) == S_OK; ++i) {
        DXGI_ADAPTER_DESC1 desc{};
        adapter->lpVtbl->GetDesc1(adapter, &desc);
        if (std::memcmp(&desc.AdapterLuid, &luid, sizeof(luid)) == 0) {
            break;
        }
        release(adapter);
    }
    release(factory);
    if (adapter == nullptr) {
        return false;
    }

    auto result = create(reinterpret_cast<IDXGIAdapter *>(adapter), D3D_DRIVER_TYPE_UNKNOWN, nullptr, D3D11_CREATE_DEVICE_SINGLETHREADED,
                         nullptr, 0, D3D11_SDK_VERSION, &g_d11, nullptr, &g_context);
    if (SUCCEEDED(result)) {
        result = adapter->lpVtbl->GetParent(adapter, ID_FACTORY2, reinterpret_cast<void **>(&g_factory));
    }
    release(adapter);
    if (FAILED(result)) {
        log_line("Direct3D 11 is not available (0x%08lX)", static_cast<unsigned long>(result));
        return false;
    }

    IDXGIFactory5 *five = nullptr;
    BOOL tearing = FALSE;
    if (SUCCEEDED(g_factory->lpVtbl->QueryInterface(g_factory, ID_FACTORY5, reinterpret_cast<void **>(&five)))) {
        five->lpVtbl->CheckFeatureSupport(five, DXGI_FEATURE_PRESENT_ALLOW_TEARING, &tearing, sizeof(tearing));
        release(five);
    }
    g_tearing = tearing != FALSE;

    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = width;
    desc.Height = height;
    desc.Format = g_wide ? DXGI_FORMAT_R16G16B16A16_FLOAT : DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 3;
    desc.Scaling = DXGI_SCALING_STRETCH;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    desc.Flags = g_tearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;
    IDXGISwapChain1 *chain = nullptr;
    result = g_factory->lpVtbl->CreateSwapChainForHwnd(g_factory, reinterpret_cast<IUnknown *>(g_d11), g_window, &desc, nullptr, nullptr, &chain);
    if (SUCCEEDED(result)) {
        result = chain->lpVtbl->QueryInterface(chain, ID_SWAP3, reinterpret_cast<void **>(&g_chain));
        release(chain);
    }
    if (SUCCEEDED(result) && g_wide) {
        result = g_chain->lpVtbl->SetColorSpace1(g_chain, DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709);
    }
    if (FAILED(result)) {
        log_line("no output (0x%08lX)", static_cast<unsigned long>(result));
        release(g_chain);
        return false;
    }
    g_factory->lpVtbl->MakeWindowAssociation(g_factory, g_window, DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER);
    IDXGIDevice1 *device = nullptr;
    if (SUCCEEDED(g_d11->lpVtbl->QueryInterface(g_d11, ID_DXGI_DEVICE1, reinterpret_cast<void **>(&device)))) {
        device->lpVtbl->SetMaximumFrameLatency(device, 1);
        release(device);
    }
    return true;
}

void close_output()
{
    release(g_opened);
    release(g_chain);
    release(g_factory);
    release(g_context);
    release(g_d11);
}

bool compile_shaders()
{
    using compile_t = HRESULT(WINAPI *)(const void *, SIZE_T, const char *, const void *, void *, const char *, const char *,
                                        UINT, UINT, ID3DBlob **, ID3DBlob **);
    const auto compile = symbol<compile_t>("d3dcompiler_47.dll", "D3DCompile");
    if (compile == nullptr) {
        return false;
    }
    for (int i = 0; i < 2; ++i) {
        ID3DBlob *code = nullptr;
        ID3DBlob *errors = nullptr;
        bool ok = SUCCEEDED(compile(HDR_HLSL, sizeof(HDR_HLSL) - 1, "hdr", nullptr, nullptr, i == 0 ? "vs_main" : "ps_main",
                                    i == 0 ? "vs_3_0" : "ps_3_0", 1u << 15, 0, &code, &errors));
        if (ok) {
            const auto *data = static_cast<const DWORD *>(code->lpVtbl->GetBufferPointer(code));
            ok = SUCCEEDED(i == 0 ? g_original.CreateVertexShader(g_device, data, &g_vertex) : g_original.CreatePixelShader(g_device, data, &g_pixel));
        } else {
            log_line("%s", errors != nullptr ? static_cast<const char *>(errors->lpVtbl->GetBufferPointer(errors)) : "shader does not compile");
        }
        release(code);
        release(errors);
        if (!ok) {
            return false;
        }
    }
    return true;
}

bool create_target(IDirect3DDevice9 *dev, target &t, D3DFORMAT format, HANDLE *shared)
{
    return t.surface != nullptr ||
           (SUCCEEDED(g_original.CreateTexture(dev, g_width, g_height, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &t.texture, shared)) &&
            SUCCEEDED(IDirect3DTexture9_GetSurfaceLevel(t.texture, 0, &t.surface)));
}

// Everything that depends on the size of the picture
bool prepare(IDirect3DDevice9 *dev, IDirect3DSurface9 *back_buffer)
{
    D3DSURFACE_DESC desc{};
    IDirect3DSurface9_GetDesc(back_buffer, &desc);
    if (g_shared.surface != nullptr && desc.Width == g_width && desc.Height == g_height) {
        return true;
    }
    release_targets();
    g_width = desc.Width;
    g_height = desc.Height;

    HANDLE handle = nullptr;
    if ((g_wide && (!create_target(dev, g_copy, D3DFMT_A8R8G8B8, nullptr) || FAILED(g_original.CreateStateBlock(dev, D3DSBT_ALL, &g_states)))) ||
        !create_target(dev, g_shared, g_wide ? D3DFMT_A16B16G16R16F : D3DFMT_A8R8G8B8, &handle) || FAILED(g_original.CreateQuery(dev, D3DQUERYTYPE_EVENT, &g_done))) {
        return false;
    }
    auto result = g_d11->lpVtbl->OpenSharedResource(g_d11, handle, ID_TEXTURE, reinterpret_cast<void **>(&g_opened));
    DXGI_SWAP_CHAIN_DESC1 now{};
    g_chain->lpVtbl->GetDesc1(g_chain, &now);
    if (SUCCEEDED(result) && (now.Width != g_width || now.Height != g_height)) {
        result = g_chain->lpVtbl->ResizeBuffers(g_chain, 0, g_width, g_height, DXGI_FORMAT_UNKNOWN, now.Flags);
        if (SUCCEEDED(result) && g_wide) {
            result = g_chain->lpVtbl->SetColorSpace1(g_chain, DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709);
        }
    }
    if (FAILED(result)) {
        log_line("hand-over not possible (0x%08lX)", static_cast<unsigned long>(result));
    }
    return SUCCEEDED(result);
}

void draw(IDirect3DDevice9 *dev)
{
    const bool hdr = g_display.hdr;
    const float paper = !hdr ? 80.0f : g_settings.paper_white > 0 ? static_cast<float>(g_settings.paper_white) : g_display.paper > 0 ? g_display.paper : 200.0f;
    const float peak = g_settings.peak > 0 ? static_cast<float>(g_settings.peak) : g_display.max > 0 ? std::min(g_display.max, 2000.0f) : 600.0f;
    const bool light = hdr && g_lit && g_light.texture != nullptr;
    const float constants[2][4] = {
        {1.0f / static_cast<float>(g_width), 1.0f / static_cast<float>(g_height), static_cast<float>(g_width), static_cast<float>(g_height)},
        {paper / 80.0f, 1 + (std::max(peak / paper, 1.0f) - 1) * g_settings.strength, g_settings.gamma, light ? 1.0f : 0.0f}};

    for (const auto &[state, value] : std::initializer_list<std::pair<D3DRENDERSTATETYPE, DWORD>>{
             {D3DRS_ZENABLE, FALSE}, {D3DRS_ZWRITEENABLE, FALSE}, {D3DRS_ALPHABLENDENABLE, FALSE},
             {D3DRS_ALPHATESTENABLE, FALSE}, {D3DRS_STENCILENABLE, FALSE}, {D3DRS_CULLMODE, D3DCULL_NONE},
             {D3DRS_SCISSORTESTENABLE, FALSE}, {D3DRS_FOGENABLE, FALSE}, {D3DRS_SRGBWRITEENABLE, FALSE},
             {D3DRS_CLIPPLANEENABLE, 0}, {D3DRS_FILLMODE, D3DFILL_SOLID}, {D3DRS_COLORWRITEENABLE, 15}}) {
        g_original.SetRenderState(dev, state, value);
    }
    IDirect3DTexture9 *inputs[2] = {g_copy.texture, light ? g_light.texture : nullptr};
    for (DWORD i = 0; i < 2; ++i) {
        g_original.SetTexture(dev, i, reinterpret_cast<IDirect3DBaseTexture9 *>(inputs[i]));
        g_original.SetSamplerState(dev, i, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        g_original.SetSamplerState(dev, i, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        g_original.SetSamplerState(dev, i, D3DSAMP_MINFILTER, D3DTEXF_POINT);
        g_original.SetSamplerState(dev, i, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
        g_original.SetSamplerState(dev, i, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
        g_original.SetSamplerState(dev, i, D3DSAMP_SRGBTEXTURE, FALSE);
    }
    const D3DVIEWPORT9 view{0, 0, g_width, g_height, 0.0f, 1.0f};
    g_original.SetViewport(dev, &view);
    g_original.SetFVF(dev, D3DFVF_XYZW | D3DFVF_TEX1);
    g_original.SetVertexShader(dev, g_vertex);
    g_original.SetPixelShader(dev, g_pixel);
    g_original.SetPixelShaderConstantF(dev, 0, constants[0], 2);
    const float x = -1.0f / static_cast<float>(g_width);
    const float y = 1.0f / static_cast<float>(g_height);
    const float quad[4][6] = {{-1 + x, 1 + y, 0, 1, 0, 0}, {1 + x, 1 + y, 0, 1, 1, 0}, {-1 + x, -1 + y, 0, 1, 0, 1}, {1 + x, -1 + y, 0, 1, 1, 1}};
    g_original.DrawPrimitiveUP(dev, D3DPT_TRIANGLESTRIP, 2, quad, sizeof(quad[0]));
}

// Has the user switched HDR on or off, or moved the window?
void follow_display()
{
    if (g_checked != 0 && GetTickCount() - g_checked < 2000) {
        return;
    }
    const bool first = g_checked == 0;
    g_checked = std::max<DWORD>(GetTickCount(), 1);
    static HMONITOR s_monitor = nullptr;
    const auto monitor = MonitorFromWindow(g_window, MONITOR_DEFAULTTONEAREST);
    static IDXGIFactory2 *s_factory = nullptr;  // tells whether anything has changed since it was made
    if (!first && monitor == s_monitor && s_factory != nullptr && s_factory->lpVtbl->IsCurrent(s_factory)) {
        return;
    }
    s_monitor = monitor;
    release(s_factory);
    using create_t = HRESULT(WINAPI *)(REFIID, void **);
    if (const auto create = symbol<create_t>("dxgi.dll", "CreateDXGIFactory1"); create != nullptr) {
        create(ID_FACTORY2, reinterpret_cast<void **>(&s_factory));
    }
    g_display = read_display(g_window);
    log_line("display: HDR %s, brightest %.0f nits, white of Windows %.0f nits", g_display.hdr ? "on" : "off",
             static_cast<double>(g_display.max), static_cast<double>(g_display.paper));
}

void give_up(const char *why, HRESULT result)
{
    log_line("%s (0x%08lX), going on the ordinary way", why, static_cast<unsigned long>(result));
    g_failed = true;
    release_targets();
    close_output();
}

// The picture is in g_shared: Direct3D 11 shows it
bool hand_over(HRESULT &result)
{
    // Both devices have a queue of their own: the picture has to be finished before the other one reads it
    IDirect3DQuery9_Issue(g_done, D3DISSUE_END);
    const auto start = GetTickCount();
    HRESULT waiting;
    while ((waiting = IDirect3DQuery9_GetData(g_done, nullptr, 0, D3DGETDATA_FLUSH)) == S_FALSE && GetTickCount() - start < 500) {
        SwitchToThread();
    }

    ID3D11Texture2D *to = nullptr;
    auto shown = g_chain->lpVtbl->GetBuffer(g_chain, 0, ID_TEXTURE, reinterpret_cast<void **>(&to));
    if (SUCCEEDED(shown)) {
        g_context->lpVtbl->CopyResource(g_context, reinterpret_cast<ID3D11Resource *>(to), reinterpret_cast<ID3D11Resource *>(g_opened));
        release(to);
        shown = g_chain->lpVtbl->Present(g_chain, g_vsync ? 1 : 0, !g_vsync && g_tearing ? DXGI_PRESENT_ALLOW_TEARING : 0);
    }
    if (FAILED(shown)) {
        give_up("output failed", shown);
        return false;
    }
    result = D3D_OK;
    return true;
}

}  // namespace

chance possible()
{
    static display_t s_display;
    static DWORD s_asked = 0;
    if (const DWORD now = GetTickCount(); s_asked == 0 || now - s_asked > 5000) {
        s_display = read_display(g_window != nullptr ? g_window : GetActiveWindow());
        s_asked = now | 1;
    }
    return !s_display.found ? chance::not_here : s_display.hdr ? chance::yes : chance::windows_off;
}

IDirect3DDevice9 *create_device(HWND window, DWORD flags, D3DPRESENT_PARAMETERS &params)
{
    read_settings();
    if (!g_settings.enabled && !g_settings.flip) {
        return nullptr;
    }
    if (!params.Windowed || params.MultiSampleType != D3DMULTISAMPLE_NONE) {
        log_line("HDR and FlipOutput need [Render] Borderless=1 and no MSAA, going on without them");
        return nullptr;
    }
    if (g_settings.enabled) {
        g_display = read_display(window);
        if (!g_display.found) {
            log_line("HDR is not available in this version of the game or on this system, going on without HDR");
        } else if (!g_display.hdr) {
            log_line("Windows has no HDR switched on for this display, going on without HDR");
        }
    }
    g_wide = g_settings.enabled && g_display.found && g_display.hdr;
    if (!g_wide && !g_settings.flip) {
        return nullptr;
    }

    using create_t = HRESULT(WINAPI *)(UINT, IDirect3D9Ex **);
    const auto create = symbol<create_t>("d3d9.dll", "Direct3DCreate9Ex");
    IDirect3D9Ex *d3d = nullptr;
    if (create == nullptr || FAILED(create(D3D_SDK_VERSION, &d3d))) {
        return nullptr;
    }
    IDirect3DDevice9 *dev = nullptr;
    auto wanted = params;
    const auto result = d3d->lpVtbl->CreateDevice(d3d, D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window, flags, &wanted, &dev);
    release(d3d);
    if (FAILED(result)) {
        log_line("no Direct3D 9Ex device (0x%08lX), going on the ordinary way", static_cast<unsigned long>(result));
        return nullptr;
    }

    // Loaded resources have to work on it, and the output has to exist. Otherwise the ordinary device follows
    g_device = dev;
    g_window = window;
    g_vsync = params.PresentationInterval == D3DPRESENT_INTERVAL_ONE;
    g_original = *dev->lpVtbl;
    IDirect3DTexture9 *probe = nullptr;
    const bool pool = SUCCEEDED(g_original.CreateTexture(dev, 64, 64, 0, 0, D3DFMT_DXT1, POOL_MANAGED_EX, &probe, nullptr));
    release(probe);
    if (!pool || (g_wide && !compile_shaders()) || !open_output(wanted.BackBufferWidth, wanted.BackBufferHeight)) {
        log_line("not possible here, going on the ordinary way");
        close_output();
        release(g_vertex);
        release(g_pixel);
        g_device = nullptr;
        release(dev);
        return nullptr;
    }
    params = wanted;
    if (g_wide) {
        log_line("on: %ux%u, brightest %.0f nits, white of Windows %.0f nits", wanted.BackBufferWidth, wanted.BackBufferHeight,
                 static_cast<double>(g_display.max), static_cast<double>(g_display.paper));
    } else {
        log_line("ordinary picture through the flip chain: %ux%u, vertical sync %s, tearing %s", wanted.BackBufferWidth, wanted.BackBufferHeight,
                 g_vsync ? "on" : "off", g_tearing ? "possible" : "not possible");
    }
    return dev;
}

void attach(IDirect3DDevice9 *dev, const IDirect3DDevice9Vtbl &)
{
    if (dev == nullptr || dev != g_device) {
        return;
    }
    auto &table = *dev->lpVtbl;
    DWORD old = 0;
    if (!VirtualProtect(&table, sizeof(table), PAGE_EXECUTE_READWRITE, &old)) {
        return;
    }
    g_below = table;
    table.CreateTexture = create_texture;
    table.CreateVolumeTexture = create_volume;
    table.CreateCubeTexture = create_cube;
    table.CreateVertexBuffer = create_vertices;
    table.CreateIndexBuffer = create_indices;
    VirtualProtect(&table, sizeof(table), old, &old);
}

bool wide()
{
    return g_chain != nullptr && !g_failed && g_wide;
}

bool active()
{
    return g_chain != nullptr && !g_failed && g_wide && g_display.hdr && g_settings.strength > 0;
}

IDirect3DSurface9 *light_target(IDirect3DDevice9 *dev, UINT width, UINT height)
{
    if (!active() || g_shared.surface == nullptr || width != g_width || height != g_height || !create_target(dev, g_light, D3DFMT_A8R8G8B8, nullptr)) {
        return nullptr;
    }
    g_lit = true;
    return g_light.surface;
}

bool present(IDirect3DDevice9 *dev, HRESULT &result)
{
    if (g_chain == nullptr || g_failed || dev != g_device) {
        return false;
    }

    if (g_wide) {
        follow_display();
    }
    // Present of Direct3D 9 is not called on this way: a host that wraps it learns here that the picture is finished, before it is copied
    usm_look_state()->showing = 1;
    g_original.TestCooperativeLevel(dev);
    usm_look_state()->showing = 0;
    IDirect3DSurface9 *back_buffer = nullptr;
    if (FAILED(g_original.GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back_buffer)) || !prepare(dev, back_buffer)) {
        release(back_buffer);
        give_up("no targets", E_FAIL);
        return false;
    }

    if (!g_wide) {
        g_original.StretchRect(dev, back_buffer, nullptr, g_shared.surface, nullptr, D3DTEXF_NONE);
        release(back_buffer);
        return hand_over(result);
    }

    IDirect3DSurface9 *old_target = nullptr;
    IDirect3DSurface9 *old_depth = nullptr;
    g_original.GetRenderTarget(dev, 0, &old_target);
    g_original.GetDepthStencilSurface(dev, &old_depth);
    IDirect3DStateBlock9_Capture(g_states);
    g_original.StretchRect(dev, back_buffer, nullptr, g_copy.surface, nullptr, D3DTEXF_NONE);
    release(back_buffer);
    if (SUCCEEDED(g_original.BeginScene(dev))) {
        g_original.SetDepthStencilSurface(dev, nullptr);
        g_original.SetRenderTarget(dev, 0, g_shared.surface);
        draw(dev);
        g_original.EndScene(dev);
    }
    g_original.SetRenderTarget(dev, 0, old_target);
    g_original.SetDepthStencilSurface(dev, old_depth);
    IDirect3DStateBlock9_Apply(g_states);
    release(old_target);
    release(old_depth);
    g_lit = false;
    return hand_over(result);
}

void release_targets()
{
    release(g_opened);
    release(g_done);
    release(g_states);
    for (auto *t : {&g_copy, &g_light, &g_shared}) {
        release(t->surface);
        release(t->texture);
    }
    g_lit = false;
}

}  // namespace look_hdr
