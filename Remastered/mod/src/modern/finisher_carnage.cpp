// The finishing attacks of Carnage, see finisher_moves.h. No blood, nothing goes into a body: blows, throws and tendrils.
// The poses and the courses of the tendrils are made by work/fin-carnage/tools (moves.js, bake.js)

#include "finisher_moves.h"

#include "carnage_moves.h"
#include "controller.h"
#include "controller_ini.h"
#include "finisher.h"
#include "ini_store.h"
#include "utility.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>
#include <type_traits>

// Until carnage_moves.h has the function this one is found, and the button does nothing
struct no_such_function {};
[[maybe_unused]] static no_such_function carnage_rampage_spend(...) { return {}; }

namespace finisher {
namespace {

// The course of a tendril: 8 places per step in millimetres on the stage (6 of the course, the bone at its root, the bone at
// its tip) and its radius. root -1: it comes out of the ground
struct tendril_t {
    const int16_t *line;
    int root, tip;
};

#include "finisher_carnage.inc"

enum bone { HAND_L = 11, HAND_R = 33, FOOT_L = 54, FOOT_R = 58 };

constexpr point_t LEFT{HERO, HAND_L, {}}, RIGHT{HERO, HAND_R, {}};
constexpr point_t LYING{FOE, FOE_HIP, {}};
// Where the whip throws him on the ground, right (1) and left (-1)
constexpr point_t slammed(float side) { return {STAGE, 0, {side * 2.1f, 0.1f, 3.5f}}; }

// The sounds CAR_... stand in the bank of the mission against him, carnage_sounds.cpp loads it while he is played
constexpr move_t MOVES[] = {
    // For a narrow place: three blows where he stands, then both fists beat him down
    {.name = "claws",
     .hero = CLAWS_HERO,
     .foe = CLAWS_FOE,
     .steps = CLAWS_STEPS,
     .contact = 0.86f,
     .tie = 1.4f,
     .release = 1.25f,
     .fix_hero = {0.03f, 0.19f},
     .fix_foe = {0, 0.2f},
     .free_way = 2.6f,
     .height = 2.2f,
     .compact = true,
     .freeze = 0.1f,
     .slow = 0.25f,
     .eye = {{3.6f, 0.9f, 0.6f}, {3.4f, 1.0f, 1.4f}},
     .finish = ending::beaten,
     .sounds = {{{0.03f, to_hash("CAR_Exert_Long_3"), 1, 1.1f},
                 {0.21f, to_hash("CAR_Swipe_1"), 1, 1.1f},
                 {0.35f, to_hash("CAR_Swipe_2"), 1, 1.2f},
                 {0.48f, to_hash("CAR_Swipe_1"), 1, 1.25f},
                 {0.72f, to_hash("CAR_Exert_Attack_1"), 1, 1.1f},
                 {0.8f, to_hash("CAR_Swipe_2"), 0.8f, 0.9f},
                 {0.859f, to_hash("IMP_Punch_Heavy_1"), 1, 0.9f},
                 {0.94f, to_hash("IMP_Bodyfall_2"), 0.9f, 1}}},
     .taps = {{{0.24f, LEFT, 0.35f, false}, {0.38f, RIGHT, 0.4f, false}, {0.51f, LEFT, 0.45f, false}, {0.93f, LYING, 0.6f, true}}}},
    // Dash, four blows from both sides, both hands rip him off his feet, a spinning kick meets him in the air
    {.name = "frenzy",
     .hero = FRENZY_HERO,
     .foe = FRENZY_FOE,
     .steps = FRENZY_STEPS,
     .contact = 1.12f,
     .tie = 2.1f,
     .release = 1.75f,
     .fix_hero = {0.03f, 0.19f},
     .fix_foe = {0, 0.01f},
     .turn = 30,
     .squeeze = 0.4f,
     .free_way = 8.2f,
     .height = 3,
     .freeze = 0.1f,
     .slow = 0.25f,
     .eye = {{3.9f, 1.1f, 0.2f}, {4.2f, 1.1f, 3.2f}},
     .finish = ending::beaten,
     .sounds = {{{0.03f, to_hash("CAR_Exert_Long_3"), 1, 1.1f},
                 {0.21f, to_hash("CAR_Swipe_1"), 1, 1.1f},
                 {0.35f, to_hash("CAR_Swipe_2"), 1, 1.2f},
                 {0.48f, to_hash("CAR_Swipe_1"), 1, 1.25f},
                 {0.6f, to_hash("CAR_Swipe_2"), 1, 1.3f},
                 {0.7f, to_hash("CAR_Exert_Short_1"), 1, 1.05f},
                 {1.06f, to_hash("CAR_Swipe_1"), 1, 0.85f},
                 {1.119f, to_hash("IMP_Punch_Heavy_1"), 1, 0.9f},
                 {1.76f, to_hash("IMP_Bodyfall_2"), 0.9f, 1}}},
     .taps = {{{0.24f, LEFT, 0.35f, false},
               {0.38f, RIGHT, 0.4f, false},
               {0.51f, LEFT, 0.45f, false},
               {0.63f, RIGHT, 0.5f, false},
               {0.77f, FOE_BREAST, 0.65f, false},
               {1.8f, LYING, 0.4f, true}}}},
    // The same for those who stand it: after four blows both hands drive him back, he stays on his feet
    {.name = "barrage",
     .hero = BARRAGE_HERO,
     .foe = BARRAGE_FOE,
     .steps = BARRAGE_STEPS,
     .contact = 0.77f,
     .tie = 1.7f,
     .release = 1.4f,
     .fix_hero = {0.03f, 0.19f},
     .fix_foe = {0, 0.01f},
     .turn = 30,
     .squeeze = 0.5f,
     .free_way = 5.4f,
     .freeze = 0.1f,
     .slow = 0.25f,
     .eye = {{3.9f, 1.1f, 0.2f}, {4.0f, 1.1f, 2.4f}},
     .finish = ending::beaten,
     .whom = HEAVY,
     .sounds = {{{0.03f, to_hash("CAR_Exert_Long_3"), 1, 1.1f},
                 {0.21f, to_hash("CAR_Swipe_1"), 1, 1.1f},
                 {0.35f, to_hash("CAR_Swipe_2"), 1, 1.2f},
                 {0.48f, to_hash("CAR_Swipe_1"), 1, 1.25f},
                 {0.6f, to_hash("CAR_Swipe_2"), 1, 1.3f},
                 {0.68f, to_hash("CAR_Exert_Attack_1"), 1, 1},
                 {0.769f, to_hash("IMP_Punch_Heavy_1"), 1, 0.9f}}},
     .taps = {{{0.24f, LEFT, 0.35f, false}, {0.38f, RIGHT, 0.4f, false}, {0.51f, LEFT, 0.45f, false}, {0.63f, RIGHT, 0.5f, false}}}},
    // A tendril takes his ankle, tears him off his feet and beats him on the ground, right and left, twice
    {.name = "whip",
     .hero = WHIP_HERO,
     .foe = WHIP_FOE,
     .steps = WHIP_STEPS,
     .contact = 1.78f,
     .tie = 2.2f,
     .release = 2.15f,
     .fix_hero = {0, 0.01f},
     .fix_foe = {0.3f, 0.6f},
     .turn = 60,
     .free_way = 4.4f,
     .height = 4.6f,
     .width = 2.9f,
     .slam = true,
     .freeze = 0.1f,
     .slow = 0.3f,
     .eye = {{4.6f, 1.1f, -0.4f}, {4.8f, 1.5f, -1.2f}},
     .finish = ending::beaten,
     .sounds = {{{0.1f, to_hash("CAR_TentLong_2"), 1, 1},
                 {0.24f, to_hash("CAR_Exert_Attack_1"), 1, 1},
                 {0.62f, to_hash("CAR_TentMed_2"), 1, 0.75f},
                 {0.8f, to_hash("IMP_Bodyfall_2"), 1, 0.9f},
                 {1.14f, to_hash("IMP_Bodyfall_3"), 1, 0.9f},
                 {1.22f, to_hash("CAR_TentShort_3"), 1, 1.15f},
                 {1.46f, to_hash("IMP_Bodyfall_2"), 1, 0.85f},
                 {1.5f, to_hash("CAR_TentMed_3"), 1, 1},
                 {1.58f, to_hash("CAR_Exert_Attack_2"), 1, 1},
                 {1.779f, to_hash("IMP_Punch_Heavy_2"), 1, 0.8f}}},
     .taps = {{{0.29f, {FOE, FOE_FOOT_L, {}}, 0.35f, true}, {0.81f, slammed(1), 0.7f, true}, {1.15f, slammed(-1), 0.75f, true}, {1.47f, slammed(1), 0.8f, true}}}},
    // A leap at him, down with him, two blows, then both feet push off his chest: back flip, he slides away
    {.name = "pounce",
     .hero = POUNCE_HERO,
     .foe = POUNCE_FOE,
     .steps = POUNCE_STEPS,
     .contact = 1.02f,
     .tie = 1.7f,
     .release = 1.85f,
     .fix_hero = {0.1f, 0.38f},
     .fix_foe = {0, 0.01f},
     .turn = 40,
     .free_way = 5.8f,
     .height = 3.4f,
     .slam = true,
     .freeze = 0.09f,
     .slow = 0.28f,
     .eye = {{3.3f, 0.8f, 0.7f}, {3.7f, 1.0f, 2.2f}},
     .finish = ending::beaten,
     .sounds = {{{0.03f, to_hash("CAR_Jump_Launch_1"), 1, 1},
                 {0.14f, to_hash("CAR_Exert_Attack_2"), 1, 1},
                 {0.6f, to_hash("IMP_Bodyfall_2"), 1, 0.85f},
                 {0.69f, to_hash("CAR_Swipe_1"), 1, 1.2f},
                 {0.82f, to_hash("CAR_Swipe_2"), 1, 1.2f},
                 {0.9f, to_hash("CAR_Exert_Attack_1"), 1, 1.1f},
                 {1.019f, to_hash("IMP_Punch_Heavy_2"), 1, 0.9f},
                 {1.51f, to_hash("CAR_Jump_land_1"), 1, 1}}},
     .taps = {{{0.42f, FOE_BREAST, 0.4f, false},
               {0.61f, {STAGE, 0, {0, 0.1f, 3.35f}}, 0.8f, true},
               {0.72f, LEFT, 0.4f, false},
               {0.85f, RIGHT, 0.5f, false},
               {1.54f, {HERO, HAND_R, {}}, 0.3f, true}}}},
    // Four tendrils out of the ground lift him, shake him and hurl him away
    {.name = "spear",
     .hero = SPEAR_HERO,
     .foe = SPEAR_FOE,
     .steps = SPEAR_STEPS,
     .contact = 1.52f,
     .tie = 2.0f,
     .release = 1.9f,
     .fix_hero = {0, 0.01f},
     .fix_foe = {1.12f, 1.45f},
     .turn = 30,
     .squeeze = 0.5f,
     .free_way = 7.4f,
     .height = 4.4f,
     .slam = true,
     .freeze = 0.09f,
     .slow = 0.35f,
     .eye = {{4.4f, 0.7f, 0.2f}, {4.8f, 1.2f, 2.6f}},
     .finish = ending::beaten,
     .sounds = {{{0.05f, to_hash("CAR_Exert_Short_2"), 1, 1},
                 {0.15f, to_hash("CAR_Jump_land_1"), 0.9f, 1},
                 {0.18f, to_hash("CAR_TentLong_1"), 1, 1},
                 {0.25f, to_hash("CAR_TentLong_2"), 1, 0.9f},
                 {0.42f, to_hash("CAR_Exert_Long_3"), 1, 1.1f},
                 {0.48f, to_hash("CAR_TentShort_1"), 0.8f, 1},
                 {0.74f, to_hash("CAR_TentShort_2"), 0.8f, 1},
                 {0.98f, to_hash("CAR_TentMed_3"), 1, 1},
                 {1.02f, to_hash("CAR_Exert_Attack_1"), 1, 1},
                 {1.519f, to_hash("IMP_Bodyfall_3"), 1, 0.85f}}},
     .taps = {{{0.34f, {FOE, FOE_FOOT_L, {}}, 0.7f, true}, {0.37f, {FOE, FOE_FOOT_R, {}}, 0.6f, true}, {1.1f, FOE_BREAST, 0.4f, false}}}},
};

// ---------------------------------------------------------------------------------------------
// He pays with his rampage bar, the same button and key as for the focus bar ([Focus] in usm_modern.ini). It is only touched
// when the blow lands. Half a bar ([Finisher] RampageShare) is one attack, the whole bar stays the rampage: two enemies, or
// twelve seconds against all of them. During the rampage an attack takes the same share of what is left of the time.

constexpr bool CAN_BE_PAID = std::is_same_v<decltype(carnage_rampage_spend(0.5f)), bool>;
constexpr float CLOSE_BY = 4.5f;  // metres, finisher.cpp decides exactly

struct {
    float share = 0.5f, strong = 150, strong_part = 0.1f;
    std::string button;
    int key = 0;
    bool log = false;
    float thick = 1.3f;
} g_cfg;

bool g_pressed = false;

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Finisher] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

uint32_t hero()
{
    const auto world = mem<uint32_t>(0x0095C770);
    return world != 0 ? mem<uint32_t>(world + 0x230) : 0;
}

bool pressed()
{
    if (!g_cfg.button.empty() && g_cfg.button != "none" && gamepad_button_down(g_cfg.button.c_str())) {
        return true;
    }
    if (g_cfg.key == 0 || (GetAsyncKeyState(g_cfg.key) & 0x8000) == 0) {
        return false;
    }
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}

template <typename T>
bool spend(T part)
{
    if constexpr (std::is_same_v<decltype(carnage_rampage_spend(part)), bool>) {
        return carnage_rampage_spend(part);
    }
    return false;
}

void pay()
{
    // It may have run down a little since the start
    const float part = std::min(g_cfg.share, carnage_rampage_level());
    const bool paid = spend(part);
    if (g_cfg.log) {
        log_line("rampage bar pays %.2f: %s, left %.2f", static_cast<double>(part), paid ? "yes" : "no", static_cast<double>(carnage_rampage_level()));
    }
}

// Normal enemies are beaten, strong ones lose a tenth, 25 at most: as with the focus bar
float damage_for(uint32_t damage)
{
    const float full = mem<float>(damage + 0x204);
    return full >= g_cfg.strong ? std::min(full * g_cfg.strong_part, 25.0f) : std::min(full * 3, 900.0f);
}

void try_to_start(uint32_t self)
{
    if (is_running() || carnage_rampage_level() + 0.001f < g_cfg.share) {
        return;
    }
    const auto list = mem<uint32_t>(0x0095A660);
    const auto *here = mem<const float *>(self + 0x14);
    if (list == 0 || here == nullptr) {
        return;
    }
    // The nearest one, those he looks at first
    uint32_t best = 0, best_damage = 0;
    float least = 1e9f;
    for (auto p = mem<uint32_t>(list + 4); p != 0 && p < mem<uint32_t>(list + 8); p += 4) {
        const auto damage = mem<uint32_t>(p);
        const auto actor = damage != 0 ? mem<uint32_t>(damage + 4) : 0;
        const auto *there = actor != 0 && actor != self ? mem<const float *>(actor + 0x14) : nullptr;
        if (there == nullptr || !(mem<float>(damage + 0x1FC) > 0)) {
            continue;
        }
        const float x = there[12] - here[12], z = there[14] - here[14], away = std::sqrt(x * x + z * z);
        const float ahead = away > 0.01f ? (x * here[8] + z * here[10]) / away : 1;
        const float worth = away * (1.5f - 0.5f * ahead);
        if (away < CLOSE_BY && worth < least && can_start(reinterpret_cast<void *>(actor), damage_for(damage))) {
            least = worth, best = actor, best_damage = damage;
        }
    }
    if (best != 0) {
        start(reinterpret_cast<void *>(best), damage_for(best_damage), &pay, payer::rampage);
    }
}

// ---------------------------------------------------------------------------------------------
// The tendrils are those of the game, real figures with light and ink. Normally a tendril lies along its bones. While one of
// these attacks runs it lies along the course of the table, and those that are not needed rest in his chest, where they
// always are. (Their bones are not in the tables of the poses and would hang in the air next to him.)

struct lines_t {
    const char *move;
    const tendril_t *lines;
    int count, steps;
};
constexpr lines_t LINES[]{{"whip", WHIP_TENDRILS, static_cast<int>(std::size(WHIP_TENDRILS)), WHIP_STEPS},
                          {"spear", SPEAR_TENDRILS, static_cast<int>(std::size(SPEAR_TENDRILS)), SPEAR_STEPS}};
constexpr int COURSE = 6;

// The figures never stand exactly as in the table: the ends go with the real bones, what is in between follows.
// Returns the radius, 0 = it is not out
float course_of(const tendril_t &t, int steps, float time, vec (&course)[COURSE])
{
    constexpr int VALUES = 8 * 3 + 1;
    const float step = std::clamp(time * 50, 0.0f, static_cast<float>(steps) - 1.001f);
    const int first = static_cast<int>(step);
    const float part = step - static_cast<float>(first);
    const int16_t *a = t.line + first * VALUES, *b = a + VALUES;
    if (a[VALUES - 1] == 0 || b[VALUES - 1] == 0) {
        return 0;
    }
    const auto value = [&](int i) { return (static_cast<float>(a[i]) * (1 - part) + static_cast<float>(b[i]) * part) * 0.001f; };
    const auto at_table = [&](int i) { return place({STAGE, 0, {value(i * 3), value(i * 3 + 1), value(i * 3 + 2)}}); };
    const vec tip = place({FOE, t.tip, {}}) - at_table(7);
    const vec root = t.root < 0 ? tip : place({HERO, t.root, {}}) - at_table(6);
    for (int i = 0; i < COURSE; ++i) {
        course[i] = at_table(i) + city_pose::mix(root, tip, std::min(static_cast<float>(i) / 3, 1.0f));
    }
    return value(VALUES - 1);
}

// Smooth curve through the course, 0-1
vec along(const vec (&course)[COURSE], float t)
{
    const float way = std::clamp(t, 0.0f, 1.0f) * (COURSE - 1);
    const int k = std::min(static_cast<int>(way), COURSE - 2);
    const float u = way - static_cast<float>(k), uu = u * u, uuu = uu * u;
    const vec &p = course[std::max(k - 1, 0)], &q = course[k], &r = course[k + 1], &s = course[std::min(k + 2, COURSE - 1)];
    return p * (-0.5f * uuu + uu - 0.5f * u) + q * (1.5f * uuu - 2.5f * uu + 1) + r * (-1.5f * uuu + 2 * uu + 0.5f * u) + s * (0.5f * uuu - 0.5f * uu);
}

using place_t = void(__fastcall *)(uint32_t, void *, int, uint32_t);
using width_t = void(__fastcall *)(uint32_t, void *, float);
place_t g_place = nullptr;

void __fastcall place_tube(uint32_t tendrils, void *edx, int index, uint32_t info)
{
    g_place(tendrils, edx, index, info);
    const auto now = playing();
    if (now.move < std::begin(MOVES) || now.move >= std::end(MOVES) || mem<uint32_t>(tendrils + 4) != now.hero) {
        return;
    }
    const auto tube = mem<uint32_t>(mem<uint32_t>(tendrils + 0x24) + static_cast<uint32_t>(index) * 4);
    const auto *m = tube != 0 ? mem<const float *>(tube + 0x14) : nullptr;
    const auto first = tube != 0 ? mem<uint32_t>(tube + 0x84) : 0;
    const int count = first != 0 ? static_cast<int>((mem<uint32_t>(tube + 0x88) - first) / 12) : 0;
    if (m == nullptr || count < 2 || count > 64) {
        return;
    }
    vec course[COURSE];
    float radius = 0;
    for (const auto &l : LINES) {
        if (std::strcmp(l.move, now.move->name) == 0 && index < l.count) {
            radius = course_of(l.lines[index], l.steps, now.time, course);
        }
    }
    const vec chest = place({HERO, 2, {}});
    for (int i = 0; i < count; ++i) {
        const float part = static_cast<float>(i) / static_cast<float>(count - 1);
        const vec at = radius > 0 ? along(course, part) : chest + vec{0, part * 0.04f, 0};
        const vec d = at - vec{m[12], m[13], m[14]};
        auto *p = reinterpret_cast<float *>(first + static_cast<uint32_t>(i) * 12);
        p[0] = d.x * m[0] + d.y * m[1] + d.z * m[2];
        p[1] = d.x * m[4] + d.y * m[5] + d.z * m[6];
        p[2] = d.x * m[8] + d.y * m[9] + d.z * m[10];
    }
    mem<uint8_t>(tube + 0xBD) = mem<uint8_t>(tube + 0xBE) = 1;
    // Its width is a factor of the radius it was made with
    const float own = mem<float>(tube + 0xF0);
    mem<width_t>(mem<uint32_t>(tube) + 0x210)(tube, nullptr, own > 0.01f ? radius * g_cfg.thick / own : 0);
}

void patch()
{
    g_cfg.thick = modern_ini::get_float("Finisher", "TestThick", 1.3f);
    // The call that lays a tendril along its bones. finisher_venom.cpp may be in front, its step is continued then
    constexpr uint32_t CALL = 0x004F8BB9;
    if (mem<uint32_t>(CALL - 4) == 0xCF8B5650 && mem<uint8_t>(CALL) == 0xE8 && (mem<uint32_t>(CALL + 5) & 0xFFFFFF) == 0x24578B) {
        const uint32_t target = CALL + 5 + mem<uint32_t>(CALL + 1);
        MEMORY_BASIC_INFORMATION own{}, theirs{};
        VirtualQuery(reinterpret_cast<const void *>(&place_tube), &own, sizeof(own));
        VirtualQuery(reinterpret_cast<const void *>(target), &theirs, sizeof(theirs));
        if (target == 0x004E02A0 || theirs.AllocationBase == own.AllocationBase) {
            g_place = reinterpret_cast<place_t>(target);
            REDIRECT(CALL, place_tube);
        }
    }
    g_cfg.share = std::clamp(modern_ini::get_float("Finisher", "RampageShare", 0.5f), 0.0f, 1.0f);
    g_cfg.button = modern_ini::get_string("Focus", "FinishButton", "dpad_up");
    const auto key = modern_ini::get_string("Focus", "FinishKey", "2");
    g_cfg.key = key.size() == 1 ? std::toupper(static_cast<unsigned char>(key[0])) : static_cast<int>(std::strtol(key.c_str(), nullptr, 0));
    g_cfg.strong = modern_ini::get_float("Focus", "StrongHealth", 150);
    g_cfg.strong_part = modern_ini::get_float("Focus", "FinishShare", 0.1f);
    g_cfg.log = modern_ini::get_int("Finisher", "Log", 0) != 0;
}

void step(float)
{
    if (!CAN_BE_PAID || g_cfg.share <= 0) {
        return;
    }
    const auto actor = hero();
    const bool now = actor != 0 && carnage_is_active() && pressed();
    if (now && !g_pressed) {
        try_to_start(actor);
    }
    g_pressed = now;
}

}  // namespace

const set_t CARNAGE_SET{MOVES, static_cast<int>(std::size(MOVES)), &patch, [] { return motion_data::load("carnage", PARTS); }, &step};

}  // namespace finisher
