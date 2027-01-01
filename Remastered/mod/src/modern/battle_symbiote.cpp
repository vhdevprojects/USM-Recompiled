#include "battle_symbiote.h"

#include "carnage_moves.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace battle_symbiote {
namespace {

using battle_damage::rules;

struct {
    uint32_t hero = 0;
    float health = -1;
    float wound = 0;       // share of the full health that was lost to hits
    float closed = 0;      // share of it that has grown together again without a hit
    float hunger = 0;      // share of the health since the last picture
    float rest = 0;        // seconds without a hit
    float shock = 0;       // seconds left of a heavy hit
    float next_shock = 0;
    float drained = 10;    // seconds since the last victim was let go
    float after_rampage = 10;
    bool whips = false;
    int level = 0;         // before a heavy hit, for the hysteresis
} g_state;

// The thresholds of battle_damage.cpp
int level_for(float health, int before)
{
    int level = 0;
    for (int i = 1; i <= 3; ++i) {
        level += health < battle_damage::limit(i) + (before >= i ? 0.05f : 0.0f);
    }
    return level;
}

void set_color(float (&to)[4], uint32_t color, float factor)
{
    for (int i = 0; i < 3; ++i) {
        to[i] = std::clamp(static_cast<float>(color >> (16 - i * 8) & 0xFF) / 255 * factor, 0.0f, 1.0f);
    }
}

float brightness(uint32_t color)
{
    float c[4];
    set_color(c, color, 1);
    return c[0] * 0.30f + c[1] * 0.59f + c[2] * 0.11f;
}

struct strand_end {
    float place[3];
    int bone[4];
    float weight[4];
};
struct strand_t {
    strand_end ends[2];
    float length = 0;
    bool there = false;
};
struct piece_t {
    const IDirect3DVertexBuffer9 *vertices = nullptr;
    uint32_t version = 0;
    std::vector<strand_t> strands;
};
std::vector<piece_t> g_pieces;

piece_t read(IDirect3DVertexBuffer9 *vertices, uint32_t version)
{
    constexpr uint32_t STRIDE = 64;
    piece_t piece{vertices, version, {}};
    D3DVERTEXBUFFER_DESC desc{};
    void *data = nullptr;
    if (FAILED(IDirect3DVertexBuffer9_GetDesc(vertices, &desc)) || FAILED(IDirect3DVertexBuffer9_Lock(vertices, 0, 0, &data, D3DLOCK_READONLY)) || data == nullptr) {
        return piece;
    }
    piece.strands.resize(MAX_STRANDS);
    float ways[MAX_STRANDS][2];
    std::fill(&ways[0][0], &ways[0][0] + MAX_STRANDS * 2, -1.0f);
    for (uint32_t v = 0; v < desc.Size / STRIDE; ++v) {
        float f[16];
        std::memcpy(f, static_cast<const uint8_t *>(data) + v * STRIDE, sizeof(f));
        const int number = static_cast<int>(std::floor(f[6]));
        if (number < 0 || number >= MAX_STRANDS) {
            continue;
        }
        const float way = f[6] - static_cast<float>(number);
        for (int end = 0; end < 2; ++end) {
            const float near_end = end == 0 ? 1 - way : way;
            if (near_end <= ways[number][end]) {
                continue;
            }
            ways[number][end] = near_end;
            auto &e = piece.strands[static_cast<size_t>(number)].ends[end];
            for (int k = 0; k < 3; ++k) {
                e.place[k] = f[k] - f[3 + k];  // the normal is as long as the radius: the middle line
            }
            for (int k = 0; k < 4; ++k) {
                e.bone[k] = static_cast<int>(f[8 + k]);
                e.weight[k] = f[12 + k];
            }
        }
        piece.strands[static_cast<size_t>(number)].there = true;
    }
    IDirect3DVertexBuffer9_Unlock(vertices);
    while (!piece.strands.empty() && !piece.strands.back().there) {
        piece.strands.pop_back();
    }
    for (auto &s : piece.strands) {
        float sum = 0;
        for (int k = 0; k < 3; ++k) {
            const float d = s.ends[1].place[k] - s.ends[0].place[k];
            sum += d * d;
        }
        s.length = std::sqrt(sum);
    }
    return piece;
}

bool pause_menu_is_open()
{
    const auto menu = *reinterpret_cast<uint32_t *>(0x00937B1C);
    // Active page, -1 = closed. 0x0060C160 only answers for page 0, the text box
    return menu != 0 && *reinterpret_cast<int *>(menu + 0x0C) >= 0;
}

}  // namespace

advice_t advise(const battle_damage::wearer_t &w, float health, float passed, bool fresh)
{
    auto &s = g_state;
    advice_t advice;
    s.whips = false;
    const bool carnage = w.set == "carnage", venom = w.set == "venom";
    if (health < 0) {
        return advice;
    }
    if (s.hero != w.hero) {
        s = {};
        s.hero = w.hero;
        s.wound = 1 - health;
    }
    const float before = s.health >= 0 ? s.health : health;
    s.health = health;
    const float dt = fresh || pause_menu_is_open() ? 0.0f : std::clamp(passed, 0.0f, 0.1f);  // time stands still in the photo mode and the pause menu
    const float lost = before - health;

    // A heavy hit throws the mass apart for a moment
    s.shock = fresh && lost < -0.001f ? 0.0f : std::max(s.shock - dt, 0.0f);  // not into the next fight
    s.next_shock = std::max(s.next_shock - dt, 0.0f);
    if ((venom || carnage) && !fresh && lost >= (carnage ? 0.15f : 0.12f) && s.next_shock <= 0) {
        s.shock = 0.9f;
        s.next_shock = 4;
    }

    // The mass grows together by itself after a while, but at most one level: whoever is hurt never looks whole.
    // A hit opens everything again, healing closes it for good. Hunger is no wound
    const float hit = lost - (venom ? std::min(s.hunger, std::max(lost, 0.0f)) : 0.0f);
    if (hit > 0.0005f) {
        s.wound += hit;
        s.rest = s.closed = 0;
    } else {
        s.wound += std::min(hit, 0.0f);
        s.rest += dt;
        s.closed = s.rest > 8 ? std::min(s.closed + 0.10f * dt, 0.25f) : 0;
    }
    s.wound = std::clamp(s.wound, 0.0f, 1 - health);
    const float seen = std::max(s.wound - s.closed, 1 - health - 0.25f);
    s.level = level_for(1 - seen, fresh || s.closed >= 0.25f ? 0 : s.level);
    advice.level = s.level;
    if (carnage) {
        s.drained = carnage_is_draining() ? 0 : std::min(s.drained + dt, 10.0f);
        const bool rampage = carnage_rampage_active();
        s.after_rampage = rampage ? 0 : std::min(s.after_rampage + dt, 10.0f);
        if (rampage) {
            advice.level = 0;
            advice.close = 0.25f / 2;  // body and head after each other
            advice.whips = s.whips = true;
        } else if (s.drained < 1) {
            advice.level = 0;
            advice.close = 0.35f;
        } else if (s.after_rampage < 1.5f) {
            advice.open = 0.2f;
        }
    }
    s.hunger = 0;
    if (s.shock > 0 && !s.whips && advice.level < 3) {
        ++advice.level;
        advice.open = 0.3f;
    }
    return advice;
}

void add_hunger(float share)
{
    g_state.hunger += share;
}

bool whips_out()
{
    return g_state.whips;
}

const look_t &look(float pixel)
{
    static look_t s_look;
    auto &l = s_look;
    const auto &r = rules();
    const auto &w = battle_damage::wearer();
    const auto &o = battle_damage::openings();
    l.carnage = w.set == "carnage";
    const uint32_t mass = r.mass != 0 ? r.mass : w.color != 0 ? w.color : l.carnage ? 0xC01820 : 0x683896;
    const uint32_t head = r.mass_head != 0 ? r.mass_head : mass;
    l.light = brightness(mass) > 0.72f;
    const float factor = l.light ? 1.12f : l.carnage ? 0.42f : 0.66f;
    set_color(l.mass, mass, factor);
    set_color(l.mass_head, head, factor);
    l.mass[3] = r.lip;
    l.mass_head[3] = l.carnage ? 1.8f : 1.0f;  // carnage_pack.cpp has put him into the bind pose of Venom
    if (r.gloss != 0) {
        set_color(l.gloss, r.gloss, 1);
    } else if (l.light) {
        set_color(l.gloss, 0xFFFFFF, 1);
    } else {
        float from[4], to[4];
        set_color(from, mass, 1);
        set_color(to, l.carnage ? 0xFFBE78 : 0xFFFFFF, 1);
        for (int i = 0; i < 3; ++i) {
            const float k = l.carnage ? 0.38f : 0.68f;
            l.gloss[i] = std::min((from[i] * (1 - k) + to[i] * k) * (l.carnage ? 1.2f : 1.0f), 1.0f);
        }
    }
    l.gloss[3] = l.light ? 1.0f : 0.0f;

    // Restless for a moment after a hit. The phases run on by themselves, so that they never jump
    constexpr float TURN = 6.2831853f;
    static float s_last = 0, s_swing = 0, s_edge = 0, s_hit = 0;
    const float now = battle_damage::seconds();
    const float dt = std::clamp(now - s_last, 0.0f, 0.1f);
    s_last = now;
    const float hit = std::clamp((0.6f - battle_damage::since_hit()) / 0.3f, 0.0f, 1.0f);
    s_hit += std::clamp(hit - s_hit, -dt * 4, dt * 12);
    s_swing = std::fmod(s_swing + dt * TURN * r.swing * (1 + 3 * s_hit), TURN * 1000);
    s_edge = std::fmod(s_edge + dt * TURN * (0.7f + 2.3f * s_hit), TURN * 1000);
    l.living[0] = r.head_from;
    l.living[1] = r.head_side;
    l.living[2] = s_edge;
    l.living[3] = o.any() ? 0.0012f + 0.0028f * s_hit : 0.0f;

    const bool whips = whips_out() && !o.any();
    const float values[4][4] = {{whips ? 1 : o.body[0], o.body[1], o.body[2], s_swing},
                                {o.head[0], o.head[1], o.head[2], (l.carnage ? 0.16f : 0.05f) * (1 + 1.5f * s_hit)},
                                {r.head_from, r.head_side, whips ? 2.0f : 1.0f, pixel * 0.8f},
                                {0, 0, 0, 0}};
    std::memcpy(l.strands, values, sizeof(values));
    return l;
}

int stretch(IDirect3DVertexBuffer9 *vertices, uint32_t version, const float (*registers)[4], float (&out)[MAX_STRANDS][4])
{
    auto it = std::find_if(g_pieces.begin(), g_pieces.end(), [&](const piece_t &p) { return p.vertices == vertices && p.version == version; });
    if (it == g_pieces.end()) {
        g_pieces.erase(std::remove_if(g_pieces.begin(), g_pieces.end(), [&](const piece_t &p) { return p.version != version; }), g_pieces.end());
        g_pieces.push_back(read(vertices, version));
        it = g_pieces.end() - 1;
    }
    const float scale = registers[90][0], offset = registers[90][1];
    int number = 0;
    for (const auto &s : it->strands) {
        float at[2][3]{};
        for (int end = 0; end < 2; ++end) {
            const auto &e = s.ends[end];
            for (int k = 0; k < 4; ++k) {
                const int row = static_cast<int>(static_cast<float>(e.bone[k]) * scale + offset + 0.25f);
                if (e.weight[k] <= 0 || row < 0 || row > 89) {
                    continue;
                }
                for (int a = 0; a < 3; ++a) {
                    const auto *m = registers[row + a];
                    at[end][a] += e.weight[k] * (m[0] * e.place[0] + m[1] * e.place[1] + m[2] * e.place[2] + m[3]);
                }
            }
        }
        const float x = at[0][0] - at[1][0], y = at[0][1] - at[1][1], z = at[0][2] - at[1][2];
        out[number][0] = s.length > 0.001f ? std::sqrt(x * x + y * y + z * z) / s.length : 1;
        out[number][1] = out[number][2] = out[number][3] = 0;
        ++number;
    }
    return number;
}

bool is_piece_open(uint32_t levels)
{
    const auto &o = battle_damage::openings();
    const int level = static_cast<int>(levels >> 20 & 3);
    if (level < 1 || level > 3) {
        return false;
    }
    if (whips_out() && !o.any()) {
        return level == 1;
    }
    const float body = o.body[level - 1], head = o.head[level - 1];
    // Those of a level go while the next one opens
    const bool gone = level < 3 && o.body[level] > 0.46f && (o.head[level] > 0.46f || head <= 0);
    if (gone || (body <= 0 && head <= 0)) {
        return false;
    }
    return (levels >> 22 & 1) == 0 || (body > 0 && body < 0.995f) || (head > 0 && head < 0.995f);
}

}  // namespace battle_symbiote
