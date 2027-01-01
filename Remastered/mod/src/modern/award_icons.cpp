#include "award_icons.h"

#include "modapi/mod_loader.h"

#include "controller_ini.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>

namespace {

// Order of the pictures in the file, from left to right and downwards
constexpr const char *CELLS[] = {
    "origin", "story_8", "story_16", "finale", "villains_5", "races_10", "races_40", "torch_5", "tours_30",
    "collected_50", "collected_150", "island", "torch", "events_25", "events_100", "cars_10", "foot_10", "robbery_10",
    "rescue_10", "villain", "spree", "streak_10", "hard_10", "swung_25", "swung_100", "swung_500", "speed_150",
    "fall_100", "air_60", "crawl_5", "run_20", "enemies_500", "enemies_1500", "combo_5", "cars_thrown", "victims_25",
    "rampage_10", "arena_boss", "arena_all", "arena_rush", "waves_normal", "waves_hard", "waves_master", "waves_bosses",
    "suit_1", "suit_10", "figures", "photo_1", "photo_25", "night_owl", "awards_40", "mystery", "summary", "sketch",
};
constexpr int COLUMNS = 9;
constexpr int ROWS = 6;
static_assert(std::size(CELLS) <= COLUMNS * ROWS);
constexpr float ASPECT = 224.0f / 192.0f;  // of one picture

constexpr ULONGLONG KEEP = 3000;  // ms, notices often come in a row

IDirect3DTexture9 *g_sheet = nullptr;
bool g_missing = false;
ULONGLONG g_used = 0;

// DXT1 with its levels
IDirect3DTexture9 *read_sheet(IDirect3DDevice9 *dev)
{
    FILE *file = std::fopen(mod_loader::find_file("menu\\award_icons.dds").c_str(), "rb");
    if (file == nullptr) {
        return nullptr;
    }
    uint32_t header[32]{};
    IDirect3DTexture9 *texture = nullptr;
    constexpr uint32_t DDS = 0x20534444;
    if (std::fread(header, sizeof(header), 1, file) == 1 && header[0] == DDS && header[21] == D3DFMT_DXT1) {
        uint32_t height = header[3];
        uint32_t width = header[4];
        const uint32_t levels = std::clamp<uint32_t>(header[7], 1, 4);
        if (width >= 64 && height >= 64 && width <= 4096 && height <= 4096 && width % 4 == 0 && height % 4 == 0 &&
            SUCCEEDED(IDirect3DDevice9_CreateTexture(dev, width, height, levels, 0, D3DFMT_DXT1, D3DPOOL_MANAGED, &texture, nullptr))) {
            bool ok = true;
            for (uint32_t level = 0; ok && level < levels; ++level) {
                const size_t line = size_t{(width + 3) / 4} * 8;
                D3DLOCKED_RECT lock{};
                ok = SUCCEEDED(IDirect3DTexture9_LockRect(texture, level, &lock, nullptr, 0));
                if (!ok) {
                    break;
                }
                for (uint32_t y = 0; ok && y < (height + 3) / 4; ++y) {
                    ok = std::fread(static_cast<uint8_t *>(lock.pBits) + static_cast<size_t>(y) * static_cast<size_t>(lock.Pitch), line, 1, file) == 1;
                }
                IDirect3DTexture9_UnlockRect(texture, level);
                width = std::max<uint32_t>(width / 2, 1);
                height = std::max<uint32_t>(height / 2, 1);
            }
            if (!ok) {
                IDirect3DTexture9_Release(texture);
                texture = nullptr;
            }
        }
    }
    std::fclose(file);
    return texture;
}

// left/right: parts of the width of the picture at the upper and at the lower edge
bool draw(ui::canvas &c, const char *id, const ui::vec2 (&corners)[4], const float (&across)[4], bool grey)
{
    if (g_sheet == nullptr || id == nullptr) {
        return false;
    }
    const auto it = std::find_if(std::begin(CELLS), std::end(CELLS), [id](const char *cell) { return std::strcmp(cell, id) == 0; });
    if (it == std::end(CELLS)) {
        return false;
    }
    const int cell = static_cast<int>(it - std::begin(CELLS));
    const auto u = static_cast<float>(cell % COLUMNS);
    const auto v = static_cast<float>(cell / COLUMNS);
    constexpr float EDGE = 0.012f;  // keeps the neighbours out of the smaller levels
    ui::vec2 uv[4];
    for (int i = 0; i < 4; ++i) {
        uv[i] = {(u + across[i]) / COLUMNS, (v + (i < 2 ? EDGE : 1 - EDGE)) / ROWS};
    }
    if (grey) {
        c.two_tone(g_sheet, corners, uv, 0xFF0D0B19, 0xFF7A73A4);
    } else {
        c.image(g_sheet, corners, uv);
    }
    return true;
}

}  // namespace

namespace award_icons {

bool load()
{
    g_used = GetTickCount64();
    if (g_sheet == nullptr && !g_missing) {
        if (auto *dev = ui::device(); dev != nullptr) {
            g_sheet = read_sheet(dev);
            g_missing = g_sheet == nullptr;
        }
    }
    return g_sheet != nullptr;
}

void rest()
{
    if ((g_sheet != nullptr || g_missing) && GetTickCount64() - g_used > KEEP) {
        if (g_sheet != nullptr) {
            IDirect3DTexture9_Release(g_sheet);
            g_sheet = nullptr;
        }
        g_missing = false;
    }
}

const char *of_classic(int number)
{
    // Order as in stats.cpp, classic_is_reached
    constexpr const char *PICTURES[] = {"races_40", "torch_5", "rescue_10", "collected_150", "story_16", "suit_1", "suit_1", "suit_1", "suit_10",
                                        "sketch", "speed_150", "enemies_1500", "enemies_1500", "enemies_1500", "enemies_1500", "finale", TROPHY};
    return number >= 0 && number < static_cast<int>(std::size(PICTURES)) ? PICTURES[number] : nullptr;
}

bool draw_on_card(ui::canvas &c, const char *id, float x, float y, float h, bool grey)
{
    const float full = h * ASPECT;
    return draw(c, id, {{x, y}, {x + 0.94f * full, y}, {x, y + h}, {x + 0.80f * full, y + h}}, {0.03f, 0.97f, 0.03f, 0.83f}, grey);
}

bool draw_on_notice(ui::canvas &c, const char *id, float x, float y, float h)
{
    const float full = h * ASPECT;
    const float k = h * 0.5f * ui::TILT;
    return draw(c, id, {{x + k, y}, {x + k + 0.80f * full, y}, {x - k, y + h}, {x - k + 0.80f * full, y + h}}, {0.17f, 0.97f, 0.03f, 0.83f}, false);
}

}  // namespace award_icons
