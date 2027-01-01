// Shorter start and loading times.
//
// While a level is loading, the game calls the loading screen (FrontEndMenuSystem, 0x00619030) again and again:
// once per processed object group and in every round of resource_pack_streamer::flush (0x00551200). The function
// waits until the timer has a new step of 1/30 s before it draws, so each of these calls blocks the loading for
// up to 33 ms. Here the screen is drawn only if a picture is due, all other calls return at once.

#include "loading.h"

#include "controller_ini.h"

#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <algorithm>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>

namespace {

struct config_t {
    bool skip_logos;
    float legal_seconds;
    bool skip_dxdiag;
    bool fast_load;
    int picture_interval;
    bool file_cache;
    bool log_times;
};

config_t g_cfg{};
float g_legal_seconds = 4.0f;

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Loading] ", GetTickCount());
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
    if (modern_ini::bytes_match(address, bytes.begin(), bytes.size())) {
        return true;
    }

    log_line("0x%08X: unexpected bytes, patch skipped", static_cast<unsigned>(address));
    return false;
}

bool leads_to(uint32_t address, uint32_t original)
{
    const auto *code = reinterpret_cast<const uint8_t *>(address);
    uint32_t rel = 0;
    std::memcpy(&rel, code + 1, 4);
    if (code[0] == 0xE8 && address + 5 + rel == original) {
        return true;
    }

    log_line("0x%08X: call does not lead to 0x%08X, hook skipped",
             static_cast<unsigned>(address),
             static_cast<unsigned>(original));
    return false;
}

double now_ms()
{
    static const double period = []() {
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        return 1000.0 / static_cast<double>(frequency.QuadPart);
    }();

    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return static_cast<double>(counter.QuadPart) * period;
}

// ---------------------------------------------------------------------------------------------
// Loading screen

struct meter_stats {
    int drawn;
    int skipped;
    double time;  // spent in the loading screen, including waiting
};

meter_stats g_stats{};

// The parts of the game timer (0x00965BF0) used by Timer::next (0x005821D0).
struct timer_view {
    char pad_0[0x34];
    float step;
    char pad_38[4];
    float accumulated;
    float simulated;
};

static_assert(offsetof(timer_view, step) == 0x34);
static_assert(offsetof(timer_view, accumulated) == 0x3C);
static_assert(offsetof(timer_view, simulated) == 0x40);

// True if the original would advance the menu (with the wait) and present a picture of its own.
bool would_wait_and_draw()
{
    const auto *game = var<const uint8_t *>(0x009682E0);
    if (game == nullptr || var<timer_view *>(0x00965BF0) == nullptr || var<uint8_t>(0x0096B44A) == 0) {
        return false;
    }

    if (game[0x165] != 0 || game[0x166] != 0) {
        return false;
    }

    if (game[0x4D] == 0) {  // level not completely loaded
        return true;
    }

    const auto *gamefile = *reinterpret_cast<const uint8_t *const *>(game + 0xC0);
    return gamefile != nullptr && gamefile[0x4C1] != 0;
}

// Replaces both calls of 0x00619030 (thiscall, one argument: 1 = draw into the scene of the caller).
void __fastcall draw_loading_screen(void *self, void *, int in_scene)
{
    using original_t = void(__fastcall *)(void *, void *, int);
    const auto original = reinterpret_cast<original_t>(0x00619030);

    static double next_picture = 0.0;

    const bool relevant = (in_scene & 0xFF) == 0 && would_wait_and_draw();
    if (!relevant) {
        original(self, nullptr, in_scene);
        return;
    }

    const double start = now_ms();
    if (g_cfg.fast_load) {
        if (start < next_picture) {
            // The game releases meshes and textures only if this counter has moved on since their last use.
            // nglFlip counts it up; 0x00510780 does the same by hand for calls without a picture.
            ++var<uint32_t>(0x00972904);
            ++g_stats.skipped;
            return;
        }

        // A full step is due by our clock, never wait for the last fraction of it.
        auto *timer = var<timer_view *>(0x00965BF0);
        timer->accumulated = std::max(timer->accumulated, timer->simulated + timer->step + 0.0001f);
    }

    original(self, nullptr, in_scene);

    const double end = now_ms();
    ++g_stats.drawn;
    g_stats.time += end - start;

    if (g_cfg.fast_load) {
        // At least half of the time belongs to the loading, even if a picture takes long.
        next_picture = std::max(start + g_cfg.picture_interval, end + g_cfg.picture_interval * 0.5);

        // Do not let the game catch up on the skipped time afterwards. (The menu may have replaced the timer.)
        if (auto *timer = var<timer_view *>(0x00965BF0);
            timer != nullptr && timer->accumulated - timer->simulated > timer->step) {
            timer->simulated = timer->accumulated - timer->step;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Start

// Same result as for a missing file: the menu goes on with the next logo, then with the title.
bool skip_movie(const char *, const char *, bool)
{
    return false;
}

// 0x0081C2A0 asks DxDiag whether DirectX 9.0c is installed.
int directx_is_installed(int, int, int)
{
    return 1;
}

// The mouse pointer (0x13C bytes, constructor 0x005A6670) contains a texture of ngl, of which the original only sets
// the picture and the name. The rest is what malloc left there: if the byte of the format happens to be 0x10, the
// pointer counts as an animated texture with a list of frames, and drawing it reads any address (crash at 0x007754DD).
void *__fastcall create_cursor(void *self, void *, const wchar_t *file, int width, int height)
{
    std::memset(self, 0, 0x13C);
    using original_t = void *(__fastcall *)(void *, void *, const wchar_t *, int, int);
    return reinterpret_cast<original_t>(0x005A6670)(self, nullptr, file, width, height);
}

// ---------------------------------------------------------------------------------------------
// Measuring

double g_level_start = 0.0;

// 0x0055C6E0, the blocking part of loading a level
void __fastcall load_level(void *self, void *)
{
    g_stats = {};
    g_level_start = now_ms();

    using original_t = void(__fastcall *)(void *, void *);
    reinterpret_cast<original_t>(0x0055C6E0)(self, nullptr);

    log_line("level data: %.0f ms, loading screen %.0f ms of it (%d pictures, %d calls without)",
             now_ms() - g_level_start,
             g_stats.time,
             g_stats.drawn,
             g_stats.skipped);
}

// 0x0050B560, called when the level is complete and the menu is closed
void __fastcall level_ready(void *self, void *)
{
    log_line("level ready: %.0f ms after the start of loading", now_ms() - g_level_start);

    using original_t = void(__fastcall *)(void *, void *);
    reinterpret_cast<original_t>(0x0050B560)(self, nullptr);
}

void read_config()
{
    using namespace modern_ini;
    const char *section = "Loading";
    g_cfg.skip_logos = get_int(section, "SkipLogos", 1) != 0;
    g_cfg.legal_seconds = std::clamp(get_float(section, "LegalSeconds", 1.0f), 0.1f, 4.0f);
    g_cfg.skip_dxdiag = get_int(section, "SkipDxDiag", 1) != 0;
    g_cfg.fast_load = get_int(section, "FastLoad", 1) != 0;
    g_cfg.picture_interval = std::clamp(get_int(section, "PictureInterval", 34), 34, 250);
    g_cfg.file_cache = get_int(section, "FileCache", 0) != 0;
    g_cfg.log_times = get_int(section, "LogTimes", 0) != 0;
}

}  // namespace

void loading_patch()
{
    read_config();

    if (g_cfg.log_times) {
        log_line("start: SkipLogos %d, LegalSeconds %.1f, SkipDxDiag %d, FastLoad %d, PictureInterval %d, FileCache %d",
                 g_cfg.skip_logos,
                 g_cfg.legal_seconds,
                 g_cfg.skip_dxdiag,
                 g_cfg.fast_load,
                 g_cfg.picture_interval,
                 g_cfg.file_cache);
    }

    if (expect(0x005AD224, {0x68, 0x3C, 0x01, 0x00, 0x00}) && leads_to(0x005AD24A, 0x005A6670)) {
        REDIRECT(0x005AD24A, create_cursor);
    }

    if (g_cfg.skip_logos) {
        // Only the four calls in FrontEndMenuSystem::GoNextState. Story movies are started elsewhere.
        for (const uint32_t address : {0x00635D61u, 0x00635D79u, 0x00635D91u, 0x00635DA6u}) {
            if (leads_to(address, 0x006299E0)) {
                REDIRECT(address, skip_movie);
            }
        }
    }

    // main_menu_legal::Update: fcomp dword ptr [0x008930C0] (4.0, shared constant)
    if (g_cfg.legal_seconds < 4.0f && expect(0x00636A7A, {0xD8, 0x1D, 0xC0, 0x30, 0x89, 0x00})) {
        g_legal_seconds = g_cfg.legal_seconds;
        *reinterpret_cast<uint32_t *>(0x00636A7C) = reinterpret_cast<uint32_t>(&g_legal_seconds);
    }

    if (g_cfg.skip_dxdiag && leads_to(0x005AC301, 0x0081C2A0)) {
        REDIRECT(0x005AC301, directx_is_installed);
    }

    if (g_cfg.fast_load || g_cfg.log_times) {
        if (leads_to(0x0061924B, 0x00619030) && leads_to(0x006299D0, 0x00619030)) {
            REDIRECT(0x0061924B, draw_loading_screen);
            REDIRECT(0x006299D0, draw_loading_screen);
        }
    }

    // nfd_win32_FileOpen: and eax, FILE_FLAG_NO_BUFFERING. Without the flag Windows keeps the data in memory.
    if (g_cfg.file_cache && expect(0x0079FF1D, {0x25, 0x00, 0x00, 0x00, 0x20})) {
        *reinterpret_cast<uint8_t *>(0x0079FF21) = 0;
    }

    if (g_cfg.log_times && leads_to(0x0055D409, 0x0055C6E0) && leads_to(0x0055D43C, 0x0050B560)) {
        REDIRECT(0x0055D409, load_level);
        REDIRECT(0x0055D43C, level_ready);
    }
}
