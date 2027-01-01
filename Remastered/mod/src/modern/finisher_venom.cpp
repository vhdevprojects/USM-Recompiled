// The finishing attacks of Venom, see finisher_moves.h
//
// His tentacles are those of the game: five tubes hang on his figure (tongue and four tentacles) and take their six points
// and their thickness from the animation, right before they are drawn. While one of these moves plays they get both from
// the table instead, with the end tied to where the enemy really is. Shading, shadow and ink are those of the game.

#include "finisher.h"
#include "finisher_moves.h"

#include "carnage.h"
#include "controller.h"
#include "controller_ini.h"
#include "daytime.h"
#include "utility.h"

// The hunger bar pays for the moves. [Finisher] TestHunger=1: always full
#include "symbiote_moves.h"
#define HUNGER_BAR

#include <windows.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <string>

namespace finisher {
namespace {

#include "finisher_venom.inc"

constexpr sound_t sound(float at, uint32_t name, float volume = 1, float pitch = 1) { return {at, name, volume, pitch}; }

void light_on_tentacles(painter &to, const move_t &, float);

constexpr move_t MOVES[] = {
    // Takes the head in one hand, lifts him, whirls him over the shoulder and rams him face first into the ground
    {.name = "pound",
     .hero = POUND_HERO,
     .foe = POUND_FOE,
     .steps = POUND_STEPS,
     .contact = 1.36f,
     .tie = 1.7f,
     .release = 2.4f,
     .fix_hero = {0.1f, 0.38f},
     .fix_foe = {0, 0.1f},
     .turn = 40,
     .free_way = 4.4f,
     .height = 3.4f,
     .slam = true,
     .freeze = 0.13f,
     .slow = 0.3f,
     .slow_time = 0.4f,
     .eye = {{4.3f, 1.0f, 2.6f}, {3.7f, 0.7f, 3.0f}},
     .look_at_foe = 0.45f,
     .finish = ending::beaten,
     .sounds = {{sound(0.1f, to_hash("VEN_Exert_2")), sound(0.4f, to_hash("IMP_Punch_Heavy_1"), 0.6f, 0.8f), sound(0.86f, to_hash("VEN_Exert_Roar_2")),
                 sound(1.0f, to_hash("VenomBigSwing1"), 1, 0.9f), sound(1.355f, to_hash("IMP_Punch_Heavy_2"), 1, 0.7f),
                 sound(1.36f, to_hash("VN_JumpLand_Cement")), sound(1.5f, to_hash("IMP_Bodyfall_2"), 0.8f, 0.9f)}},
     .taps = {{{1.5f, {FOE, FOE_FOOT_L, {}}, 0.35f, true}}}},
    // Two tentacles from the back take him by the waist, swing him once around and let go
    {.name = "sling",
     .hero = SLING_HERO,
     .foe = SLING_FOE,
     .steps = SLING_STEPS,
     .contact = 1.74f,
     .tie = 2.2f,
     .release = 2.2f,
     .fix_hero = {0, 0.1f},
     .fix_foe = {0.42f, 0.72f},
     .turn = 60,
     .free_way = 8.3f,
     .height = 3.8f,
     .around = 3.5f,
     .slam = true,
     .freeze = 0.08f,
     .slow = 0.35f,
     .slow_time = 0.35f,
     .eye = {{4.6f, 1.5f, 1.8f}, {4.2f, 1.1f, 3.6f}},
     .look_at_foe = 0.45f,
     .finish = ending::beaten,
     .sounds = {{sound(0.06f, to_hash("VEN_Exert_2")), sound(0.13f, to_hash("VN_QuickTentacle_Lash")), sound(0.31f, to_hash("IMP_Punch_Heavy_1"), 0.7f, 0.9f),
                 sound(0.62f, to_hash("VN_BigJumpWhoosh")), sound(1.08f, to_hash("VEN_Exert_Roar_1")), sound(1.26f, to_hash("VN_QuickTentacle_Lash"), 1, 0.85f),
                 sound(1.735f, to_hash("IMP_Punch_Heavy_2"), 0.9f, 0.8f), sound(1.74f, to_hash("IMP_Bodyfall_2")), sound(2.15f, to_hash("IMP_Bodyfall_3"), 0.7f)}},
     .taps = {{{0.32f, {FOE, FOE_HIP, {}}, 0.4f, false}}},
     .draw = light_on_tentacles},
    // Draws him up to his face, roars at him, then the back of the claw
    {.name = "roar",
     .hero = ROAR_HERO,
     .foe = ROAR_FOE,
     .steps = ROAR_STEPS,
     .contact = 1.58f,
     .tie = 2.3f,
     .release = 2.3f,
     .fix_hero = {0, 0.1f},
     .fix_foe = {0.34f, 0.68f},
     .turn = 60,
     .free_way = 7.9f,
     .height = 3.2f,
     .freeze = 0.12f,
     .slow = 0.25f,
     .slow_time = 0.4f,
     .eye = {{3.1f, 1.7f, 1.2f}, {4.0f, 1.2f, 2.4f}},
     .look_at_foe = 0.45f,
     .finish = ending::beaten,
     .sounds = {{sound(0.12f, to_hash("VN_QuickTentacle_Lash")), sound(0.3f, to_hash("IMP_Punch_Heavy_1"), 0.6f, 0.9f), sound(0.4f, to_hash("VEN_Inhale2")),
                 sound(0.84f, to_hash("VEN_Exert_Roar_1")), sound(0.82f, to_hash("VEN_Exert_Roar_6"), 0.9f, 0.95f), sound(1.42f, to_hash("VenomBigSwing3")),
                 sound(1.575f, to_hash("IMP_Punch_Heavy_2"), 1, 0.75f), sound(2.0f, to_hash("IMP_Bodyfall_2")), sound(2.3f, to_hash("IMP_Bodyfall_3"), 0.6f)}},
     .taps = {{{0.3f, {FOE, FOE_HIP, {}}, 0.3f, false}, {0.95f, {STAGE, 0, {0, 0, 1.2f}}, 0.35f, true}, {2.0f, {FOE, FOE_HIP, {}}, 0.6f, true}}},
     .draw = light_on_tentacles},
    // His fist goes into the ground, four tentacles break out around the enemy, hurl him up and smash him down
    {.name = "trap",
     .hero = TRAP_HERO,
     .foe = TRAP_FOE,
     .steps = TRAP_STEPS,
     .contact = 1.48f,
     .tie = 1.9f,
     .release = 2.25f,
     .fix_hero = {0.1f, 0.36f},
     .fix_foe = {0, 0.1f},
     .turn = 60,
     .free_way = 4.3f,
     .height = 4.9f,
     .slam = true,
     .freeze = 0.12f,
     .slow = 0.3f,
     .slow_time = 0.4f,
     .eye = {{4.6f, 1.1f, 1.6f}, {4.9f, 1.0f, 2.4f}},
     .look_at_foe = 0.5f,
     .finish = ending::beaten,
     .sounds = {{sound(0.08f, to_hash("VEN_Exert_6")), sound(0.415f, to_hash("VN_JumpLand_Cement"), 0.9f, 0.9f), sound(0.56f, to_hash("VEN_Wall_Debri_1")),
                 sound(0.6f, to_hash("VN_2TentaSmash_Short")), sound(0.78f, to_hash("VN_BigJumpWhoosh")), sound(1.02f, to_hash("VEN_Exert_Roar_4")),
                 sound(1.3f, to_hash("VN_QuickTentacle_Lash"), 0.9f, 0.8f), sound(1.475f, to_hash("IMP_Punch_Heavy_2"), 1, 0.7f), sound(1.48f, to_hash("VEN_Landing_Debri")),
                 sound(1.6f, to_hash("IMP_Bodyfall_2"), 0.8f, 0.9f)}},
     .taps = {{{0.42f, {STAGE, 0, {-0.48f, 0, 1.23f}}, 0.6f, true}, {0.58f, {STAGE, 0, {0.6f, 0, 3.2f}}, 0.35f, true}, {0.6f, {STAGE, 0, {-0.6f, 0, 2.4f}}, 0.35f, true}}},
     .draw = light_on_tentacles},
    // For strong ones, who survive it: drags him up, roars at him, the back of the claw makes him stagger away
    {.name = "growl",
     .hero = GROWL_HERO,
     .foe = GROWL_FOE,
     .steps = GROWL_STEPS,
     .contact = 1.58f,
     .tie = 2.2f,
     .release = 2.25f,
     .fix_hero = {0, 0.1f},
     .fix_foe = {0.34f, 0.7f},
     .turn = 60,
     .free_way = 4.0f,
     .height = 3.0f,
     .freeze = 0.12f,
     .slow = 0.3f,
     .slow_time = 0.35f,
     .eye = {{3.1f, 1.7f, 1.2f}, {3.8f, 1.3f, 1.8f}},
     .look_at_foe = 0.45f,
     .finish = ending::beaten,
     .whom = HEAVY,
     .sounds = {{sound(0.12f, to_hash("VN_QuickTentacle_Lash")), sound(0.3f, to_hash("IMP_Punch_Heavy_1"), 0.6f, 0.9f), sound(0.8f, to_hash("VEN_Exert_Roar_4")),
                 sound(0.84f, to_hash("VEN_Exert_Roar_6"), 0.9f, 0.95f), sound(1.42f, to_hash("VenomBigSwing3")),
                 sound(1.575f, to_hash("IMP_Punch_Heavy_2"), 1, 0.75f)}},
     .taps = {{{0.3f, {FOE, FOE_HIP, {}}, 0.3f, false}, {0.95f, {STAGE, 0, {0, 0, 1.2f}}, 0.35f, true}}},
     .draw = light_on_tentacles},
    // For tight places, chosen only if nothing else has room: yanks him close and brings both fists down on him
    {.name = "hammer",
     .hero = HAMMER_HERO,
     .foe = HAMMER_FOE,
     .steps = HAMMER_STEPS,
     .contact = 0.76f,
     .tie = 1.1f,
     .release = 1.55f,
     .fix_hero = {0, 0.1f},
     .fix_foe = {0.22f, 0.44f},
     .turn = 60,
     .free_way = 2.6f,
     .height = 2.2f,
     .compact = true,
     .slam = true,
     .freeze = 0.12f,
     .slow = 0.35f,
     .slow_time = 0.3f,
     .eye = {{3.4f, 1.3f, 0.6f}, {3.2f, 1.0f, 1.4f}},
     .look_at_foe = 0.45f,
     .finish = ending::beaten,
     .sounds = {{sound(0.04f, to_hash("VN_QuickTentacle_Lash")), sound(0.2f, to_hash("IMP_Punch_Heavy_1"), 0.5f, 0.9f), sound(0.34f, to_hash("VEN_Exert_6")),
                 sound(0.62f, to_hash("VenomBigSwing1"), 1, 0.9f), sound(0.755f, to_hash("IMP_Punch_Heavy_2"), 1, 0.7f), sound(0.76f, to_hash("VN_JumpLand_Cement"), 0.9f),
                 sound(0.94f, to_hash("IMP_Bodyfall_2"), 0.7f, 0.9f)}},
     .taps = {{{0.2f, {FOE, FOE_HIP, {}}, 0.3f, false}}},
     .draw = light_on_tentacles},
};

// ---------------------------------------------------------------------------------------------
// The tentacles

constexpr int JAW = 7, TONGUE_POINTS = 5;
constexpr int POINTS = 6, ROW = POINTS * 3 + 3;
// Places in mm, radius in 0.1 mm, how far the end is tied to the enemy and the root to Venom, 0-1000

struct arms_t {
    const move_t *move;
    const int16_t *rows;
    int count;
};
constexpr arms_t ARMS[] = {
    {&MOVES[1], SLING_ARMS, SLING_ARM_COUNT},
    {&MOVES[2], ROAR_ARMS, ROAR_ARM_COUNT},
    {&MOVES[3], TRAP_ARMS, TRAP_ARM_COUNT},
    {&MOVES[4], GROWL_ARMS, GROWL_ARM_COUNT},
    {&MOVES[5], HAMMER_ARMS, HAMMER_ARM_COUNT},
};

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

vec point_of(const int16_t *row, int i)
{
    return {static_cast<float>(row[i * 3]) * 0.001f, static_cast<float>(row[i * 3 + 1]) * 0.001f, static_cast<float>(row[i * 3 + 2]) * 0.001f};
}

vec hip_in_table(const table &t, int steps, float time)
{
    const float f = std::clamp(time * 50, 0.0f, static_cast<float>(steps - 1));
    const int i = std::min(static_cast<int>(f), steps - 2);
    const float *p = t.way + i * 3;
    return city_pose::mix(vec{p[0], p[1], p[2]}, vec{p[3], p[4], p[5]}, f - static_cast<float>(i));
}

// The tubes on the screen: drawn from here is only the light on them, along the curve the game has made of the six points
struct shown_t {
    uint32_t tube = 0;
    float radius = 0;
    DWORD when = 0;
};
std::array<shown_t, 4> g_shown;
float g_light = 1;

using set_float_t = void(__fastcall *)(uint32_t, uint32_t, float);
uint32_t g_original_place = 0;

void __fastcall place_tube(uint32_t tentacles, uint32_t, int index, uint32_t info)
{
    reinterpret_cast<void(__fastcall *)(uint32_t, uint32_t, int, uint32_t)>(g_original_place)(tentacles, 0, index, info);
    const now_t now = playing();
    if (now.move == nullptr || mem<uint32_t>(tentacles + 4) != now.hero || now.move < std::begin(MOVES) || now.move >= std::end(MOVES)) {
        return;
    }
    const auto tube = mem<uint32_t>(mem<uint32_t>(tentacles + 0x24) + static_cast<uint32_t>(index) * 4);
    const auto points = mem<uint32_t>(tube + 0x84);
    const auto *m = mem<const float *>(tube + 0x14);
    const auto count = static_cast<int>((mem<uint32_t>(tube + 0x88) - points) / 12);
    if (points == 0 || m == nullptr || count < (index == 0 ? TONGUE_POINTS : POINTS)) {
        return;
    }
    const auto put = [&](int i, const vec &at) {
        const vec d = at - vec{m[12], m[13], m[14]};
        auto *p = reinterpret_cast<float *>(points + static_cast<uint32_t>(i) * 12);
        p[0] = d.x * m[0] + d.y * m[1] + d.z * m[2];
        p[1] = d.x * m[4] + d.y * m[5] + d.z * m[6];
        p[2] = d.x * m[8] + d.y * m[9] + d.z * m[10];
        mem<uint8_t>(tube + 0xBD) = 1;
        mem<uint8_t>(tube + 0xBE) = 1;
    };
    if (index == 0) {
        // The tongue: its bones are not in the table and would stay behind at the hip. It hangs out of the jaw and swings
        for (int i = 0; i < TONGUE_POINTS; ++i) {
            const float k = static_cast<float>(i) / (TONGUE_POINTS - 1);
            const float sway = 0.09f * k * std::sin(now.time * 13 - k * 2.6f);
            put(i, place({HERO, JAW, {sway, 0.015f + 0.40f * k, 0.124f + 0.44f * k - 0.05f * k * k}}) - vec{0, 0.22f * k * k, 0});
        }
        return;
    }
    float radius = 0;
    for (const auto &arms : ARMS) {
        const int arm = index - 1;
        if (arms.move != now.move || arm < 0 || arm >= arms.count) {
            continue;
        }
        const float f = std::clamp(now.time * 50, 0.0f, static_cast<float>(arms.move->steps - 1));
        const int step = std::min(static_cast<int>(f), arms.move->steps - 2);
        const float part = f - static_cast<float>(step);
        const int16_t *a = arms.rows + (step * arms.count + arm) * ROW, *b = a + arms.count * ROW;
        const auto between = [&](int k) { return static_cast<float>(a[k]) * (1 - part) + static_cast<float>(b[k]) * part; };
        radius = between(ROW - 3) * 0.0001f;
        const float tied = between(ROW - 2) * 0.001f, rooted = between(ROW - 1) * 0.001f;
        const auto off = [&](who_t who, const table &t) {
            return place({who, 0, {}}) - place({STAGE, 0, hip_in_table(t, arms.move->steps, now.time)});
        };
        const vec root = off(HERO, arms.move->hero) * rooted, end = off(FOE, arms.move->foe) * tied;
        constexpr float TO_ROOT[POINTS]{1, 1, 0.65f, 0.3f, 0, 0};
        for (int i = 0; i < POINTS; ++i) {
            const vec at = place({STAGE, 0, city_pose::mix(point_of(a, i), point_of(b, i), part)}) + root * TO_ROOT[i] + end * (1 - TO_ROOT[i]);
            put(i, at);
        }
    }
    reinterpret_cast<set_float_t>(mem<uint32_t>(mem<uint32_t>(tube) + 0x210))(tube, 0, radius * 2);
    if (index <= static_cast<int>(g_shown.size())) {
        g_shown[static_cast<size_t>(index) - 1] = {tube, radius, GetTickCount()};
    }
}

// A rim of light in the colour of the tentacles, brighter at night: without it they are black in front of a dark street.
// Only the side towards the sky gets it, a weak one stays on the other side.
void light_on_tentacles(painter &to, const move_t &, float)
{
    constexpr uint32_t CURVE = 0xA4, COLOR = 0x128;  // of a polytube: the points of its curve, its colour
    const float night = std::clamp(daytime::now().night + 0.4f * daytime::now().rain, 0.0f, 1.0f);
    const float strength = g_light * (0.55f + 0.15f * night);
    if (strength <= 0) {
        return;
    }
    for (const auto &s : g_shown) {
        if (s.tube == 0 || s.radius < 0.01f || GetTickCount() - s.when > 100) {
            continue;
        }
        const auto *points = mem<const float *>(s.tube + CURVE), *end = mem<const float *>(s.tube + CURVE + 4);
        const auto *m = mem<const float *>(s.tube + 0x14);
        const auto count = points != nullptr && end > points ? static_cast<size_t>(end - points) / 3 : 0;
        if (m == nullptr || count < 3 || count > 256) {
            continue;
        }
        const uint32_t own = mem<uint32_t>(s.tube + COLOR);
        uint32_t color = 0;
        for (const int shift : {16, 8, 0}) {
            const float v = std::min(static_cast<float>(own >> shift & 0xFF) * (shift == 0 ? 2.3f : 1.5f), 255.0f);
            color |= static_cast<uint32_t>(v + (255 - v) * 0.05f) << shift;
        }
        const auto at = [&](size_t i) {
            const float *p = points + i * 3;
            return vec{p[0] * m[0] + p[1] * m[4] + p[2] * m[8] + m[12], p[0] * m[1] + p[1] * m[5] + p[2] * m[9] + m[13],
                       p[0] * m[2] + p[1] * m[6] + p[2] * m[10] + m[14]};
        };
        const vec sky = unit(vec{0.25f, 1, 0.2f});
        struct ring_t {
            vec near_edge[2], far_edge[2];
            float light[2];
        } before{};
        for (size_t i = 0; i < count; ++i) {
            const vec c = at(i), run = unit(at(std::min(i + 1, count - 1)) - at(i > 0 ? i - 1 : 0));
            const vec eye = unit(to.eye() - c), side = unit(cross(run, eye)), front = unit(cross(side, run));
            const float along = static_cast<float>(i) / static_cast<float>(count - 1);
            const float ends = std::clamp(std::min(along, 1 - along) * 12, 0.0f, 1.0f);
            ring_t ring;
            for (int k = 0; k < 2; ++k) {
                const vec out = side * (k == 0 ? 1.0f : -1.0f);
                const auto on = [&](float a) { return c + (out * std::sin(a) + front * std::cos(a)) * (s.radius * 1.04f) + eye * 0.006f; };
                ring.near_edge[k] = on(1.35f);
                ring.far_edge[k] = on(1.35f - 0.7f * ends);
                ring.light[k] = strength * std::clamp(0.3f + 0.9f * dot(out, sky), 0.06f, 1.0f);
            }
            for (int k = 0; i > 0 && k < 2; ++k) {
                const auto argb = static_cast<uint32_t>(255 * std::min(ring.light[k], 1.0f)) << 24 | color;
                to.triangle(before.near_edge[k], before.far_edge[k], ring.far_edge[k], argb);
                to.triangle(before.near_edge[k], ring.far_edge[k], ring.near_edge[k], argb);
            }
            before = ring;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Payment with half of the hunger bar, the same way as Spider-Man with the focus bar and with the same button and key ([Focus]
// FinishButton, FinishKey). Off: [Finisher] Hunger=0. The nearest fighter who is after him, whoever stands in front first.
// A normal enemy is beaten, one with [Focus] StrongHealth or more loses a share of it, 25 at most. It is paid when the blow
// lands, one that comes to nothing is free.

constexpr float COST = 0.5f;
constexpr uint32_t VENOM_COMBAT = 0x0087BD00;

struct {
    bool enabled = false;
    bool test = false;
    bool log = false;
    std::string button;
    int key = 0;
    float strong = 150;
    float share = 0.1f;
} g_cfg;

bool g_down = false, g_runs = false;

template <typename T>
T &at(void *object, uint32_t offset)
{
    return *reinterpret_cast<T *>(static_cast<char *>(object) + offset);
}

template <typename Result, typename... Args>
Result call_this(uint32_t address, void *object, Args... args)
{
    return reinterpret_cast<Result(__fastcall *)(void *, void *, Args...)>(address)(object, nullptr, args...);
}

template <typename Result, typename... Args>
Result call_virtual(void *object, uint32_t slot, Args... args)
{
    return call_this<Result>(at<uint32_t>(at<void *>(object, 0), slot), object, args...);
}

void log_line(const char *text, float number)
{
    if (!g_cfg.log) {
        return;
    }
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Finisher] hunger: %s %.2f\n", GetTickCount(), text, static_cast<double>(number));
        std::fclose(file);
    }
}

void *combat_of(void *actor)
{
    static constexpr uint32_t NAME = to_hash("combat_inode");
    void *core = actor != nullptr ? call_virtual<void *>(actor, 0x48) : nullptr;
    return core != nullptr ? call_this<void *>(0x006A3390, core, NAME, 0) : nullptr;
}

float level()
{
#ifdef HUNGER_BAR
    if (!g_cfg.test) {
        return venom_hunger_level();
    }
#endif
    return g_cfg.test ? 1.0f : 0.0f;
}

void pay()
{
#ifdef HUNGER_BAR
    if (!g_cfg.test && !venom_hunger_spend(COST)) {
        venom_hunger_spend(venom_hunger_level());  // it ran on while the move played: he takes what is left
    }
#endif
    log_line("paid, left", level());
}

struct found_t {
    void *actor = nullptr;
    float health = 0;  // full
};

found_t look_around(void *hero)
{
    constexpr float REACH = 9;
    found_t found;
    const auto list = *reinterpret_cast<uint32_t **>(0x0095A660);  // damage_interface::all_damage_interfaces
    auto **begin = list != nullptr ? reinterpret_cast<void **>(list[1]) : nullptr;
    auto **end = list != nullptr ? reinterpret_cast<void **>(list[2]) : nullptr;
    if (begin == nullptr || end < begin || end - begin > 4096) {
        return found;
    }
    const auto *m = at<const float *>(hero, 0x14);
    float best = 1000;
    for (auto **p = begin; p != end; ++p) {
        void *owner = *p != nullptr ? at<void *>(*p, 4) : nullptr;
        const auto *o = owner != nullptr && owner != hero && at<float>(*p, 0x1FC) > 0 ? at<const float *>(owner, 0x14) : nullptr;
        if (o == nullptr) {
            continue;
        }
        const float x = o[12] - m[12], z = o[14] - m[14], flat = std::hypot(x, z);
        const float score = flat - 2.5f * (flat > 0.1f ? (x * m[8] + z * m[10]) / flat : 1);
        if (flat > REACH || std::abs(o[13] - m[13]) > 3 || score >= best) {
            continue;
        }
        void *combat = combat_of(owner);
        void *targets = combat != nullptr ? at<void *>(combat, 0x2C) : nullptr;
        if (targets != nullptr && at<uint32_t>(targets, 0x34) == at<uint32_t>(hero, 0x1C)) {
            best = score;
            found = {owner, at<float>(*p, 0x204)};
        }
    }
    return found;
}

bool pressed()
{
    bool down = !g_cfg.button.empty() && gamepad_button_down(g_cfg.button.c_str());
    if (g_cfg.key != 0 && (GetAsyncKeyState(g_cfg.key) & 0x8000) != 0) {
        DWORD process = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &process);
        down = down || process == GetCurrentProcessId();
    }
    const bool edge = down && !g_down;
    g_down = down;
    return edge;
}

void hunger_config()
{
    g_cfg.enabled = modern_ini::get_int("Finisher", "Hunger", 1) != 0;
    g_cfg.test = modern_ini::get_int("Finisher", "TestHunger", 0) != 0;
    g_cfg.log = modern_ini::get_int("Finisher", "Log", 0) != 0;
    g_cfg.button = modern_ini::get_string("Focus", "FinishButton", "dpad_up");
    std::transform(g_cfg.button.begin(), g_cfg.button.end(), g_cfg.button.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (g_cfg.button == "none" || g_cfg.button == "0") {
        g_cfg.button.clear();
    }
    const float light = modern_ini::get_float("Finisher", "TentacleLight", 1);  // 0 = none
    g_light = std::isfinite(light) ? std::clamp(light, 0.0f, 1.5f) : 1;
    const auto key = modern_ini::get_string("Focus", "FinishKey", "2");
    g_cfg.key = key.size() == 1 ? std::toupper(static_cast<unsigned char>(key[0])) : static_cast<int>(std::strtol(key.c_str(), nullptr, 0)) & 0xFF;
    const auto read = [](const char *name, float fallback) {
        const float value = modern_ini::get_float("Focus", name, fallback);
        return std::isfinite(value) ? value : fallback;
    };
    g_cfg.strong = read("StrongHealth", 150);
    g_cfg.share = std::clamp(read("FinishShare", 0.1f), 0.0f, 1.0f);
}

void venom_step(float)
{
    if (!g_cfg.enabled) {
        return;
    }
    if (g_runs) {
        const auto how = finisher::poll(finisher::payer::hunger);
        g_runs = how == finisher::outcome::going_on || how == finisher::outcome::landed;
    }
    void *world = *reinterpret_cast<void **>(0x0095C770);
    void *hero = world != nullptr ? at<void *>(world, 0x230) : nullptr;
    void *combat = combat_of(hero);
    const bool edge = pressed();
    if (!edge || g_runs || combat == nullptr || at<uint32_t>(combat, 0) != VENOM_COMBAT || carnage::is_active() || finisher::is_running()) {
        return;
    }
    if (level() < COST) {
        log_line("not enough", level());
        return;
    }
    const auto foe = look_around(hero);
    if (foe.actor == nullptr) {
        log_line("nobody near enough", 0);
        return;
    }
    const float damage = foe.health >= g_cfg.strong ? std::min(foe.health * g_cfg.share, 25.0f) : std::min(foe.health * 3, 900.0f);
    g_runs = finisher::can_start(foe.actor, damage) && finisher::start(foe.actor, damage, pay, finisher::payer::hunger);
    log_line(g_runs ? "begins, damage" : "none fits, damage", damage);
}

void venom_patch()
{
    hunger_config();
    // Carnage hangs his tendrils on the same call: whoever is there already is called first. Anything else than the function
    // of the game or one of ours is left alone.
    constexpr uint32_t CALL = 0x004F8BB9, PLACE = 0x004E02A0;
    if (mem<uint8_t>(CALL) != 0xE8) {
        return;
    }
    const uint32_t target = CALL + 5 + mem<uint32_t>(CALL + 1);
    constexpr DWORD FLAGS = GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT;
    HMODULE own = nullptr, theirs = nullptr;
    const bool ours = GetModuleHandleExA(FLAGS, reinterpret_cast<LPCSTR>(&place_tube), &own) != 0 &&
                      GetModuleHandleExA(FLAGS, reinterpret_cast<LPCSTR>(target), &theirs) != 0 && own == theirs;
    if (target == PLACE || ours) {
        g_original_place = target;
        REDIRECT(CALL, place_tube);
    }
}

}  // namespace

const set_t VENOM_SET{MOVES, static_cast<int>(std::size(MOVES)), venom_patch, [] { return motion_data::load("venom", PARTS); }, venom_step};

}  // namespace finisher
