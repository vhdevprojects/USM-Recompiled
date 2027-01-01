#include "profile.h"

#include "city_boxes.h"
#include "controller_ini.h"

#include "utility.h"
#include "variable.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

// All times are kept as 64 bit integers, the x87 unit of the game only has 24 bits.

namespace profile {

bool g_active = false;
uint32_t g_counters[C_COUNT]{};

namespace {

constexpr const char *NAMES[P_COUNT] = {"frame", "stream", "texture", "game", "world", "terrain", "render",
                                        "city", "send", "look", "shadows", "parts", "present", "limit"};
constexpr int64_t INTERVAL = 5'000'000;
constexpr int BINS = 400;  // of 0.25 ms

int64_t g_frequency = 1;
int64_t g_last = 0;
int64_t g_interval_start = 0;
int64_t g_now[P_COUNT]{};  // microseconds of the current picture
int64_t g_sum[P_COUNT]{};
int64_t g_max[P_COUNT]{};
uint64_t g_counted[C_COUNT]{};
uint64_t g_boxes = 0;
int g_frames = 0;
int g_bins[BINS]{};
int64_t g_slow = 25'000;
int g_slow_lines = 0;
std::string g_text;
char g_note[80]{};
int64_t g_note_time = 0;

int64_t microseconds(int64_t ticks)
{
    return ticks * 1'000'000 / g_frequency;
}

void line(const std::string &text)
{
    char head[32];
    std::snprintf(head, sizeof(head), "%10lu [Profile] ", GetTickCount());
    g_text += head + text + "\n";
}

std::string ms(int64_t us)
{
    char text[32];
    const auto tenths = static_cast<int>((us + 50) / 100);
    std::snprintf(text, sizeof(text), "%d.%d", tenths / 10, tenths % 10);
    return text;
}

std::string percentile(int parts_of_1000)
{
    int left = g_frames * parts_of_1000 / 1000;
    int bin = 0;
    while (bin < BINS - 1 && (left -= g_bins[bin]) >= 0) {
        ++bin;
    }
    return ms((bin + 1) * 250);
}

void write()
{
    std::string text = std::to_string(g_frames) + " frames, ms average/max:";
    for (int i = 0; i < P_COUNT; ++i) {
        text += std::string(" ") + NAMES[i] + " " + ms(g_sum[i] / g_frames) + "/" + ms(g_max[i]);
    }
    line(text);
    const auto per_frame = [](uint64_t n) { return std::to_string(n / static_cast<uint64_t>(g_frames)); };
    line("frame 50% " + percentile(500) + " 99% " + percentile(990) + " ms, per frame " + per_frame(g_counted[C_DRAWS]) +
         " draws, " + per_frame(g_counted[C_STATES]) + " states, " + per_frame(g_counted[C_CONSTANTS]) +
         " constant calls, " + per_frame(g_boxes) + " city boxes, textures in 5 s " +
         std::to_string(g_counted[C_TEXTURES]));

    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fputs(g_text.c_str(), file);
        std::fclose(file);
    }

    g_text.clear();
    std::memset(g_sum, 0, sizeof(g_sum));
    std::memset(g_max, 0, sizeof(g_max));
    std::memset(g_counted, 0, sizeof(g_counted));
    std::memset(g_bins, 0, sizeof(g_bins));
    g_boxes = 0;
    g_frames = 0;
    g_slow_lines = 0;
}

// ---------------------------------------------------------------------------------------------
// Calls of the game: measured from outside, whoever they lead to

uint32_t g_targets[8]{};

template <int Index, section_t Section>
void __fastcall this_float(void *self, void *, uint32_t seconds)
{
    scope time{Section};
    reinterpret_cast<void(__fastcall *)(void *, void *, uint32_t)>(g_targets[Index])(self, nullptr, seconds);
}

template <int Index, section_t Section>
void __cdecl plain_float(uint32_t seconds)
{
    scope time{Section};
    reinterpret_cast<void(__cdecl *)(uint32_t)>(g_targets[Index])(seconds);
}

template <int Index, section_t Section>
void __fastcall this_only(void *self, void *)
{
    scope time{Section};
    reinterpret_cast<void(__fastcall *)(void *, void *)>(g_targets[Index])(self, nullptr);
}

template <typename Func>
void measure(uint32_t address, int index, Func func)
{
    const auto *code = reinterpret_cast<const uint8_t *>(address);
    if (*code != 0xE8) {
        return;
    }

    int32_t distance = 0;
    std::memcpy(&distance, code + 1, 4);
    const uint32_t target = address + 5 + static_cast<uint32_t>(distance);
    if (g_targets[index] == 0 || g_targets[index] == target) {
        g_targets[index] = target;
        REDIRECT(address, func);
    }
}

}  // namespace

int64_t begin()
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}

void end(section_t section, int64_t start)
{
    g_now[section] += microseconds(begin() - start);
}

void add_note(const char *text, int64_t start)
{
    const int64_t time = microseconds(begin() - start);
    if (time > g_note_time) {
        g_note_time = time;
        std::snprintf(g_note, sizeof(g_note), "%s", text);
    }
}

void frame()
{
    if (!g_active) {
        return;
    }

    const int64_t now = begin();
    if (g_last == 0) {
        g_last = g_interval_start = now;
        std::memset(g_now, 0, sizeof(g_now));
        std::memset(g_counters, 0, sizeof(g_counters));
        city_boxes_count();
        return;
    }

    g_now[P_FRAME] = microseconds(now - g_last);
    g_last = now;
    g_now[P_GAME] = std::max<int64_t>(g_now[P_GAME] - g_now[P_WORLD], 0);

    if (g_now[P_FRAME] > g_slow && g_slow_lines < 40) {
        ++g_slow_lines;
        std::string text = "slow frame:";
        for (int i = 0; i < P_COUNT; ++i) {
            if (g_now[i] >= 500) {
                text += std::string(" ") + NAMES[i] + " " + ms(g_now[i]);
            }
        }
        text += ", " + std::to_string(g_counters[C_TEXTURES]) + " textures";
        if (g_note_time > 0) {
            text += ", longest " + std::string(g_note) + " " + ms(g_note_time);
        }
        line(text);
    }

    ++g_frames;
    ++g_bins[std::min<int64_t>(g_now[P_FRAME] / 250, BINS - 1)];
    for (int i = 0; i < P_COUNT; ++i) {
        g_sum[i] += g_now[i];
        g_max[i] = std::max(g_max[i], g_now[i]);
        g_now[i] = 0;
    }
    for (int i = 0; i < C_COUNT; ++i) {
        g_counted[i] += g_counters[i];
        g_counters[i] = 0;
    }
    g_boxes += static_cast<uint64_t>(city_boxes_count());
    g_note_time = 0;

    if (microseconds(now - g_interval_start) >= INTERVAL) {
        g_interval_start = now;
        write();
        g_last = begin();  // without the writing itself
    }
}

}  // namespace profile

void profile_patch()
{
    using namespace profile;
    if (modern_ini::get_int("Render", "Profile", 0) == 0) {
        return;
    }

    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    g_frequency = frequency.QuadPart;
    g_slow = std::max(modern_ini::get_int("Render", "ProfileSlowMs", 25), 1) * 1000;

    measure(0x005D70A6, 0, plain_float<0, P_STREAM>);
    measure(0x005D70B8, 1, this_float<1, P_GAME>);
    measure(0x0055A0F7, 2, this_float<2, P_WORLD>);
    measure(0x00558523, 3, this_float<3, P_TERRAIN>);
    measure(0x00741CD3, 4, this_only<4, P_RENDER>);
    for (const uint32_t address : {0x0054261Au, 0x0054B15Eu, 0x0054B2FBu}) {
        measure(address, 5, this_only<5, P_CITY>);
    }
    // nglListSend takes one argument that is no float, for the wrapper that makes no difference.
    for (const uint32_t address : {0x00515190u, 0x005BACFDu, 0x005BAD2Cu, 0x005BB2BCu, 0x005BB305u, 0x005BB376u,
                                   0x005BB3B7u, 0x005DA633u, 0x005DA660u, 0x0060BC2Bu, 0x006191FAu, 0x00629B8Fu,
                                   0x00629DCAu, 0x00738BE9u, 0x0073EB10u, 0x0076A369u}) {
        measure(address, 6, plain_float<6, P_SEND>);
    }
    g_active = true;
}
