// Frame rate, resolution, widescreen and draw distance for the original renderer.
//
// Every hook compares the original bytes first. If they differ (another patch was there first), the
// feature is skipped and a line is written to usm_modern.log.
//
// The device is created without D3DCREATE_FPU_PRESERVE, so the x87 unit works in single precision:
// time stamps are therefore kept as 64 bit integers and only differences are converted to float.

#include "render.h"

#include "districts.h"
#include "popin.h"
#include "camera.h"
#include "city_boxes.h"
#include "device.h"
#include "frame_rate.h"
#include "look.h"
#include "look_hdr.h"
#include "profile.h"
#include "quality.h"

#include "func_wrapper.h"
#include "utility.h"
#include "test_copy.h"
#include "variable.h"
#include "vrr.h"
#include "settings_reload.h"
#include "controller_ini.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <string>
#include <utility>

// Referenced by the naked helpers below.
extern "C" {
[[gnu::used]] float modern_render_inv_lod = 1.0f;
[[gnu::used]] float modern_render_fade_sq = 1.0f;
[[gnu::used]] float modern_render_fov = 1.0f;
[[gnu::used]] float modern_render_corner_sq = 90.0f * 90.0f;
[[gnu::used]] float modern_render_ground = 1.0f;         // 1 / GroundDistance
[[gnu::used]] float modern_render_ground_height = 0.5f;  // GroundHeight
[[gnu::used]] float modern_render_aspect = 1.0f;
[[gnu::used]] uint32_t modern_render_rebuild_continue = 0x0053A936;
void modern_render_update_view();
}

namespace {

struct config_t {
    int fps_limit;
    bool vsync;
    bool log_frame_stats;
    bool per_frame_fixes;
    bool mouse_fix;
    int width;
    int height;
    int refresh_rate;
    bool borderless;
    bool run_in_background;
    bool widescreen;
    float fov_scale;
    bool hud_centered;
    int text_offset_height;
    int msaa;
    int anisotropy;
    float draw_distance_scale;
    float entity_distance_scale;
    float lod_scale;
    float ground_distance;
    float ground_height;
    float sky_distance;
    float fog_scale;
    int district_slots;
    float stream_look_ahead;
    float stream_look_ahead_max;
    float stream_keep;
    bool batch_city_boxes;
    bool hide_city_boxes;
};

config_t g_cfg{};

std::string exe_dir()
{
    char path[MAX_PATH]{};
    GetModuleFileNameA(nullptr, path, MAX_PATH - 1);
    std::string result{path};
    const auto pos = result.find_last_of("\\/");
    return (pos == std::string::npos ? std::string{} : result.substr(0, pos + 1));
}

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Render] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

// ---------------------------------------------------------------------------------------------
// Patching helpers

bool expect(uint32_t address, std::initializer_list<uint8_t> bytes)
{
    if (std::memcmp(reinterpret_cast<const void *>(address), bytes.begin(), bytes.size()) == 0) {
        return true;
    }

    log_line("0x%08X: unexpected bytes, hook skipped", static_cast<unsigned>(address));
    return false;
}

template <typename Func>
bool hook_call(uint32_t address, uint32_t original, Func func)
{
    const auto *code = reinterpret_cast<const uint8_t *>(address);
    int32_t rel = 0;
    std::memcpy(&rel, code + 1, 4);
    if (code[0] != 0xE8 || address + 5 + static_cast<uint32_t>(rel) != original) {
        log_line("0x%08X: call does not lead to 0x%08X, hook skipped",
                 static_cast<unsigned>(address),
                 static_cast<unsigned>(original));
        return false;
    }

    REDIRECT(address, func);
    return true;
}

void write_bytes(uint32_t address, std::initializer_list<uint8_t> bytes)
{
    std::memcpy(reinterpret_cast<void *>(address), bytes.begin(), bytes.size());
}

template <typename T>
bool patch_value(uint32_t address, T expected, T value)
{
    if (std::memcmp(reinterpret_cast<const void *>(address), &expected, sizeof(T)) != 0) {
        log_line("0x%08X: unexpected value, patch skipped", static_cast<unsigned>(address));
        return false;
    }

    std::memcpy(reinterpret_cast<void *>(address), &value, sizeof(T));
    return true;
}

// Lets an instruction with an absolute memory operand (operand address = operand) read our variable.
bool repoint(uint32_t operand, uint32_t original, const float *variable)
{
    return patch_value<uint32_t>(operand, original, reinterpret_cast<uint32_t>(variable));
}

// Replaces size bytes by a call and NOPs.
template <typename Func>
void call_and_nop(uint32_t address, uint32_t size, Func func)
{
    std::memset(reinterpret_cast<void *>(address), 0x90, size);
    REDIRECT(address, func);
}

// ---------------------------------------------------------------------------------------------
// Frame rate

struct game_timer {
    int64_t frequency;
    int64_t last;
    int64_t paused_at;
    uint32_t field_18;
    uint32_t tick_last;
    uint32_t tick_paused_at;
    uint32_t has_performance_counter;
    float field_28[4];
    uint8_t rendered;
    char pad_39[3];
    float accumulated;
    float simulated;
    uint32_t sim_count;
    uint32_t field_48;
    uint32_t render_count;
    uint32_t field_50;
    float fps;
};

static_assert(sizeof(game_timer) == 0x58);
static_assert(offsetof(game_timer, has_performance_counter) == 0x24);
static_assert(offsetof(game_timer, sim_count) == 0x44);
static_assert(offsetof(game_timer, render_count) == 0x4C);

float g_factor_09 = 0.9f;
float g_step = 1.0f / 30.0f;
int g_sim_steps = 0;
int g_measured_steps = 0;  // since the last picture
int g_entity_most = 0;     // for the log, see collect_entity
int g_entity_refused = 0;

int64_t query_counter()
{
    LARGE_INTEGER value;
    QueryPerformanceCounter(&value);
    return value.QuadPart;
}

void wait_until(int64_t target, int64_t frequency)
{
    static const HANDLE timer = []() -> HANDLE {
        using create_t = HANDLE(WINAPI *)(LPSECURITY_ATTRIBUTES, LPCWSTR, DWORD, DWORD);
        const auto proc = GetProcAddress(GetModuleHandleA("kernel32.dll"), "CreateWaitableTimerExW");
        if (proc == nullptr) {
            return nullptr;
        }

        // CREATE_WAITABLE_TIMER_HIGH_RESOLUTION (Windows 10 1803), TIMER_ALL_ACCESS
        return reinterpret_cast<create_t>(reinterpret_cast<void *>(proc))(nullptr, nullptr, 2, 0x1F0003);
    }();

    const int64_t spin = frequency / 2000;  // the last 0.5 ms are spent in a loop
    for (;;) {
        const int64_t rest = target - query_counter();
        if (rest <= 0) {
            return;
        }

        if (rest > spin) {
            if (timer != nullptr) {
                LARGE_INTEGER due;
                due.QuadPart = -((rest - spin) * 10000000 / frequency);
                if (due.QuadPart < 0 && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) {
                    WaitForSingleObject(timer, 100);
                    continue;
                }
            } else if (rest > frequency / 400) {
                Sleep(1);
                continue;
            }
        }

        YieldProcessor();
    }
}

// Replaces Timer::next (0x005821D0) in app::tick.
// Result: > 0 simulate this many seconds, < 0 render, 0 paused.
// The original computes a new step whenever one is due and renders only if there is nothing to simulate.
// Here every step is followed by a picture, except when the game has to catch up (at most 4 steps).
// Limit of the player, on a display with variable refresh rate a little below that of the display
int picture_limit()
{
    const int limit = vrr::limit(g_cfg.fps_limit);
    return limit > 0 ? limit : 500;  // keeps the steps away from zero, "unlimited" means no more than that
}

float __fastcall timer_next(game_timer *self, void *)
{
    if (self->has_performance_counter == 0 || self->frequency <= 0) {
        using original_t = float(__fastcall *)(game_timer *, void *);
        return reinterpret_cast<original_t>(0x005821D0)(self, nullptr);
    }

    if (self->paused_at != 0) {
        return 0.0f;
    }

    static bool render_pending = false;
    static int steps_without_picture = 0;

    const int64_t frequency = self->frequency;
    const int64_t max_step = frequency / 30;
    const int64_t min_step = std::min(max_step, frequency / picture_limit());

    int64_t elapsed = query_counter() - self->last;
    if (elapsed < 0) {
        self->last += elapsed;
        elapsed = 0;
    }

    if (render_pending && (elapsed < max_step || steps_without_picture >= 4)) {
        render_pending = false;
        steps_without_picture = 0;
        vrr::frame();
        self->rendered = 1;
        ++self->render_count;
        return -1.0f;
    }

    if (elapsed < min_step) {
        const profile::scope time{profile::P_LIMIT};
        wait_until(self->last + min_step, frequency);
        elapsed = std::max(query_counter() - self->last, min_step);
    }

    int64_t step = std::min(elapsed, max_step);
    if (step - min_step < min_step / 8) {
        step = min_step;  // steady steps, the small rest is part of the next one
    }

    self->last += step;
    self->rendered = 0;
    ++self->sim_count;
    render_pending = true;
    ++steps_without_picture;
    ++g_sim_steps;
    ++g_measured_steps;

    const float seconds = static_cast<float>(step) / static_cast<float>(frequency);
    g_step = seconds;
    g_factor_09 = std::pow(0.9f, seconds * 30.0f);
    frame_rate_step(seconds);
    return seconds;
}

// The camera multiplies the mouse movement per poll by the time step. That fits a fixed step only: with
// 120 steps per second the view would turn at a quarter of the speed. Converts to "movement per 1/30 s".
void __fastcall input_poll(uint8_t *self, void *)
{
    using original_t = void(__fastcall *)(uint8_t *, void *);
    reinterpret_cast<original_t>(0x00820C70)(self, nullptr);

    static float rest[2]{};
    const float scale = 1.0f / (30.0f * g_step);
    auto *axes = reinterpret_cast<LONG *>(self + 0x4C4);  // m_mouse_state.lX, lY
    for (int i = 0; i < 2; ++i) {
        if (axes[i] == 0) {
            rest[i] = 0.0f;
            continue;
        }

        const float value = static_cast<float>(axes[i]) * scale + rest[i];
        axes[i] = static_cast<LONG>(value);
        rest[i] = value - static_cast<float>(axes[i]);
    }
}

IDirect3DDevice9 *device()
{
    return var<IDirect3DDevice9 *>(0x00971F94);
}

void frame_stats()
{
    static int64_t frequency = 0;
    static int64_t previous = 0;
    static int64_t second_start = 0;
    static uint32_t times[4096];
    static uint32_t count = 0;

    if (frequency == 0) {
        LARGE_INTEGER value;
        QueryPerformanceFrequency(&value);
        frequency = value.QuadPart;
    }

    const int64_t now = query_counter();
    if (previous == 0) {
        previous = now;
        second_start = now;
        return;
    }

    if (count < std::size(times)) {
        times[count++] = static_cast<uint32_t>((now - previous) * 1000000 / frequency);
    }

    previous = now;
    if (now - second_start < frequency) {
        return;
    }

    std::sort(times, times + count);
    const auto total_us = static_cast<int>((now - second_start) * 1000000 / frequency);
    const auto p99 = times[(count - 1) * 99 / 100];
    log_line("fps %.1f  avg %.2f ms  p99 %.2f ms  max %.2f ms  sim steps %d  list %u KB  figures %d of 380 (%d refused, %.0f m)",
             static_cast<double>(count) * 1000000.0 / total_us,
             static_cast<double>(total_us) / count / 1000.0,
             p99 / 1000.0,
             times[count - 1] / 1000.0,
             g_sim_steps,
             (var<uint32_t>(0x00971F0C) - var<uint32_t>(0x00971F08)) / 1024,
             std::exchange(g_entity_most, 0),
             std::exchange(g_entity_refused, 0),
             static_cast<double>(var<float>(0x00921C80)));
    count = 0;
    g_sim_steps = 0;
    second_start = now;
}

// Message pump at the end of nglFlip.
void after_flip()
{
    CDECL_CALL(0x0076D1C0);

    if (g_cfg.anisotropy > 1 && device() != nullptr) {
        // Again after every picture: Reset() sets the device back to 1.
        for (DWORD i = 0; i < 4; ++i) {
            IDirect3DDevice9_SetSamplerState(
                device(), i, D3DSAMP_MAXANISOTROPY, static_cast<DWORD>(g_cfg.anisotropy));
        }
    }

    quality::picture_shown(std::exchange(g_measured_steps, 0));

    if (g_cfg.log_frame_stats) {
        frame_stats();
    }
}

// ---------------------------------------------------------------------------------------------
// Resolution and device

DEVMODEA desktop_mode()
{
    DEVMODEA mode{};
    mode.dmSize = sizeof(mode);
    if (!EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &mode)) {
        mode.dmPelsWidth = static_cast<DWORD>(GetSystemMetrics(SM_CXSCREEN));
        mode.dmPelsHeight = static_cast<DWORD>(GetSystemMetrics(SM_CYSCREEN));
        mode.dmDisplayFrequency = 60;
    }

    return mode;
}

// Settings::get_string for "Settings\Resolution" in WinMain.
int __fastcall read_resolution(void *self, void *, const char *name, const char *fallback, char *buffer, int size)
{
    using original_t = int(__fastcall *)(void *, void *, const char *, const char *, char *, int);
    const int result = reinterpret_cast<original_t>(0x0081CFA0)(self, nullptr, name, fallback, buffer, size);

    // Without this Windows reports scaled sizes to the game if the desktop is zoomed.
    if (const auto proc = GetProcAddress(GetModuleHandleA("user32.dll"), "SetProcessDPIAware")) {
        reinterpret_cast<BOOL(WINAPI *)()>(reinterpret_cast<void *>(proc))();
    }

    if (g_cfg.width >= 0 && g_cfg.height >= 0) {
        int width = g_cfg.width;
        int height = g_cfg.height;
        if (width == 0 || height == 0) {
            const auto mode = desktop_mode();
            width = static_cast<int>(mode.dmPelsWidth);
            height = static_cast<int>(mode.dmPelsHeight);
        }

        char text[32];
        const int length = std::snprintf(text, sizeof(text), "%dx%d", width, height);
        if (width >= 640 && height >= 480 && length > 0 && length < size) {
            std::memcpy(buffer, text, static_cast<size_t>(length) + 1);
        }
    }

    log_line("resolution %s", buffer);
    return result;
}

void make_borderless(HWND window)
{
    if (test_copy_in_background()) {
        return;  // stays as it is, behind the others
    }
    const auto mode = desktop_mode();
    SetWindowLongA(window, GWL_STYLE, static_cast<LONG>(WS_POPUP | WS_VISIBLE));
    SetWindowLongA(window, GWL_EXSTYLE, WS_EX_APPWINDOW);
    SetWindowPos(window,
                 HWND_TOP,
                 0,
                 0,
                 static_cast<int>(mode.dmPelsWidth),
                 static_cast<int>(mode.dmPelsHeight),
                 SWP_FRAMECHANGED | SWP_SHOWWINDOW);
}

UINT choose_refresh_rate(IDirect3D9 *d3d, UINT width, UINT height)
{
    const UINT wanted = (g_cfg.refresh_rate > 0 ? static_cast<UINT>(g_cfg.refresh_rate)
                                                : static_cast<UINT>(desktop_mode().dmDisplayFrequency));
    UINT best = 0;
    const UINT count = IDirect3D9_GetAdapterModeCount(d3d, D3DADAPTER_DEFAULT, D3DFMT_X8R8G8B8);
    for (UINT i = 0; i < count; ++i) {
        D3DDISPLAYMODE mode;
        if (SUCCEEDED(IDirect3D9_EnumAdapterModes(d3d, D3DADAPTER_DEFAULT, D3DFMT_X8R8G8B8, i, &mode)) &&
            mode.Width == width && mode.Height == height && mode.RefreshRate <= wanted) {
            best = std::max(best, mode.RefreshRate);
        }
    }

    return best;  // 0 = chosen by the driver
}

// Replaces the first CreateDevice call in create_renderer (0x0076D9C4).
void create_device()
{
    auto *d3d = var<IDirect3D9 *>(0x00971FA4);
    auto *window = var<HWND>(0x00971F98);
    auto &params = var<D3DPRESENT_PARAMETERS>(0x009720D0);
    auto &dev = var<IDirect3DDevice9 *>(0x00971F94);
    const auto original = params;
    quality::confirm(d3d);

    if (g_cfg.borderless) {
        make_borderless(window);
    }

    params.PresentationInterval = (g_cfg.vsync ? D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_IMMEDIATE);
    params.FullScreen_RefreshRateInHz =
        (params.Windowed ? 0 : choose_refresh_rate(d3d, params.BackBufferWidth, params.BackBufferHeight));

    if (g_cfg.msaa > 1) {
        const auto type = static_cast<D3DMULTISAMPLE_TYPE>(g_cfg.msaa);
        const auto supported = [&](D3DFORMAT format) {
            return SUCCEEDED(IDirect3D9_CheckDeviceMultiSampleType(
                d3d, D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, format, params.Windowed, type, nullptr));
        };
        if (supported(params.BackBufferFormat) && supported(params.AutoDepthStencilFormat)) {
            params.MultiSampleType = type;
        } else {
            log_line("MSAA %d is not supported", g_cfg.msaa);
        }
    }

    // Not a pure device: the picture style has to save and restore all states.
    constexpr DWORD flags = D3DCREATE_HARDWARE_VERTEXPROCESSING;
    HRESULT result = D3D_OK;
    dev = look_hdr::create_device(window, flags, params);  // only if HDR is wanted and possible
    if (dev == nullptr) {
        result = IDirect3D9_CreateDevice(d3d, D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window, flags, &params, &dev);
    }
    if (FAILED(result)) {
        log_line("CreateDevice failed (0x%08lX), trying the original parameters", static_cast<unsigned long>(result));
        params = original;
        dev = nullptr;
        result = IDirect3D9_CreateDevice(d3d, D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window, flags, &params, &dev);
    }

    log_line("CreateDevice 0x%08lX: %ux%u, %s, %u Hz, interval 0x%X, msaa %d",
             static_cast<unsigned long>(result),
             params.BackBufferWidth,
             params.BackBufferHeight,
             params.Windowed ? "window" : "fullscreen",
             params.FullScreen_RefreshRateInHz,
             params.PresentationInterval,
             static_cast<int>(params.MultiSampleType));

    if (SUCCEEDED(result)) {
        modern_look_attach(dev);
    }
}

// get_flag(0x75) in WindowProc, WM_ACTIVATEAPP: true keeps the game running without focus.
bool __fastcall stay_active(void *, void *, int)
{
    return true;
}

// nglSetSamplerState for D3DSAMP_MINFILTER
void set_min_filter(int sampler, int type, int value)
{
    CDECL_CALL(0x0076DC30, sampler, type, (value == D3DTEXF_LINEAR ? static_cast<int>(D3DTEXF_ANISOTROPIC) : value));
}

// ---------------------------------------------------------------------------------------------
// Widescreen

// How much wider the picture is than the 4:3 the game assumes everywhere (640x480 virtual pixels).
float widescreen_factor()
{
    const auto width = var<int>(0x00972688);
    const auto height = var<int>(0x0097268C);
    if (width <= 0 || height <= 0) {
        return 1.0f;
    }

    return static_cast<float>(width) * 3.0f / (static_cast<float>(height) * 4.0f);
}

// True while the back buffer (not a texture) is drawn to; same test as in nglRenderQuad.
bool draws_to_screen()
{
    const auto scene = var<uint32_t>(0x00971F00);
    if (scene == 0) {
        return false;
    }

    const auto target = *reinterpret_cast<const uint32_t *>(scene + 0x334);
    return target != 0 && (*reinterpret_cast<const uint8_t *>(target + 0x34) & 4) != 0;
}

void __cdecl render_quad(float *quad)
{
    if (draws_to_screen()) {
        // Four vertices of 0x14 bytes, x first. Pictures over the full width stay as they are, also while they slide: the
        // background of the old menu pages is a row of such tiles, narrowed they would leave a black strip.
        float left = quad[0];
        float right = quad[0];
        for (int i = 1; i < 4; ++i) {
            left = std::min(left, quad[i * 5]);
            right = std::max(right, quad[i * 5]);
        }

        if (right - left < 638.0f) {
            const float scale = 1.0f / widescreen_factor();
            for (int i = 0; i < 4; ++i) {
                quad[i * 5] = 320.0f + (quad[i * 5] - 320.0f) * scale;
            }
        }
    }

    CDECL_CALL(0x00783300, quad);
}

float __cdecl string_x_to_clip(float x)
{
    using original_t = float(__cdecl *)(float);
    const float result = reinterpret_cast<original_t>(0x0077E940)(x);
    return (draws_to_screen() ? result / widescreen_factor() : result);
}

// SetVertexShaderConstantF(c0-c3 = clip matrix) of the menu/HUD meshes
HRESULT __stdcall set_frontend_matrix(IDirect3DDevice9 *dev, UINT start, const float *data, UINT count)
{
    float matrix[16];
    std::memcpy(matrix, data, sizeof(matrix));
    if (draws_to_screen()) {
        const float scale = 1.0f / widescreen_factor();
        for (int i = 0; i < 4; ++i) {
            matrix[i] *= scale;
        }
    }

    return IDirect3DDevice9_SetVertexShaderConstantF(dev, start, matrix, count);
}

// The same call in the shader of the scrolling pictures. The white flash of the lightning (Venom's first fight, Electro)
// is a card right in front of the camera, just as large as a 4:3 picture: fx_cam_flash000.
HRESULT __stdcall set_card_matrix(IDirect3DDevice9 *dev, UINT start, const float *data, UINT count)
{
    const float scale = widescreen_factor();
    const auto *mesh = *reinterpret_cast<const uint32_t *const *>(reinterpret_cast<const uint8_t *>(data) + 0x48);  // mesh node +0x88
    const bool centered = std::abs(data[1]) < 0.001f && std::abs(data[2]) < 0.001f && std::abs(data[3]) < 0.001f;
    if (scale <= 1.0f || !centered || mesh == nullptr || mesh[0] == 0 || std::strncmp(reinterpret_cast<const char *>(mesh[0] + 4), "fx_cam_flash", 12) != 0) {
        return IDirect3DDevice9_SetVertexShaderConstantF(dev, start, data, count);
    }

    float matrix[16];
    std::memcpy(matrix, data, sizeof(matrix));
    matrix[0] *= scale * 1.03f;  // the card is not exactly centered, without the margin a strip stays free
    return IDirect3DDevice9_SetVertexShaderConstantF(dev, start, matrix, count);
}

struct point4 {
    float x, y, z, w;
};

// World position -> HUD position. The HUD is drawn narrower, so markers have to move outwards.
point4 *__cdecl project_point(point4 *out, point4 in)
{
    using original_t = point4 *(__cdecl *)(point4 *, point4);
    auto *result = reinterpret_cast<original_t>(0x0076BAA0)(out, in);
    if (draws_to_screen()) {
        result->x = 320.0f + (result->x - 320.0f) * widescreen_factor();
    }

    return result;
}

struct point3 {
    float x, y, z;
};

// Edges of the picture for the arrow to a target outside of it, originally 50 and 590
float g_arrow_left = 50.0f;
float g_arrow_right = 590.0f;

// The same for the enemies' health bars, the frame around the chosen target, the crosshair and the arrow to a target.
// They do not use project_point but multiply by the screen matrix themselves.
point3 *__cdecl place_on_hud(point3 *out, const float *view_to_screen, const point3 *point)
{
    using original_t = point3 *(__cdecl *)(point3 *, const float *, const point3 *);
    auto *result = reinterpret_cast<original_t>(0x00501B20)(out, view_to_screen, point);
    const float scale = widescreen_factor();
    result->x = 320.0f + (result->x - 320.0f) * scale;
    g_arrow_left = 320.0f - 270.0f * scale;
    g_arrow_right = 320.0f + 270.0f * scale;
    return result;
}

// nglSetViewport for the map inside the minimap frame, which is drawn narrower
void __cdecl set_minimap_viewport(float left, float top, float right, float bottom)
{
    const float scale = 1.0f / widescreen_factor();
    CDECL_CALL(0x0076B6D0, 320.0f + (left - 320.0f) * scale, top, 320.0f + (right - 320.0f) * scale, bottom);
}

// ---------------------------------------------------------------------------------------------
// Minimap markers
//
// fe_mini_map_widget::UpdatePOIs collects the active markers in a buffer for 50 entries without a
// check, although 128 objects can be tracked. Marker 51 overwrites the counter and the game crashes.

struct minimap_dot {
    uint32_t quads[5];
    float position[3];
    int type;
    bool active;
    bool visible;
};

// The first seven bytes of 0x0063AEC0 (SET_JUMP overwrites six), then the rest of the function
[[gnu::naked, gnu::noipa]] void __fastcall update_pois_original(
    uint8_t *, void *, void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t)
{
    asm("sub esp, 0x54\n\t"
        "push esi\n\t"
        "push edi\n\t"
        "mov edi, ecx\n\t"
        "push 0x0063AEC7\n\t"
        "ret");
}

void __fastcall update_pois(uint8_t *widget, void *edx, void *matrix, uint32_t a3, uint32_t a4, uint32_t a5,
                            uint32_t a6, uint32_t a7)
{
    constexpr int MAX_DOTS = 50;
    auto **&first = *reinterpret_cast<minimap_dot ***>(widget + 0x368);
    auto **&last = *reinterpret_cast<minimap_dot ***>(widget + 0x36C);
    auto **const old_first = first;
    auto **const old_last = last;

    const auto active = (old_first == nullptr)
                            ? 0
                            : static_cast<int>(std::count_if(old_first, old_last, [](auto *dot) { return dot->active; }));

    static int s_most = 0;
    if (active > s_most) {
        s_most = active;
        if (g_cfg.log_frame_stats) {
            log_line("minimap: %d active markers of %d", active, static_cast<int>(old_last - old_first));
        }
    }

    static minimap_dot *s_nearest[MAX_DOTS];
    if (active > MAX_DOTS) {
        const auto hero = reinterpret_cast<uint32_t(__fastcall *)(uint32_t)>(0x0050D310)(var<uint32_t>(0x0095C770));
        const auto *origin = reinterpret_cast<const float *>(*reinterpret_cast<const uint32_t *>(hero + 0x14) + 0x30);
        const auto distance = [origin](const minimap_dot *dot) {
            float sum = 0.0f;
            for (int i = 0; i < 3; ++i) {
                const float d = dot->position[i] - origin[i];
                sum += d * d;
            }

            // inactive markers behind all others
            return dot->active ? sum : 3.0e38f;
        };

        // Like the original does with everything beyond its own limit
        std::for_each(old_first, old_last, [](auto *dot) { dot->visible = false; });
        std::partial_sort_copy(old_first, old_last, s_nearest, s_nearest + MAX_DOTS, [&](auto *a, auto *b) {
            return distance(a) < distance(b);
        });
        first = s_nearest;
        last = s_nearest + MAX_DOTS;
    }

    update_pois_original(widget, edx, matrix, a3, a4, a5, a6, a7);
    first = old_first;
    last = old_last;
}

void __cdecl create_window(LPCSTR class_name, LPCSTR title, int x, int y, int width, int height, WNDPROC proc,
                           HINSTANCE instance, int a9, int a10)
{
    CDECL_CALL(0x0081C140, class_name, title, x, y, width, height, proc, instance, a9, a10);

    // WinMain has just derived the vertical text offset from the screen height.
    var<float>(0x00965BDC) = static_cast<float>(g_cfg.text_offset_height) * 0.0110294f - 5.29f;
}

// ---------------------------------------------------------------------------------------------
// Draw distance

float g_fade_distances[16];
float g_region_radius_sq = 167.0f * 167.0f;
float g_region_radius = 167.0f;
float g_fog_range = 1900.0f;

// With EntityDistanceScale more figures and objects than the list takes may be in reach. Whatever comes last would be
// missing then, near or far. So the distance goes back until they fit, and slowly out again afterwards.
float g_entity_goal = 0.0f;
float g_entity_least = 140.0f;

void adapt_entity_distance(uint32_t before)
{
    auto &distance = var<float>(0x00921C80);
    if (g_entity_goal <= 0.0f) {
        g_entity_goal = distance;  // crowd.cpp has raised it for its cars by now
        g_entity_least = std::min(g_entity_least, g_entity_goal);
    }
    if (before >= 380) {
        distance = std::max(distance * 0.9f, g_entity_least);
    } else if (before < 320 && distance < g_entity_goal) {
        distance = std::min(distance + 0.1f, g_entity_goal);
    }
}

// entity_visitor (vtable 0x00888984). The original appends to a list of 750 entries without a limit, and
// the visible ones go to a buffer of 400.
int __fastcall collect_entity(uint32_t *self, void *, uint8_t *entity)
{
    auto &visited = *reinterpret_cast<uint32_t *>(entity + 0x5C);
    if (visited != var<uint32_t>(0x0095A6E4)) {
        auto *list = var<uint32_t *>(0x0095C7B8);
        auto &size = list[0x1770 / 4];
        static uint32_t s_last = 0;
        if (size == 0 && s_last > 0) {  // a new picture
            adapt_entity_distance(s_last);
            s_last = 0;
        }
        if (size < 380) {
            visited = var<uint32_t>(0x0095A6E4);
            list[size * 2] = reinterpret_cast<uint32_t>(entity);
            list[size * 2 + 1] = self[1];
            ++size;
            s_last = size;
            g_entity_most = std::max(g_entity_most, static_cast<int>(size));
        } else {
            ++g_entity_refused;
        }
    }

    return 0;
}

// Adds district slots to the memory map after the header of the amalgapak has been read.
void load_amalgapak()
{
    CDECL_CALL(0x00537650);

    auto *maps = var<uint8_t *>(0x0095C2F0);
    const auto count = var<int>(0x0095C7F4);
    uint32_t extra_max = 0;
    for (int i = 0; maps != nullptr && i < count; ++i) {
        // struct { char name[16]; struct { int partition, type, size, count; } [8]; }
        auto *entry = reinterpret_cast<uint32_t *>(maps + i * 0x90 + 0x10 + 6 * 0x10);
        if (entry[0] == 6 && entry[3] > 1 && entry[3] < static_cast<uint32_t>(g_cfg.district_slots)) {
            const uint32_t extra = (static_cast<uint32_t>(g_cfg.district_slots) - entry[3]) * entry[2];
            MEMORYSTATUSEX status{};
            status.dwLength = sizeof(status);
            GlobalMemoryStatusEx(&status);
            if (status.ullAvailVirtual < extra + (700ull << 20)) {
                log_line("district slots: only %u MB of address space left, %u kept",
                         static_cast<unsigned>(status.ullAvailVirtual >> 20),
                         entry[3]);
                continue;
            }
            log_line("district slots: %u -> %d (+%u KB)", entry[3], g_cfg.district_slots, extra / 1024);
            entry[3] = static_cast<uint32_t>(g_cfg.district_slots);
            extra_max = std::max(extra_max, extra);
        }
    }

    var<uint32_t>(0x0095C1C8) += extra_max;
}

// ---------------------------------------------------------------------------------------------
// Settings

int read_int(const char *key, int fallback)
{
    const auto text = modern_ini::get_string("Render", key, "");
    char *end = nullptr;
    const long value = std::strtol(text.c_str(), &end, 10);
    return (end == text.c_str() ? fallback : static_cast<int>(value));
}

float read_float(const char *key, float fallback, float low, float high)
{
    const auto text = modern_ini::get_string("Render", key, "");
    char *end = nullptr;
    const float value = std::strtof(text.c_str(), &end);
    return (end == text.c_str() ? fallback : std::clamp(value, low, high));
}

void read_config()
{
    auto &c = g_cfg;
    c.fps_limit = read_int("FpsLimit", 120);
    if (c.fps_limit != 0) {
        c.fps_limit = std::clamp(c.fps_limit, 30, 500);
    }
    c.vsync = read_int("VSync", 1) != 0;
    c.log_frame_stats = read_int("LogFrameStats", 0) != 0;
    c.per_frame_fixes = read_int("PerFrameFixes", 1) != 0;
    c.mouse_fix = read_int("MouseFix", 1) != 0;
    c.width = read_int("Width", 0);
    c.height = read_int("Height", 0);
    c.refresh_rate = read_int("RefreshRate", 0);
    c.borderless = read_int("Borderless", 1) != 0;
    c.run_in_background = read_int("RunInBackground", 0) != 0;
    c.widescreen = read_int("Widescreen", 1) != 0;
    c.fov_scale = read_float("FovScale", 1.0f, 0.5f, 1.5f);
    c.hud_centered = read_int("HudCentered", 0) != 0;
    c.text_offset_height = read_int("TextOffsetHeight", 0);
    c.msaa = std::clamp(read_int("MSAA", 0), 0, 8);
    c.anisotropy = std::clamp(read_int("Anisotropy", 16), 0, 16);
    c.draw_distance_scale = read_float("DrawDistanceScale", 1.0f, 0.5f, 4.0f);
    c.entity_distance_scale = read_float("EntityDistanceScale", 1.0f, 0.5f, 3.0f);
    c.lod_scale = read_float("LodScale", 1.0f, 0.5f, 8.0f);
    c.ground_distance = read_float("GroundDistance", 1.5f, 0.0f, 3.0f);
    c.ground_height = read_float("GroundHeight", 0.5f, 0.2f, 20.0f);
    c.sky_distance = read_float("SkyDistance", 20000.0f, 12000.0f, 40000.0f);
    c.fog_scale = read_float("FogScale", 1.0f, 0.1f, 5.0f);
    c.district_slots = std::clamp(read_int("DistrictSlots", 0), 0, DISTRICT_SLOTS_MAX);
    c.stream_look_ahead = read_float("StreamLookAhead", 0.0f, 0.0f, 4.0f);
    c.stream_look_ahead_max = read_float("StreamLookAheadMax", 60.0f, 0.0f, 150.0f);
    c.stream_keep = read_float("StreamKeep", 15.0f, 0.0f, 50.0f);
    c.batch_city_boxes = read_int("BatchCityBoxes", 1) != 0;
    c.hide_city_boxes = read_int("HideCityBoxes", 0) != 0;
}

bool differs(float value)
{
    return std::fabs(value - 1.0f) > 0.001f;
}

}  // namespace

void modern_render_limit_dialog()
{
    static int64_t s_last = 0;
    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    const int64_t step = frequency.QuadPart / picture_limit();
    const int64_t passed = query_counter() - s_last;
    if (passed >= 0 && passed < step) {
        wait_until(s_last + step, frequency.QuadPart);
    }
    s_last = query_counter();
}

// ---------------------------------------------------------------------------------------------
// Naked helpers

// Called at the start of rebuild_view_frame. The game treats every screen as 4:3 (nglGetScreenWidth and
// -Height are constants), so a wide picture is only stretched. Field of view and aspect ratio are widened
// together: the height of the picture stays the same (Hor+).
extern "C" void modern_render_update_view()
{
    const float factor = (g_cfg.widescreen ? widescreen_factor() : 1.0f);
    const float tangent = std::tan(var<float>(0x0095FC5C) * 0.5f);
    modern_render_fov = 2.0f * std::atan(tangent * factor * g_cfg.fov_scale * modern_camera_fov_scale());
    modern_render_aspect = var<float>(0x00921E20) * factor;
}

[[gnu::naked, gnu::noipa]] static void rebuild_view_frame_entry()
{
    asm("pushfd\n\t"
        "pushad\n\t"
        "cld\n\t"
        "call _modern_render_update_view\n\t"
        "popad\n\t"
        "popfd\n\t"
        "sub esp, 0xD8\n\t"
        "jmp dword ptr [_modern_render_rebuild_continue]");
}

// fld [esp + n]; fcomp [edx]; fnstsw ax   (distance to the camera against the LOD distance)
[[gnu::naked, gnu::noipa]] static void compare_lod_0c()
{
    asm("fld dword ptr [esp + 0x10]\n\t"
        "fmul dword ptr [_modern_render_inv_lod]\n\t"
        "fcomp dword ptr [edx]\n\t"
        "fnstsw ax\n\t"
        "ret");
}

[[gnu::naked, gnu::noipa]] static void compare_lod_1c()
{
    asm("fld dword ptr [esp + 0x20]\n\t"
        "fmul dword ptr [_modern_render_inv_lod]\n\t"
        "fcomp dword ptr [edx]\n\t"
        "fnstsw ax\n\t"
        "ret");
}

[[gnu::naked, gnu::noipa]] static void compare_lod_20()
{
    asm("fld dword ptr [esp + 0x24]\n\t"
        "fmul dword ptr [_modern_render_inv_lod]\n\t"
        "fcomp dword ptr [edx]\n\t"
        "fnstsw ax\n\t"
        "ret");
}

// Squared fade distance of entities: movzx ecx, [esi + 0x2E]; fstp [esp]
[[gnu::naked, gnu::noipa]] static void scale_entity_fade()
{
    asm("fmul dword ptr [_modern_render_fade_sq]\n\t"
        "movzx ecx, byte ptr [esi + 0x2E]\n\t"
        "fstp dword ptr [esp + 4]\n\t"
        "ret");
}

// Squared fade distance of static building parts: mov cl, [ebp + 0x10]; fstp [esp + 0x1C]
[[gnu::naked, gnu::noipa]] static void scale_lego_fade()
{
    asm("fmul dword ptr [_modern_render_fade_sq]\n\t"
        "mov cl, byte ptr [ebp + 0x10]\n\t"
        "fstp dword ptr [esp + 0x20]\n\t"
        "ret");
}

// The round corners of the sidewalks are objects of their own (sidewalk_corner_4m and _5m) that the game drops at 90 m,
// the ground around them is drawn up to 167 m: they get the distance of the ground. Same place as scale_lego_fade.
// ebp = placed part: +0x10 kind (0x10: not a mesh), +0x18 mesh; the first member of a mesh is its name, hash first.
[[gnu::naked, gnu::noipa]] static void scale_lego_fade_corner()
{
    asm("fmul dword ptr [_modern_render_fade_sq]\n\t"
        "test byte ptr [ebp + 0x10], 0x10\n\t"
        "jnz 2f\n\t"
        "mov edx, dword ptr [ebp + 0x18]\n\t"
        "test edx, edx\n\t"
        "jz 2f\n\t"
        "mov edx, dword ptr [edx]\n\t"
        "test edx, edx\n\t"
        "jz 2f\n\t"
        "mov edx, dword ptr [edx]\n\t"
        "cmp edx, 0x2104DCCC\n\t"
        "je 1f\n\t"
        "cmp edx, 0x2116F54D\n\t"
        "jne 2f\n\t"
        "1:\n\t"
        "fstp st(0)\n\t"
        "fld dword ptr [_modern_render_corner_sq]\n\t"
        "2:\n\t"
        "mov cl, byte ptr [ebp + 0x10]\n\t"
        "fstp dword ptr [esp + 0x20]\n\t"
        "ret");
}

// Parts of a district, esi = mesh (+0x24 height of the middle, +0x30 radius), st(0) = distance to its edge:
// fst [esp + 0x14]; fcomp [esp + 0x20]. For the ground the distance counts less, so it is drawn further out.
// Only eax is free here.
[[gnu::naked, gnu::noipa]] static void scale_ground_distance()
{
    asm("fld dword ptr [esi + 0x24]\n\t"
        "fcomp dword ptr [_modern_render_ground_height]\n\t"
        "fnstsw ax\n\t"
        "test ah, 0x01\n\t"
        "jz 2f\n\t"
        "cmp dword ptr [esi + 0x24], 0xBF000000\n\t"  // lower than -0.5: tunnels, docks
        "ja 2f\n\t"
        "cmp dword ptr [esi + 0x30], 0x41200000\n\t"  // small ones (10 m) only when they are sidewalks
        "jge 1f\n\t"
        "cmp dword ptr [esi + 0x24], 0x3D4CCCCD\n\t"  // 0.05
        "jl 2f\n\t"
        "cmp dword ptr [esi + 0x24], 0x3E23D70A\n\t"  // 0.16
        "jg 2f\n\t"
        "1:\n\t"
        "fmul dword ptr [_modern_render_ground]\n\t"
        "2:\n\t"
        "fst dword ptr [esp + 0x18]\n\t"
        "fcomp dword ptr [esp + 0x24]\n\t"
        "ret");
}

// Sidewalks are 0.2 m high slabs, their middle is at 0.1 m. The small ones among them were dropped at 30-150 m although
// they are part of the ground: they fade like a part of 30 m. mov edx, [esi + 0x30]; mov [esp + 0x24], edx
[[gnu::naked, gnu::noipa]] static void slab_radius()
{
    asm("mov edx, dword ptr [esi + 0x30]\n\t"
        "cmp edx, 0x41A00000\n\t"  // 20
        "jge 1f\n\t"
        "cmp dword ptr [esi + 0x24], 0x3D4CCCCD\n\t"
        "jl 1f\n\t"
        "cmp dword ptr [esi + 0x24], 0x3E23D70A\n\t"
        "jg 1f\n\t"
        "mov edx, 0x41F00000\n\t"  // 30
        "1:\n\t"
        "mov dword ptr [esp + 0x28], edx\n\t"
        "ret");
}

// ---------------------------------------------------------------------------------------------

static void patch_frame_rate()
{
    const bool timer = hook_call(0x005D7000, 0x005821D0, timer_next) && hook_call(0x005D702C, 0x005821D0, timer_next);

    if (timer && g_cfg.per_frame_fixes) {
        // Not 0x004B8414 (0.8): camera_target_info is built anew for every frame, nothing adds up there.
        for (const uint32_t operand : {0x006D3FC3u, 0x006D3FCEu, 0x006D3FDAu}) {
            repoint(operand, 0x0087EB6C, &g_factor_09);
        }
    }

    if (timer && g_cfg.mouse_fix) {
        hook_call(0x0081D24A, 0x00820C70, input_poll);
    }

    if (g_cfg.log_frame_stats || g_cfg.anisotropy > 1 || quality::measuring()) {
        hook_call(0x0076E9EE, 0x0076D1C0, after_flip);
    }
}

static void patch_display()
{
    hook_call(0x005AC3D2, 0x0081CFA0, read_resolution);

    if (expect(0x0076D9C4, {0x8B, 0x15, 0x98, 0x1F, 0x97, 0x00, 0xA1, 0xA4, 0x1F, 0x97, 0x00, 0x8B, 0x08, 0x68, 0x94,
                            0x1F, 0x97, 0x00, 0x68, 0xD0, 0x20, 0x97, 0x00, 0x6A, 0x50, 0x52, 0x53, 0x6A, 0x00, 0x50,
                            0xFF, 0x51, 0x40})) {
        call_and_nop(0x0076D9C4, 33, create_device);

        // Reset3DDevice would go back to 60 Hz.
        patch_value<uint8_t>(0x0076E83D, 0x75, 0xEB);

        // The game remembers the lights of at most 24 figures at once and crashes on the 25th
        // (0x00544382). Unused entries go back to the list after 10 frames, so it may grow: 32 blocks.
        patch_value<uint8_t>(0x0054434A, 0x01, 0x20);

        if (g_cfg.borderless && expect(0x005AC4B7, {0x6A, 0x03}) && expect(0x005AC4E2, {0x6A, 0x04}) &&
            expect(0x005AC4C7, {0xC7, 0x05, 0x30, 0x65, 0x94, 0x00, 0x00, 0x00, 0x00, 0x00})) {
            write_bytes(0x005AC4B8, {SW_SHOW});
            write_bytes(0x005AC4E3, {SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER});
            write_bytes(0x005AC4CD, {1});  // g_Windowed
        } else {
            g_cfg.borderless = false;
        }
    } else {
        g_cfg.borderless = false;
    }

    modern_device_patch(g_cfg.borderless);

    if (g_cfg.run_in_background) {
        hook_call(0x00594237, 0x005B87E0, stay_active);
    }

    if (g_cfg.text_offset_height > 0) {
        hook_call(0x005AC4A9, 0x0081C140, create_window);
    }

    if (g_cfg.anisotropy > 1 && expect(0x00401E9C, {0x8B, 0x44, 0x24, 0x18})) {
        hook_call(0x00401E2F, 0x0076DC30, set_min_filter);
        hook_call(0x00401E5D, 0x0076DC30, set_min_filter);
        hook_call(0x00401E86, 0x0076DC30, set_min_filter);
        // mov eax, [esp + 0x18] (always 3) -> push n; pop eax; nop. The limit of the card follows.
        write_bytes(0x00401E9C, {0x6A, static_cast<uint8_t>(g_cfg.anisotropy), 0x58, 0x90});
    }
}

static void patch_widescreen()
{
    if ((g_cfg.widescreen || differs(g_cfg.fov_scale) || modern_camera_uses_fov()) &&
        expect(0x0053A930, {0x81, 0xEC, 0xD8, 0x00, 0x00, 0x00})) {
        SET_JUMP(0x0053A930, rebuild_view_frame_entry);
        for (const uint32_t operand : {0x0053A9B6u, 0x0053ACAEu, 0x00524765u, 0x005245B4u}) {
            repoint(operand, 0x0095FC5C, &modern_render_fov);
        }
        for (const uint32_t operand : {0x0053A9CAu, 0x005247BBu, 0x005245CDu}) {
            repoint(operand, 0x00921E20, &modern_render_aspect);
        }
    }

    if (g_cfg.widescreen && expect(0x004173BD, {0xFF, 0x91, 0x78, 0x01, 0x00, 0x00})) {
        call_and_nop(0x004173BD, 6, set_card_matrix);
    }

    if (g_cfg.hud_centered && expect(0x00406EBB, {0xFF, 0x91, 0x78, 0x01, 0x00, 0x00})) {
        hook_call(0x00783674, 0x00783300, render_quad);
        hook_call(0x0077E666, 0x0077E940, string_x_to_clip);
        hook_call(0x0077E682, 0x0077E940, string_x_to_clip);
        hook_call(0x0076C6D8, 0x0076BAA0, project_point);
        for (const uint32_t call : {0x0060E545u, 0x006124C8u, 0x00612B06u, 0x00619E31u, 0x0061A051u}) {
            hook_call(call, 0x00501B20, place_on_hud);
        }
        repoint(0x00619E48, 0x0087EB88, &g_arrow_left);
        repoint(0x00619E63, 0x00893DF4, &g_arrow_right);
        call_and_nop(0x00406EBB, 6, set_frontend_matrix);
        hook_call(0x00641AA1, 0x0076B6D0, set_minimap_viewport);
    }
}

static void patch_minimap()
{
    if (expect(0x0063AEC0, {0x83, 0xEC, 0x54, 0x56, 0x57, 0x8B, 0xF9})) {
        SET_JUMP(0x0063AEC0, update_pois);
    }
}

// Holes in the ground: see scale_lego_fade_corner, scale_ground_distance and slab_radius. Before the others in
// patch_draw_distance because of 0x0053A2EB.
static void patch_ground()
{
    if (g_cfg.ground_distance <= 0) {
        return;
    }
    const float radius = 167.0f * g_cfg.draw_distance_scale;
    modern_render_corner_sq = std::max(radius * radius, 8100.0f * g_cfg.lod_scale * g_cfg.lod_scale);
    modern_render_fade_sq = g_cfg.lod_scale * g_cfg.lod_scale;
    modern_render_ground = 1.0f / std::max(g_cfg.ground_distance, 1.0f);
    modern_render_ground_height = g_cfg.ground_height;

    if (expect(0x0053A2EB, {0x8A, 0x4D, 0x10, 0xD9, 0x5C, 0x24, 0x1C})) {
        call_and_nop(0x0053A2EB, 7, scale_lego_fade_corner);
    }
    if (expect(0x0053D12F, {0xD9, 0x54, 0x24, 0x14, 0xD8, 0x5C, 0x24, 0x20}) &&
        expect(0x0053D171, {0x8B, 0x56, 0x30, 0x89, 0x54, 0x24, 0x24})) {
        call_and_nop(0x0053D12F, 8, scale_ground_distance);
        call_and_nop(0x0053D171, 7, slab_radius);
    }
}

static void patch_draw_distance()
{
    patch_ground();

    // Far plane of the sky. Its dome is up to 12 km away at the edge of the city and was cut off or taken for "nothing
    // drawn" by the look (a hole without haze at the horizon in the evening). daytime.cpp reads the same number.
    if (differs(g_cfg.sky_distance / 12000.0f)) {
        patch_value(0x0054E310, 12000.0f, g_cfg.sky_distance);
    }

    if (differs(g_cfg.draw_distance_scale)) {
        const float scale = g_cfg.draw_distance_scale;
        g_region_radius = 167.0f * scale;
        g_region_radius_sq = g_region_radius * g_region_radius;

        // Buildings and their parts from the loaded districts: min(far plane, 167)
        repoint(0x0053CEFE, 0x0088A430, &g_region_radius);
        patch_value(0x0053CF0A, 167.0f, g_region_radius);
        repoint(0x0053D379, 0x0088A430, &g_region_radius);
        patch_value(0x0053D381, 167.0f, g_region_radius);
        repoint(0x005470B8, 0x0088A46C, &g_region_radius_sq);

        // Simplified city behind it: 1700 m on the ground, 3000 m above 50 m, far plane 6000
        var<float>(0x00921F0C) *= scale * scale;
        var<float>(0x00921F10) *= scale * scale;
        patch_value(0x00540485, 6000.0f, 6000.0f * std::max(scale, 1.0f));

        // PCLISTBUFFER in KB: shl eax, 10 -> 12 (8 MB -> 32 MB)
        if (scale > 1.0f && expect(0x005AD27B, {0xC1, 0xE0, 0x0A})) {
            write_bytes(0x005AD27D, {0x0C});
        }
    }

    // More districts also mean more entities within the same distance.
    const bool more_districts = g_cfg.district_slots > DISTRICT_SLOTS_ORIGINAL;
    const bool entities_limited =
        (differs(g_cfg.entity_distance_scale) || more_districts) &&
        patch_value<uint32_t>(0x00888984, 0x00562A20, reinterpret_cast<uint32_t>(collect_entity));
    if (entities_limited && differs(g_cfg.entity_distance_scale)) {
        // Cars stay in reach, see crowd_patch
        const float cars = std::clamp(modern_ini::get_float("Crowd", "TrafficRadius", 120.0f), 90.0f, 160.0f);
        g_entity_least = std::max(g_entity_least, cars * 1.1f + 8.0f);
        var<float>(0x00921C80) *= g_cfg.entity_distance_scale;
    }

    if (differs(g_cfg.lod_scale)) {
        modern_render_inv_lod = 1.0f / g_cfg.lod_scale;
        modern_render_fade_sq = g_cfg.lod_scale * g_cfg.lod_scale;

        if (expect(0x00770200, {0xD9, 0x44, 0x24, 0x0C, 0xD8, 0x1A, 0xDF, 0xE0})) {
            call_and_nop(0x00770200, 8, compare_lod_0c);
        }
        if (expect(0x00770165, {0xD9, 0x44, 0x24, 0x1C, 0xD8, 0x1A, 0xDF, 0xE0})) {
            call_and_nop(0x00770165, 8, compare_lod_1c);
        }
        if (expect(0x00507711, {0xD9, 0x44, 0x24, 0x20, 0xD8, 0x1A, 0xDF, 0xE0})) {
            call_and_nop(0x00507711, 8, compare_lod_20);
        }
        if (expect(0x0051E8EA, {0x0F, 0xB6, 0x4E, 0x2E, 0xD9, 0x1C, 0x24})) {
            call_and_nop(0x0051E8EA, 7, scale_entity_fade);
        }
        if (g_cfg.ground_distance <= 0 && expect(0x0053A2EB, {0x8A, 0x4D, 0x10, 0xD9, 0x5C, 0x24, 0x1C})) {
            call_and_nop(0x0053A2EB, 7, scale_lego_fade);
        }

        for (int i = 0; i < 16; ++i) {
            g_fade_distances[i] = (&var<float>(0x00921E48))[i] * g_cfg.lod_scale;
        }
        repoint(0x0053D1B2, 0x00921E48, g_fade_distances);
    }

    // Only visible with the game's own option "distance clipping": end = 100 + percent * 1900
    if (differs(g_cfg.fog_scale)) {
        g_fog_range = 1900.0f * g_cfg.fog_scale;
        repoint(0x0054E430, 0x0088A444, &g_fog_range);
        repoint(0x0054044C, 0x0088A444, &g_fog_range);
        var<float>(0x0093AE74) = 100.0f + g_fog_range;
    }

    // First: with BoxFade the boxes are hidden there and HideCityBoxes is not needed.
    popin_patch({167.0f * g_cfg.draw_distance_scale, g_cfg.lod_scale, g_cfg.batch_city_boxes, g_cfg.ground_distance > 1});

    // The boxes may only disappear where the real buildings are drawn in full: up to 147 of 167 m in the
    // original, further out when both the draw distance and the fading of small objects are extended.
    district_options districts{};
    districts.slots = (entities_limited ? g_cfg.district_slots : 0);
    districts.look_ahead = g_cfg.stream_look_ahead;
    districts.look_ahead_max = g_cfg.stream_look_ahead_max;
    districts.keep = g_cfg.stream_keep;
    districts.box_distance =
        (g_cfg.hide_city_boxes && !popin::g_boxes ? 147.0f * std::min(g_cfg.draw_distance_scale, g_cfg.lod_scale) : 0.0f);
    districts.log = g_cfg.log_frame_stats;
    g_cfg.district_slots = districts_patch(districts, log_line);
    if (g_cfg.district_slots > DISTRICT_SLOTS_ORIGINAL) {
        hook_call(0x0055BAA7, 0x00537650, load_amalgapak);
    }
}

void modern_render_patch()
{
    read_config();
    if (g_cfg.log_frame_stats) {
        log_line("start: FpsLimit %d, VSync %d, Borderless %d, DrawDistanceScale %.2f, LodScale %.2f",
                 g_cfg.fps_limit,
                 g_cfg.vsync,
                 g_cfg.borderless,
                 static_cast<double>(g_cfg.draw_distance_scale),
                 static_cast<double>(g_cfg.lod_scale));
    }

    vrr::start();
    patch_frame_rate();
    patch_display();
    patch_widescreen();
    patch_minimap();
    patch_draw_distance();
    city_boxes_patch();
    profile_patch();
}

// Everything else is part of the device or of patched code.
void reload::render()
{
    const auto before = g_cfg;
    read_config();
    const int fps_limit = g_cfg.fps_limit;
    const float fov_scale = g_cfg.fov_scale;
    g_cfg = before;
    g_cfg.fps_limit = fps_limit;
    g_cfg.fov_scale = fov_scale;
}
