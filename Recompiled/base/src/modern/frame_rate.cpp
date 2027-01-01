#include "frame_rate.h"

#include "controller_ini.h"
#include "func_wrapper.h"
#include "log.h"
#include "utility.h"
#include "variable.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

// Referenced by the naked helpers below.
extern "C" {
float g_frame_rate_half __asm__("frame_rate_half_value") __attribute__((used)) = 0.5f;
float g_frame_rate_tick __asm__("frame_rate_tick_value") __attribute__((used)) = 1.0f / 30.0f;
}

namespace {

bool g_enabled = false;

// main_menu_start::Update (0x00636AA0): the title fades in by 0.02 or 0.002 per frame
float g_title_fast = 0.02f;
double g_title_slow = 0.002;
// Enemy AI (0x006FB7F0): the time to keep going grows by 0.1 per frame
float g_ai_patience = 0.1f;
// Walking characters (0x004F1300): less than 1 cm per frame counts as standing still, the square of it
float g_still = 0.0001f;

struct exact_clock {
    int64_t nanoseconds = 0;
    float written = 0.0f;
};

exact_clock g_clocks[2];

bool matches(uint32_t address, const void *expected, size_t size)
{
    if (std::memcmp(reinterpret_cast<const void *>(address), expected, size) == 0) {
        return true;
    }

    sp_log("frame_rate: unexpected bytes at 0x%08X, fix skipped", static_cast<unsigned>(address));
    return false;
}

template<typename T>
void repoint(uint32_t instruction, uint8_t opcode, uint32_t original, const T *variable, uint8_t modrm = 0x05)
{
    uint8_t expected[6]{opcode, modrm};
    std::memcpy(expected + 2, &original, 4);
    if (matches(instruction, expected, sizeof(expected))) {
        const auto target = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(variable));
        std::memcpy(reinterpret_cast<void *>(instruction + 2), &target, 4);
    }
}

// swing_inode::update_pendulums (0x0045B606): the slack of a new web is halved every frame:
//   slack = (slack + length) * 0.5
// Here: length + (slack - length) * 0.5^(30 dt). The length is at [esp + 10h] of the caller, the result
// stays on the FPU stack.
[[gnu::naked, gnu::noipa]] void swing_slack()
{
    __asm__("fld dword ptr ds:[0x9581D8]\n\t"
            "fsub dword ptr [esp + 0x14]\n\t"
            "fmul dword ptr [frame_rate_half_value]\n\t"
            "fadd dword ptr [esp + 0x14]\n\t"
            "ret");
}

// damage_interface::frame_advance (0x004EC5D3): an integer changes by "rate * dt" and is cut off every frame,
// so small steps lose the fraction: gains vanish and losses are too large. Counts at 30 Hz like the original.
[[gnu::naked, gnu::noipa]] void integer_rate()
{
    __asm__("fmul dword ptr [frame_rate_tick_value]\n\t"
            "fiadd dword ptr ds:[esi + 0x22C]\n\t"
            "ret");
}

// Same as wds_time_manager::frame_advance (0x0051E7D0), called by the original world_dynamics_system.
void __fastcall time_manager_advance(uint8_t *self, void *, float seconds)
{
    auto field = [self](int offset) -> float & { return *reinterpret_cast<float *>(self + offset); };

    field(0x18) = seconds;
    field(0x10) = (1.0f - field(0x14)) * field(0x10) + seconds * field(0x14);
    ++*reinterpret_cast<int *>(self + 0x0C);
    frame_rate_advance_clock(0, field(0x04), seconds);
    frame_rate_advance_clock(1, field(0x08), seconds);

    using get_ival_t = int(__cdecl *)(int);
    self[0x1C] = reinterpret_cast<get_ival_t>(0x00578480)(0x1B) != 0;
}

}  // namespace

void frame_rate_step(float seconds)
{
    if (!g_enabled) {
        return;
    }

    const float frames = std::clamp(seconds, 0.0f, 0.1f) * 30.0f;
    g_frame_rate_half = std::pow(0.5f, frames);
    g_title_fast = 0.02f * frames;
    g_title_slow = static_cast<double>(0.002f * frames);
    g_ai_patience = 0.1f * frames;
    g_still = 0.0001f * frames * frames;

    static float phase = 0.0f;
    phase += frames;
    const bool tick = phase >= 0.999f;
    g_frame_rate_tick = tick ? 1.0f / 30.0f : 0.0f;
    phase = tick ? std::clamp(phase - 1.0f, 0.0f, 1.0f) : phase;
}

float frame_rate_half()
{
    return g_frame_rate_half;
}

void frame_rate_advance_clock(int clock, float &value, float seconds)
{
    if (!g_enabled) {
        value += seconds;
        return;
    }

    auto &exact = g_clocks[clock];
    // Set by somebody else: new level, savegame, script
    if (std::memcmp(&exact.written, &value, sizeof(value)) != 0) {
        exact.nanoseconds = static_cast<int64_t>(value * 1e9f);
    }

    exact.nanoseconds += static_cast<int64_t>(seconds * 1e9f);
    value = static_cast<float>(exact.nanoseconds) * 1e-9f;
    exact.written = value;
}

void frame_rate_patch()
{
    if (modern_ini::get_int("Render", "HighFpsFixes", 1) == 0) {
        return;
    }

    g_enabled = true;

    static constexpr uint8_t SLACK[]{0xD9, 0x05, 0xD8, 0x81, 0x95, 0x00, 0xD8, 0x44,
                                     0x24, 0x10, 0xD8, 0x0D, 0x44, 0x0D, 0x87, 0x00};
    if (matches(0x0045B606, SLACK, sizeof(SLACK))) {
        std::memset(reinterpret_cast<void *>(0x0045B606), 0x90, sizeof(SLACK));
        REDIRECT(0x0045B606, swing_slack);
    }

    static constexpr uint8_t CLOCK[]{0xE8, 0x4B, 0x64, 0xFC, 0xFF};  // call 0x0051E7D0
    if (matches(0x00558380, CLOCK, sizeof(CLOCK))) {
        REDIRECT(0x00558380, time_manager_advance);
    }

    static constexpr uint8_t RATE[]{0xD8, 0x4C, 0x24, 0x08, 0xDA, 0x86, 0x2C, 0x02, 0x00, 0x00};
    if (matches(0x004EC5D3, RATE, sizeof(RATE))) {
        std::memset(reinterpret_cast<void *>(0x004EC5D3), 0x90, sizeof(RATE));
        REDIRECT(0x004EC5D3, integer_rate);
    }

    repoint(0x004F1300, 0xD8, 0x008711FC, &g_still, 0x1D);
    // Crawling: the search for an edge stops below 1 cm per frame as well (outside, inside)
    repoint(0x0047C0F4, 0xD8, 0x008711FC, &g_still, 0x1D);
    repoint(0x0047B2E4, 0xD8, 0x008711FC, &g_still, 0x1D);
    repoint(0x00636AE5, 0xD8, 0x00889850, &g_title_fast);
    repoint(0x00636AF3, 0xDC, 0x00895AC8, &g_title_slow);
    repoint(0x006FB832, 0xD8, 0x008820A4, &g_ai_patience);
}
