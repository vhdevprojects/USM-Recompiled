// Survives a lost Direct3D device.
//
// The original (nglFlip 0x0076E980 -> Reset3DDevice 0x0076E800) calls Reset() exactly once, ignores the result
// and creates all D3DPOOL_DEFAULT resources again. If Reset() has failed, CreateTexture fails as well and
// nglTexture::SetupTextureLevels (0x00774F20) reads the vtable of a null pointer: crash at 0x00774F32.
// Here the game waits inside nglFlip until the device can be reset, and tries again until everything exists.

#include "device.h"

#include "modapi/mod_events.h"
#include "modapi/mod_loader.h"

#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <d3d9.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>

namespace {

bool g_borderless = false;
bool g_test_key = false;
DWORD g_test_lost = 0;  // time between two test resets in milliseconds
bool g_released = false;  // the game's default pool resources are gone, a reset has to follow
bool g_quit = false;

std::string game_file(const char *name)
{
    char path[MAX_PATH]{};
    GetModuleFileNameA(nullptr, path, MAX_PATH - 1);
    std::string result{path};
    const auto pos = result.find_last_of("\\/");
    return result.substr(0, pos == std::string::npos ? 0 : pos + 1) + name;
}

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = game_file("usm_modern.log");
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Device] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

bool expect(uint32_t address, std::initializer_list<uint8_t> bytes)
{
    if (std::memcmp(reinterpret_cast<const void *>(address), bytes.begin(), bytes.size()) == 0) {
        return true;
    }

    log_line("0x%08X: unexpected bytes, hook skipped", static_cast<unsigned>(address));
    return false;
}

void write_bytes(uint32_t address, std::initializer_list<uint8_t> bytes)
{
    std::memcpy(reinterpret_cast<void *>(address), bytes.begin(), bytes.size());
}

void call_cdecl(uint32_t address)
{
    reinterpret_cast<void(__cdecl *)()>(address)();
}

void call_cdecl(uint32_t address, uint32_t argument)
{
    reinterpret_cast<void(__cdecl *)(uint32_t)>(address)(argument);
}

void call_this(uint32_t address, void *self)
{
    reinterpret_cast<void(__fastcall *)(void *, void *)>(address)(self, nullptr);
}

template <typename T>
void release(T *&object)
{
    if (object != nullptr) {
        reinterpret_cast<IUnknown *>(object)->lpVtbl->Release(reinterpret_cast<IUnknown *>(object));
        object = nullptr;
    }
}

IDirect3DDevice9 *device()
{
    return var<IDirect3DDevice9 *>(0x00971F94);
}

HWND window()
{
    return var<HWND>(0x00971F98);
}

// ---------------------------------------------------------------------------------------------
// The two lists of the game with everything that has to be released before a reset

// Vertex buffers in the default pool, list at 0x00972680
struct buffer_node {
    buffer_node *previous;
    buffer_node *next;
    struct {
        void *data;
        uint32_t size;
        IDirect3DVertexBuffer9 *buffer;
    } *owner;
};

buffer_node *first_buffer()
{
    return var<buffer_node *>(0x00972680);
}

// The part of nglTexture that is needed here
struct texture_t {
    texture_t *previous;
    texture_t *next;
    uint32_t field_8;
    uint32_t format;  // low byte: format, 0x1000 render target, 0x2000 depth buffer, 0x10000000 cube
    uint32_t field_10[4];
    uint32_t levels;
    uint32_t field_24[6];
    IDirect3DTexture9 *texture;
    void *surfaces;  // depth buffer: the surface itself; otherwise an array with one surface per level
};

static_assert(offsetof(texture_t, levels) == 0x20);
static_assert(offsetof(texture_t, texture) == 0x3C);
static_assert(offsetof(texture_t, surfaces) == 0x40);

bool is_target(const texture_t *tex)
{
    return (tex->format & 0x3000) != 0 && (tex->format & 0xFF) != 0x10;
}

// nglTexture::SetupTextureLevels. Without a texture (device lost between two pictures) the array is created
// empty: the next reset releases it like any other and fills it.
void __fastcall setup_levels(texture_t *tex, void *)
{
    if ((tex->format & 0x2000) != 0 || tex->texture != nullptr) {
        call_this(0x00774F20, tex);
        return;
    }

    const auto allocate = [](uint32_t count) {
        auto *result = reinterpret_cast<void *(__cdecl *)(uint32_t, uint32_t, uint32_t)>(0x0074A5C0)(count * 4, 8, 0x1000000);
        std::memset(result, 0, count * 4);
        return static_cast<void **>(result);
    };

    if ((tex->format & 0x10000000) != 0) {
        auto **faces = allocate(6);
        for (int i = 0; i < 6; ++i) {
            faces[i] = allocate(tex->levels);
        }
        tex->surfaces = faces;
    } else {
        tex->surfaces = allocate(tex->levels);
    }
}

void release_resources()
{
    auto *dev = device();
    g_released = true;

    // Bound resources are kept alive by the device.
    for (DWORD i = 0; i < 16; ++i) {
        IDirect3DDevice9_SetTexture(dev, i, nullptr);
        IDirect3DDevice9_SetStreamSource(dev, i, nullptr, 0, 0);
    }
    for (DWORD i = D3DVERTEXTEXTURESAMPLER0; i <= D3DVERTEXTEXTURESAMPLER3; ++i) {
        IDirect3DDevice9_SetTexture(dev, i, nullptr);
    }
    IDirect3DDevice9_SetIndices(dev, nullptr);
    IDirect3DDevice9_SetDepthStencilSurface(dev, nullptr);
    IDirect3DSurface9 *back = nullptr;
    if (SUCCEEDED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) && back != nullptr) {
        IDirect3DDevice9_SetRenderTarget(dev, 0, back);
        IDirect3DSurface9_Release(back);
    }

    // The original (0x00782030) does not expect empty entries, they exist after a failed attempt.
    for (auto *node = first_buffer(); node != nullptr; node = node->next) {
        release(node->owner->buffer);
    }

    mod_events::send(USM_EVENT_DEVICE_LOST);
    call_cdecl(0x0077B2F0, 1);  // buffers kept for reuse
    call_cdecl(0x0081E910);     // big vertex buffer at 0x00987524
    call_cdecl(0x00781B60);     // render targets and depth buffers
    release(var<IDirect3DQuery9 *>(0x00972660));
}

bool create_resources()
{
    auto *dev = device();
    int buffers = 0;
    int targets = 0;
    int missing = 0;

    if (IDirect3DDevice9_CreateQuery(dev, D3DQUERYTYPE_OCCLUSION, nullptr) == D3D_OK) {
        IDirect3DDevice9_CreateQuery(dev, D3DQUERYTYPE_OCCLUSION, &var<IDirect3DQuery9 *>(0x00972660));
    }

    call_cdecl(0x00782060);
    for (auto *node = first_buffer(); node != nullptr; node = node->next) {
        ++buffers;
        missing += (node->owner->buffer == nullptr);
    }

    if (var<uint8_t>(0x00972AB0) == 0) {
        call_cdecl(0x0081E8E0, 0x25A000);
        missing += (var<void *>(0x00987524) == nullptr);
    }

    auto *end = reinterpret_cast<texture_t *>(0x00975AC0);
    for (auto *tex = var<texture_t *>(0x00975AC4); tex != end; tex = tex->next) {
        if (is_target(tex)) {
            ++targets;
            call_this(0x00775000, tex);
            missing += ((tex->format & 0x2000) != 0 ? tex->surfaces == nullptr : tex->texture == nullptr);
            setup_levels(tex, nullptr);
        }
    }

    log_line("%d vertex buffers, %d targets created again, %d missing", buffers, targets, missing);
    return missing == 0;
}

// Everything is at its default in the device now: bring it and the game's copies of the states back together.
void restore_states()
{
    auto *dev = device();
    ++var<int>(0x0091E1D8);              // contents of the render targets are lost
    call_this(0x00774610, &var<uint8_t>(0x009739A0));  // RenderState_t::Clear
    call_cdecl(0x00775170);              // textures and their cache

    // As in nglInit (0x0076E4A9). The original reset forgets these and its caches still hold the old values.
    for (DWORD i = 0; i < 4; ++i) {
        IDirect3DDevice9_SetTextureStageState(dev, i, D3DTSS_COLOROP, D3DTOP_DISABLE);
        IDirect3DDevice9_SetTextureStageState(dev, i, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        IDirect3DDevice9_SetTextureStageState(dev, i, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
        IDirect3DDevice9_SetSamplerState(dev, i, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        IDirect3DDevice9_SetSamplerState(dev, i, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        IDirect3DDevice9_SetSamplerState(dev, i, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    }
    std::memset(reinterpret_cast<void *>(0x00971FF0), 0xFF, 0x38 * 4);   // sampler states
    std::memset(reinterpret_cast<void *>(0x00972240), 0xFF, 0x108 * 4);  // texture stage states
    var<void *>(0x00972968) = nullptr;                                   // current index buffer

    call_cdecl(0x007726B0, 0);
}

// The waiting time must not be made up for in simulation steps (as in WM_ACTIVATEAPP).
void restart_timer()
{
    if (auto *timer = var<void *>(0x00965BF0); timer != nullptr) {
        call_this(0x00582180, timer);
    }
}

bool try_reset()
{
    static HRESULT s_last = D3D_OK;
    auto &params = var<D3DPRESENT_PARAMETERS>(0x009720D0);
    if (params.Windowed) {
        params.FullScreen_RefreshRateInHz = 0;
    }

    release_resources();
    const auto result = IDirect3DDevice9_Reset(device(), &params);
    if (result != s_last || SUCCEEDED(result)) {
        log_line("Reset 0x%08lX: %ux%u, %s, %u Hz",
                 static_cast<unsigned long>(result),
                 params.BackBufferWidth,
                 params.BackBufferHeight,
                 params.Windowed ? "window" : "fullscreen",
                 params.FullScreen_RefreshRateInHz);
    }
    s_last = result;

    if (FAILED(result)) {
        if (result == D3DERR_INVALIDCALL && !params.Windowed) {
            params.FullScreen_RefreshRateInHz = 0;  // the mode may no longer exist
        }
        return false;
    }

    if (!create_resources()) {
        return false;
    }

    g_released = false;
    restore_states();
    return true;
}

void pump_messages()
{
    MSG message;
    while (PeekMessageA(&message, nullptr, 0, 0, PM_REMOVE)) {
        if (message.message == WM_QUIT) {
            var<uint8_t>(0x0095C178) = 1;  // as the main loop does
            g_quit = true;
            continue;
        }

        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
}

// Returns when the device can be used again.
void recover(bool force)
{
    static bool s_active = false;  // window messages are handled in here
    if (s_active || device() == nullptr) {
        return;
    }

    s_active = true;
    const auto start = GetTickCount();
    log_line("device lost%s", force ? " (test)" : "");
    for (;;) {
        const auto state = (force ? D3DERR_DEVICENOTRESET : IDirect3DDevice9_TestCooperativeLevel(device()));
        force = false;
        if (state == D3D_OK && !g_released) {
            break;
        }

        if (state != D3DERR_DEVICELOST && try_reset()) {
            break;
        }

        pump_messages();
        if (g_quit || !IsWindow(window())) {
            if (g_released) {
                // The shutdown code of the game needs the released buffers.
                log_line("closed while the device was lost");
                TerminateProcess(GetCurrentProcess(), 0);
            }
            break;
        }

        Sleep(50);
    }

    restart_timer();
    mod_events::send(USM_EVENT_DEVICE_RESET);
    log_line("continues after %lu ms", GetTickCount() - start);
    s_active = false;
}

// Standby and other resolutions move or shrink the window. The back buffer keeps its size and is scaled.
void fit_window()
{
    static DWORD s_checked = 0;
    if (!g_borderless || GetTickCount() - s_checked < 500) {
        return;
    }

    s_checked = GetTickCount();
    auto *const wnd = window();
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    RECT now;
    if (IsIconic(wnd) || !GetWindowRect(wnd, &now) ||
        !GetMonitorInfoA(MonitorFromWindow(wnd, MONITOR_DEFAULTTONEAREST), &info) || EqualRect(&now, &info.rcMonitor)) {
        return;
    }

    const auto &to = info.rcMonitor;
    log_line("window %ld,%ld,%ld,%ld -> %ld,%ld,%ld,%ld", now.left, now.top, now.right, now.bottom, to.left, to.top,
             to.right, to.bottom);
    SetWindowPos(wnd, nullptr, to.left, to.top, to.right - to.left, to.bottom - to.top,
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

// F6: reset although nothing is lost. Shift+F6: provoke a failing Reset() first, exactly the case in which
// the original crashed.
void check_test_key()
{
    static bool s_down = false;
    const bool down = GetForegroundWindow() == window() && (GetAsyncKeyState(VK_F6) & 0x8000) != 0;
    if (down && !s_down) {
        const bool fail = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
        if (fail) {
            auto params = var<D3DPRESENT_PARAMETERS>(0x009720D0);
            const auto result = IDirect3DDevice9_Reset(device(), &params);
            log_line("provoked Reset 0x%08lX", static_cast<unsigned long>(result));
        }
        recover(true);
    }
    s_down = down;
}

// Test: the device is reset again and again, every second time so that the first attempts fail.
void check_test_lost()
{
    static DWORD s_last = GetTickCount();
    static int s_count = 0;
    if (g_test_lost == 0 || GetTickCount() - s_last < g_test_lost) {
        return;
    }

    if (++s_count % 2 == 0) {
        for (int i = 0; i < 2; ++i) {
            auto params = var<D3DPRESENT_PARAMETERS>(0x009720D0);
            const auto result = IDirect3DDevice9_Reset(device(), &params);  // fails, everything still exists
            log_line("provoked Reset 0x%08lX", static_cast<unsigned long>(result));
        }
    }
    recover(true);
    s_last = GetTickCount();
}

// Replaces the evaluation of Present() in nglFlip.
void __cdecl after_present(HRESULT result)
{
    if (result == D3DERR_DEVICELOST || result == D3DERR_DEVICENOTRESET || result == D3DERR_DRIVERINTERNALERROR) {
        recover(false);
    }

    fit_window();
    check_test_lost();
    if (g_test_key) {
        check_test_key();
    }
}

void __cdecl reset_device()
{
    recover(true);
}

// A fault of the original: the movie player (0x006299E0) builds a texture record on its stack and leaves most of it as it
// is. With the wrong rubbish there the game draws with a texture that does not exist and crashes. The record lies 0xE4
// before the file name, which is on the same stack, and is filled in after this call.
//
// A film in better quality: movies\<film>.mp4 of a mod. The 64 bit host takes the pictures from it, sound, time and end stay those of
// the original film. The note for the host stands behind the name, in the same buffer of 256 cleared bytes: "USMF", then the
// address of the path. Bink itself never reads behind the name, so in the 32 bit game this changes nothing.
void note_better_film(char *name)
{
    static std::string s_path;
    if (GetPrivateProfileIntA("Movies", "Improved", 1, game_file("usm_modern.ini").c_str()) == 0) {
        return;
    }

    std::string film{name};
    film.erase(0, film.find_last_of("\\/") + 1);
    s_path = mod_loader::find_file("movies\\" + film.substr(0, film.find_last_of('.')) + ".mp4");
    const auto end = std::strlen(name) + 1;
    if (s_path.empty() || end + 8 > 256) {
        return;
    }

    const auto address = reinterpret_cast<uint32_t>(s_path.c_str());
    std::memcpy(name + end, "USMF", 4);
    std::memcpy(name + end + 4, &address, 4);
}

uint32_t __stdcall open_movie(char *name, uint32_t flags)
{
    std::memset(name - 0xE4, 0, 0x80);
    note_better_film(name);
    using open_fn = uint32_t(__stdcall *)(char *, uint32_t);
    return (*reinterpret_cast<open_fn *>(0x0086F530))(name, flags);
}

}  // namespace

void modern_device_patch(bool borderless)
{
    // Movie player: call dword ptr [BinkOpen]
    if (expect(0x00629A3A, {0x8D, 0x94, 0x24, 0x70, 0x01, 0x00, 0x00}) && expect(0x00629A59, {0xFF, 0x15, 0x30, 0xF5, 0x86, 0x00}) &&
        expect(0x00629B04, {0x89, 0x84, 0x24, 0xC4, 0x00, 0x00, 0x00})) {
        REDIRECT(0x00629A59, open_movie);
        write_bytes(0x00629A5E, {0x90});
    }

    const auto ini = game_file("usm_modern.ini");
    if (GetPrivateProfileIntA("Render", "DeviceRecovery", 1, ini.c_str()) == 0) {
        return;
    }

    g_borderless = borderless;
    g_test_key = GetPrivateProfileIntA("Render", "DeviceTestKey", 0, ini.c_str()) != 0;
    g_test_lost = GetPrivateProfileIntA("Render", "DeviceTestLost", 0, ini.c_str());

    // nglFlip from "cmp eax, D3DERR_DEVICELOST" to the message pump at 0x0076E9EE
    if (!expect(0x0076E9C8, {0x3D, 0x68, 0x08, 0x76, 0x88, 0x75, 0x1F, 0x6A, 0x64}) ||
        !expect(0x0076E9E9, {0xE8, 0x12, 0xFE, 0xFF, 0xFF}) ||
        !expect(0x0076E800, {0x53, 0x56, 0xE8, 0x29, 0x38, 0x01, 0x00})) {
        return;
    }

    std::memset(reinterpret_cast<void *>(0x0076E9C8), 0x90, 0x0076E9EE - 0x0076E9C8);
    write_bytes(0x0076E9C8, {0x50});  // push eax
    REDIRECT(0x0076E9C9, after_present);
    write_bytes(0x0076E9CE, {0x83, 0xC4, 0x04});  // add esp, 4

    // Reset3DDevice, second caller: WndProcEx (only used if the game creates its window itself)
    SET_JUMP(0x0076E800, reset_device);

    // nglCreateTexture while the device is lost
    if (expect(0x0077BDB6, {0xE8, 0x65, 0x91, 0xFF, 0xFF})) {
        REDIRECT(0x0077BDB6, setup_levels);
    }

    // Movie player: its texture is D3DUSAGE_DYNAMIC in the default pool and in none of the lists, so every
    // Reset() during a movie failed. In the managed pool it survives (locked without D3DLOCK_DISCARD).
    if (expect(0x00629A82, {0x53, 0x6A, 0x16, 0x68, 0x00, 0x02, 0x00, 0x00}) &&
        expect(0x00629C9D, {0x68, 0x00, 0x20, 0x00, 0x00})) {
        write_bytes(0x00629A82, {0x6A, D3DPOOL_MANAGED, 0x6A, 0x16, 0x6A, 0x00, 0x90, 0x90});
        write_bytes(0x00629C9D, {0x68, 0x00, 0x00, 0x00, 0x00});
    }
}
