#include "battle_armor.h"

#include "battle_damage.h"
#include "photo.h"

#include "../ngl.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>

namespace battle_armor {
namespace {

struct running_spark {
    spark_t shown;
    float time = -1;  // below 0 = none
};

struct {
    float constants[12]{};
    float piece[3]{};
    float body = 0;
    float until_spark = 1;
    int wanted = 0;  // so many more at once: a hit, a plate that bursts
    running_spark sparks[SPARKS];
    spark_t shown[SPARKS];
    float splinter_time = 0;
    int splinter_level = 0;
    DWORD last_step = 0;
    // what the figure offered in this picture and in the last one
    uint32_t picture = 0;
    std::vector<int> places, last_places;
} g_now;

struct pause_t {
    float shortest, longest;
};
constexpr pause_t PAUSES[2] = {{1.4f, 3.0f}, {0.4f, 1.3f}};  // level 2, level 3
constexpr float PHASE_SECONDS = 0.06f;
constexpr float SPLINTER_SECONDS = 1.4f;
constexpr struct {
    float from;
    int level;
} SPLINTERS[] = {{1.5f, 12}, {2.45f, 13}};  // a dent, a plate that bursts

float chance()
{
    return static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
}

void clear_sparks()
{
    std::fill(std::begin(g_now.sparks), std::end(g_now.sparks), running_spark{});
    std::fill(std::begin(g_now.shown), std::end(g_now.shown), spark_t{});
}

void follow_sparks(int level, float passed)
{
    auto &n = g_now;
    for (int i = 0; i < SPARKS; ++i) {
        auto &spark = n.sparks[i];
        if (spark.time >= 0) {
            spark.time += passed;
            spark.shown.phase = static_cast<int>(spark.time / PHASE_SECONDS);
            if (spark.shown.phase > 3) {
                spark = {};
            }
        }
        n.shown[i] = spark.time >= 0 ? spark.shown : spark_t{};
    }
    if (level < 2) {
        n.until_spark = 0.4f;
        n.wanted = 0;
        return;
    }
    n.until_spark -= passed;
    if (n.until_spark > 0 && n.wanted <= 0) {
        return;
    }
    int count = 0;
    const auto *all = battle_damage::places(count);
    std::vector<int> open;
    for (const int place : n.last_places) {
        if (place < count && std::fmod(all[place].level, 10.0f) < static_cast<float>(level) + 0.5f) {
            open.push_back(place);
        }
    }
    const auto free = std::find_if(std::begin(n.sparks), std::end(n.sparks), [](const running_spark &s) { return s.time < 0; });
    if (free == std::end(n.sparks) || open.empty()) {
        return;
    }
    free->time = 0;
    free->shown = {open[static_cast<size_t>(std::rand()) % open.size()], 0, chance()};
    n.shown[free - std::begin(n.sparks)] = free->shown;
    if (n.wanted > 0) {
        --n.wanted;
    }
    const auto &pause = PAUSES[level - 2];
    // sometimes two close together
    n.until_spark = chance() < 0.25f ? 0.09f : pause.shortest + (pause.longest - pause.shortest) * chance();
}

float part_of(uint32_t color, int number)
{
    return static_cast<float>(color >> (16 - number * 8) & 0xFF) / 255.0f;
}

}  // namespace

void follow(bool still, float passed)
{
    auto &n = g_now;
    const auto &rules = battle_damage::rules();
    const auto &wearer = battle_damage::wearer();
    const float body = battle_damage::level(), head = battle_damage::level(true);
    const bool playing = !still && GetTickCount() - n.last_step < 150;

    if (still) {
        clear_sparks();
        n.splinter_time = 0;
    } else if (playing) {
        for (const auto &[from, level] : SPLINTERS) {
            if (n.body < from && body >= from) {
                n.splinter_time = 0.0001f;
                n.splinter_level = level;
                n.wanted = SPARKS;
                battle_damage::log_metal(level, static_cast<int>(n.last_places.size()));
            }
        }
        if (n.splinter_time > 0) {
            n.splinter_time += passed;
            n.splinter_time = n.splinter_time > SPLINTER_SECONDS ? 0 : n.splinter_time;
        }
        if (battle_damage::since_hit() <= 0) {
            n.wanted = std::max(n.wanted, 1);
        }
        if (rules.sparks) {
            follow_sparks(static_cast<int>(body + 0.2f), passed);
        }
    }
    n.body = body;
    for (int i = 0; i < 3; ++i) {
        constexpr float STEEL[3] = {0.35f, 0.38f, 0.45f};
        n.piece[i] = rules.splinters != 0 ? part_of(rules.splinters, i) : STEEL[i];
    }

    const uint32_t line = wearer.line != 0 ? wearer.line : 0xEEF2FF;
    float side = 0;
    if (auto *area = battle_damage::picture(battle_damage::AREA); area != nullptr) {
        D3DSURFACE_DESC desc{};
        IDirect3DTexture9_GetLevelDesc(area, 0, &desc);
        side = desc.Width > 1 ? static_cast<float>(desc.Width) : 0;
    }
    const float values[12] = {body, head, battle_damage::seconds(), battle_damage::is_closing() ? 1.0f : 0.0f,
                              rules.helmet ? 1.0f : 0.0f, rules.flicker && playing ? 1.0f : 0.0f, side, wearer.kind == battle_damage::ARMOR ? 1.0f : 0.0f,
                              part_of(line, 0), part_of(line, 1), part_of(line, 2), 0};
    std::copy(std::begin(values), std::end(values), n.constants);
}

// While a picture is drawn the game does not look like normal play, so this is asked here
void step()
{
    if (photo_in_normal_play()) {
        g_now.last_step = GetTickCount();
    }
}

void rest()
{
    clear_sparks();
    g_now.splinter_time = 0;
    g_now.body = 0;
    g_now.places.clear();
    g_now.last_places.clear();
}

const float *constants()
{
    return g_now.constants;
}

const float *piece_color()
{
    return g_now.piece;
}

const spark_t *sparks()
{
    return g_now.shown;
}

void offer(uint32_t picture, const std::vector<int> &places)
{
    auto &n = g_now;
    if (n.picture != picture) {
        n.picture = picture;
        n.last_places = std::move(n.places);
        n.places.clear();
    }
    n.places.insert(n.places.end(), places.begin(), places.end());
}

float splinters(int &level)
{
    level = g_now.splinter_level;
    return g_now.splinter_time;
}

}  // namespace battle_armor
