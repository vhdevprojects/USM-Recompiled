// The finishing attacks of Spider-Man and Peter, see finisher_moves.h

#include "finisher_moves.h"

#include "web_style.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace finisher {
namespace {

#include "finisher_spider.inc"

enum bone { HAND_L = 10, HAND_R = 34 };
constexpr point_t LEFT{HERO, HAND_L, {-0.06f, 0, 0}}, RIGHT{HERO, HAND_R, {0.06f, 0, 0}};

constexpr link_t web(const point_t &hand, float begin, float end) { return {line_t::web, hand, FOE_BREAST, begin, end}; }

// Webs that wind around him while he turns in the air, from the shoulders down to the feet
constexpr float WIND_BEGIN = 0.68f, WIND_END = 1.12f, WOUND_UNTIL = 1.45f;

void draw_winding(painter &to, const move_t &, float time)
{
    if (time < WIND_BEGIN || time > WOUND_UNTIL) {
        return;
    }
    constexpr int TURNS = 7, PARTS = 12;
    constexpr float PI2 = 6.2831853f;
    const vec top = to.place({FOE, FOE_NECK, {}}), hip = to.place({FOE, FOE_HIP, {}});
    const vec left = to.place({FOE, FOE_FOOT_L, {}}), right = to.place({FOE, FOE_FOOT_R, {}});
    const vec feet = (left + right) * 0.5f;
    const float grown = std::min((time - WIND_BEGIN) / (WIND_END - WIND_BEGIN), 1.0f) * static_cast<float>(TURNS * PARTS);
    const auto at = [&](float i) {
        const float part = i / static_cast<float>(TURNS * PARTS), angle = i / static_cast<float>(PARTS) * PI2;
        const bool upper = part < 0.5f;
        const float k = upper ? part * 2 : part * 2 - 1;
        const vec from = upper ? top : hip, axis = upper ? hip - top : feet - hip;
        const float l = std::max(std::sqrt(axis.x * axis.x + axis.y * axis.y + axis.z * axis.z), 0.01f);
        const vec n = axis * (1 / l), help = std::abs(n.y) < 0.8f ? vec{0, 1, 0} : vec{1, 0, 0};
        vec u{n.y * help.z - n.z * help.y, n.z * help.x - n.x * help.z, n.x * help.y - n.y * help.x};
        u = u * (1 / std::sqrt(u.x * u.x + u.y * u.y + u.z * u.z));
        const vec v{n.y * u.z - n.z * u.y, n.z * u.x - n.x * u.z, n.x * u.y - n.y * u.x};
        const float radius = upper ? 0.30f - 0.02f * k : 0.28f - 0.06f * k;
        // tilted, every turn the other way
        return from + axis * (k + 0.09f * std::sin(angle * 0.5f + part * 9)) + u * (std::cos(angle) * radius) + v * (std::sin(angle) * radius);
    };
    const auto web = web_style::now();
    const bool original = web.shape == web_style::shape_t::original, living = web.shape == web_style::shape_t::symbiote;
    const uint32_t ink = original ? 0xFF16161C : web.ink, body = original && web.body == 0xFFCCD6ED ? 0xFFF0F0F4 : web.body;
    for (float i = 0; i < grown; i += 1) {
        const vec a = at(i), b = at(std::min(i + 1, grown));
        const auto half = [&](float k) { return living ? 0.021f * (1 + 0.35f * std::sin(k * 0.83f) + 0.2f * std::sin(k * 2.1f)) : 0.014f; };
        to.stroke(a, b, half(i) + 0.007f, half(i + 1) + 0.007f, ink);
        to.stroke(a, b, half(i), half(i + 1), body);
        if (living && static_cast<int>(i) % 5 < 3) {  // wet light, broken off here and there
            const vec up{0, half(i) * 0.4f, 0};
            to.stroke(a + up, b + up, half(i) * 0.22f, half(i + 1) * 0.22f, web.light);
        }
    }
}

constexpr move_t MOVES[] = {
    // Webs on his chest, a jerk, both feet meet him in the air, back flip off him, wrapped up from where he lands
    {.name = "rebound",
     .hero = REBOUND_HERO,
     .foe = REBOUND_FOE,
     .steps = REBOUND_STEPS,
     .contact = 0.5f,
     .tie = 1.53f,
     .release = 1.8f,
     .fix_hero = {0, 0.12f},
     .fix_foe = {0.2f, 0.47f},
     .turn = 25,
     .squeeze = 0.35f,
     .free_way = 6.4f,
     .height = 2.6f,
     .freeze = 0.09f,
     .slow = 0.22f,
     .eye = {{2.5f, 0.75f, -0.4f}, {2.9f, 1.0f, 1.8f}},
     .links = {{web(RIGHT, 0.1f, 0.44f), web(LEFT, 0.1f, 0.44f), web(RIGHT, 1.46f, 1.62f)}},
     .sounds = {{{0.08f, to_hash("WebZip_1"), 1, 1.1f},
                 {0.3f, to_hash("SPI_Leap_Short_2"), 0.9f, 1},
                 {0.499f, to_hash("IMP_Punch_Heavy_1"), 1, 1},
                 {0.51f, to_hash("SPI_ExertBig2"), 0.8f, 1},
                 {1.0f, to_hash("IMP_Bodyfall_2"), 0.8f, 1},
                 {1.42f, to_hash("IMP_Bodyfall_3"), 0.6f, 1},
                 {1.46f, to_hash("WebZip_3"), 0.9f, 1.1f}}}},
    // Somersault over him with the line in the hand, then he goes over the head and into the ground
    {.name = "overtop",
     .hero = OVERTOP_HERO,
     .foe = OVERTOP_FOE,
     .steps = OVERTOP_STEPS,
     .contact = 1.12f,
     .tie = 1.59f,
     .release = 1.9f,
     .fix_hero = {0.26f, 0.55f},
     .fix_foe = {0, 0.1f},
     .turn = 40,
     .free_way = 8.5f,
     .height = 5,
     .slam = true,
     .freeze = 0.1f,
     .eye = {{3.7f, 0.7f, 1.3f}, {2.6f, 0.55f, 4.9f}},
     .links = {{web(LEFT, 0.12f, 1.14f), web(RIGHT, 0.62f, 1.14f), web(RIGHT, 1.52f, 1.68f)}},
     .sounds = {{{0.1f, to_hash("WebZip_2"), 1, 1},
                 {0.28f, to_hash("SPI_Leap_Long_1"), 0.9f, 1},
                 {0.7f, to_hash("SPI_JumpSpin1"), 0.8f, 1},
                 {1.0f, to_hash("SPI_ExertBig1"), 0.8f, 1},
                 {1.119f, to_hash("IMP_Punch_Heavy_2"), 1, 0.85f},
                 {1.13f, to_hash("IMP_Bodyfall_2"), 1, 0.9f},
                 {1.52f, to_hash("WebZip_3"), 0.9f, 1.1f}}}},
    // Handstand kick under the chin, he flies up, webs from both hands wind him up like a top, one jerk and he hits the ground
    {.name = "whirl",
     .hero = WHIRL_HERO,
     .foe = WHIRL_FOE,
     .steps = WHIRL_STEPS,
     .contact = 1.36f,
     .tie = 1.43f,
     .release = 1.85f,
     .fix_hero = {0, 0.2f},
     .fix_foe = {0, 0.2f},
     .turn = 40,
     .free_way = 4.2f,
     .height = 4.6f,
     .slam = true,
     .freeze = 0.1f,
     .slow = 0.25f,
     .eye = {{3.5f, 0.5f, 0.6f}, {3.3f, 0.6f, 2.2f}},
     .links = {{web(RIGHT, 0.62f, 1.35f), web(LEFT, 0.66f, 1.35f)}},
     .sounds = {{{0.2f, to_hash("SPI_ExertBig2"), 0.8f, 1.05f},
                 {0.269f, to_hash("IMP_Punch_Heavy_1"), 1, 1.05f},
                 {0.6f, to_hash("WebZip_1"), 1, 1},
                 {0.66f, to_hash("WebZip_2"), 0.9f, 1.15f},
                 {0.86f, to_hash("SPI_JumpSpin1"), 0.7f, 1.1f},
                 {1.14f, to_hash("SPI_ExertBig1"), 0.9f, 1},
                 {1.359f, to_hash("IMP_Punch_Heavy_2"), 1, 0.85f},
                 {1.37f, to_hash("IMP_Bodyfall_2"), 1, 0.9f}}},
     .taps = {{{0.27f, {FOE, FOE_HEAD, {0, -0.02f, 0.12f}}, 0.7f, false}}},
     .draw = draw_winding},
    // The feet pulled away, a leap over him with the line over a point high on the wall, the landing pulls him up by the feet
    {.name = "hangup",
     .hero = HANGUP_HERO,
     .foe = HANGUP_FOE,
     .steps = HANGUP_STEPS,
     .contact = 1.34f,
     .tie = 1.4f,
     .release = 2.15f,
     .fix_hero = {0.34f, 0.84f},
     .fix_foe = {1.1f, 1.28f},
     .free_way = 4.4f,
     .height = 3.7f,
     .freeze = 0.07f,
     .slow = 0.35f,
     .eye = {{3.9f, 0.6f, 0.8f}, {4.6f, 1.2f, 1.6f}},
     .needs = need::wall,
     .hook = 5.35f,
     .hangs = true,
     .links = {{{line_t::web, LEFT, {FOE, FOE_FOOT_L, {}}, 0.1f, 0.42f},
                {line_t::web, RIGHT, {FOE, FOE_FOOT_R, {}}, 0.1f, 0.42f},
                {line_t::web, LEFT, {ANCHOR, 0, {}}, 0.6f, 1.9f},
                {line_t::web, {ANCHOR, 0, {}}, {FOE, FOE_FOOT_L, {}}, 0.7f, 9},
                {line_t::web, {ANCHOR, 0, {}}, {FOE, FOE_FOOT_R, {}}, 0.72f, 9}}},
     .sounds = {{{0.08f, to_hash("WebZip_1"), 1, 1.1f},
                 {0.34f, to_hash("SPI_Leap_Long_1"), 0.9f, 1},
                 {0.5f, to_hash("IMP_Bodyfall_2"), 0.9f, 1},
                 {0.6f, to_hash("WebZip_3"), 1, 1},
                 {1.1f, to_hash("SPI_ExertBig1"), 0.9f, 1},
                 {1.14f, to_hash("WebZip_2"), 0.8f, 0.8f},
                 {1.339f, to_hash("IMP_Punch_Heavy_2"), 0.8f, 1}}},
     .taps = {{{0.5f, {FOE, FOE_CHEST, {}}, 0.6f, true}, {1.06f, {HERO, 0, {}}, 0.3f, true}}}},
    // For a narrow place: pulled close, the fist to the chin from below, he drops where he stands
    {.name = "close",
     .hero = CLOSE_HERO,
     .foe = CLOSE_FOE,
     .steps = CLOSE_STEPS,
     .contact = 0.5f,
     .tie = 1.3f,
     .release = 1.25f,
     .fix_hero = {0.2f, 0.42f},
     .fix_foe = {0.2f, 0.42f},
     .free_way = 2.6f,
     .height = 2.2f,
     .compact = true,
     .freeze = 0.09f,
     .slow = 0.3f,
     .eye = {{3.4f, 0.5f, 1.2f}, {2.9f, 0.7f, 1.8f}},
     .links = {{web(RIGHT, 0.1f, 0.34f), web(LEFT, 0.1f, 0.34f)}},
     .sounds = {{{0.08f, to_hash("WebZip_1"), 1, 1.1f},
                 {0.4f, to_hash("SPI_ExertBig1"), 0.9f, 1.05f},
                 {0.499f, to_hash("IMP_Punch_Heavy_1"), 1, 0.9f},
                 {0.93f, to_hash("IMP_Bodyfall_2"), 0.9f, 1}}},
     .taps = {{{0.93f, {FOE, FOE_CHEST, {}}, 0.5f, true}}},
     .mark = {FOE, FOE_HEAD, {0, -0.02f, 0.12f}}},
    // For those who stand it: pulled close, down in front of him, a jump with the fist to the chin. He stays on his feet
    {.name = "uppercut",
     .hero = UPPERCUT_HERO,
     .foe = UPPERCUT_FOE,
     .steps = UPPERCUT_STEPS,
     .contact = 0.5f,
     .tie = 1.2f,
     .release = 1.12f,
     .fix_hero = {0.2f, 0.42f},
     .fix_foe = {0.2f, 0.42f},
     .turn = 35,
     .free_way = 3.6f,
     .height = 3,
     .freeze = 0.09f,
     .slow = 0.3f,
     .eye = {{3.7f, 0.6f, 1.0f}, {2.7f, 0.7f, 1.9f}},
     .finish = ending::beaten,
     .whom = HEAVY,
     .links = {{web(RIGHT, 0.1f, 0.34f), web(LEFT, 0.1f, 0.34f)}},
     .sounds = {{{0.08f, to_hash("WebZip_1"), 1, 1.1f},
                 {0.4f, to_hash("SPI_ExertBig1"), 0.9f, 1.05f},
                 {0.499f, to_hash("IMP_Punch_Heavy_1"), 1, 0.9f},
                 {0.86f, to_hash("SPI_Leap_Short_2"), 0.4f, 0.9f}}},
     .mark = {FOE, FOE_HEAD, {0, -0.02f, 0.12f}}},
};

// Peter without the suit: less show, more reflexes
constexpr move_t PETER_MOVES[]{
    // Ducks below a blow, takes his feet away with a sweep and webs him to the ground
    {.name = "counter",
     .hero = COUNTER_HERO,
     .foe = COUNTER_FOE,
     .steps = COUNTER_STEPS,
     .contact = 0.56f,
     .tie = 1.2f,
     .release = 1.5f,
     .fix_hero = {0, 0.3f},
     .fix_foe = {0, 0.26f},
     .turn = 60,
     .free_way = 3.0f,
     .height = 2.2f,
     .freeze = 0.07f,
     .slow = 0.35f,
     .eye = {{3.0f, 0.2f, 0.8f}, {2.8f, 0.8f, 1.4f}},
     .links = {{web(RIGHT, 1.14f, 1.5f), web(LEFT, 1.18f, 1.5f)}},
     .sounds = {{{0.28f, to_hash("SPI_Leap_Short_2"), 0.6f, 1.2f},
                 {0.555f, to_hash("IMP_Punch_Heavy_2"), 0.9f, 1.1f},
                 {0.92f, to_hash("IMP_Bodyfall_2"), 1, 1},
                 {1.12f, to_hash("WebZip_1"), 1, 1},
                 {1.2f, to_hash("GRABWEB_1"), 0.8f, 1}}},
     .taps = {{{0.92f, {FOE, FOE_CHEST, {}}, 0.7f, true}}},
     .mark = {FOE, FOE_FOOT_R, {0, 0.05f, 0}}},
    // Both hands on his back, over him, landing with the back to him and a kick backwards
    {.name = "leapfrog",
     .hero = LEAPFROG_HERO,
     .foe = LEAPFROG_FOE,
     .steps = LEAPFROG_STEPS,
     .contact = 1.06f,
     .tie = 1.6f,
     .release = 1.75f,
     .fix_hero = {0.2f, 0.36f},
     .fix_foe = {0.05f, 0.3f},
     .turn = 60,
     .free_way = 3.9f,
     .height = 2.9f,
     .freeze = 0.08f,
     .slow = 0.35f,
     .eye = {{3.8f, 0.5f, 1.7f}, {3.6f, 0.8f, 1.5f}},
     .links = {{web(RIGHT, 1.56f, 1.74f)}},
     .sounds = {{{0.2f, to_hash("SPI_Leap_Short_2"), 0.8f, 1},
                 {0.4f, to_hash("SPI_Grunt_1"), 0.7f, 1.05f},
                 {1.0f, to_hash("SPI_ExertBig2"), 0.9f, 1},
                 {1.059f, to_hash("IMP_Punch_Heavy_1"), 1, 1},
                 {1.4f, to_hash("IMP_Bodyfall_3"), 0.9f, 1},
                 {1.55f, to_hash("WebZip_2"), 0.9f, 1}}},
     .taps = {{{0.74f, {HERO, 0, {}}, 0.3f, true}, {1.42f, {FOE, FOE_CHEST, {}}, 0.6f, true}}},
     .mark = {FOE, FOE_HIP, {0, 0.05f, -0.12f}}},
    // For a narrow place: pulled close, the fist to the chin from below, he drops where he stands
    {.name = "close",
     .hero = CLOSE_HERO,
     .foe = CLOSE_FOE,
     .steps = CLOSE_STEPS,
     .contact = 0.5f,
     .tie = 1.3f,
     .release = 1.25f,
     .fix_hero = {0.2f, 0.42f},
     .fix_foe = {0.2f, 0.42f},
     .free_way = 2.6f,
     .height = 2.2f,
     .compact = true,
     .freeze = 0.09f,
     .slow = 0.3f,
     .eye = {{3.4f, 0.5f, 1.2f}, {2.9f, 0.7f, 1.8f}},
     .links = {{web(RIGHT, 0.1f, 0.34f), web(LEFT, 0.1f, 0.34f)}},
     .sounds = {{{0.08f, to_hash("WebZip_1"), 1, 1.1f},
                 {0.4f, to_hash("SPI_ExertBig1"), 0.9f, 1.05f},
                 {0.499f, to_hash("IMP_Punch_Heavy_1"), 1, 0.9f},
                 {0.93f, to_hash("IMP_Bodyfall_2"), 0.9f, 1}}},
     .taps = {{{0.93f, {FOE, FOE_CHEST, {}}, 0.5f, true}}},
     .mark = {FOE, FOE_HEAD, {0, -0.02f, 0.12f}}},
    // For those who stand it: pulled close, down in front of him, a jump with the fist to the chin. He stays on his feet
    {.name = "uppercut",
     .hero = UPPERCUT_HERO,
     .foe = UPPERCUT_FOE,
     .steps = UPPERCUT_STEPS,
     .contact = 0.5f,
     .tie = 1.2f,
     .release = 1.12f,
     .fix_hero = {0.2f, 0.42f},
     .fix_foe = {0.2f, 0.42f},
     .turn = 35,
     .free_way = 3.6f,
     .height = 3,
     .freeze = 0.09f,
     .slow = 0.3f,
     .eye = {{3.7f, 0.6f, 1.0f}, {2.7f, 0.7f, 1.9f}},
     .finish = ending::beaten,
     .whom = HEAVY,
     .links = {{web(RIGHT, 0.1f, 0.34f), web(LEFT, 0.1f, 0.34f)}},
     .sounds = {{{0.08f, to_hash("WebZip_1"), 1, 1.1f},
                 {0.4f, to_hash("SPI_ExertBig1"), 0.9f, 1.05f},
                 {0.499f, to_hash("IMP_Punch_Heavy_1"), 1, 0.9f},
                 {0.86f, to_hash("SPI_Leap_Short_2"), 0.4f, 0.9f}}},
     .mark = {FOE, FOE_HEAD, {0, -0.02f, 0.12f}}},
};

}  // namespace

const set_t SPIDER_SET{MOVES, static_cast<int>(std::size(MOVES)), nullptr, [] { return motion_data::load("spider", PARTS); }};  // Peter's are in it as well
const set_t PETER_SET{PETER_MOVES, static_cast<int>(std::size(PETER_MOVES))};

}  // namespace finisher
